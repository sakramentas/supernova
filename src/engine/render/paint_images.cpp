// SPDX-License-Identifier: MIT
//
// PagePainter: pictures, SVG icons and the places of videos.
#include <algorithm>
#include <cstdlib>
#include <cstring>

#include <litehtml/el_image.h>

#include "abi/engine_api.h"
#include "engine/render/drawing.h"
#include "engine/render/page_painter.h"
#include "engine/render/pixels.h"
#include "engine/render/svg.h"

using namespace litehtml;

// ---- pictures ----

// The runtime has made all addresses absolute already.
uint_ptr PagePainter::load_image(const std::string &url, const std::string &, bool) {
  return (uint_ptr)images_.find(url);
}

void PagePainter::get_image_size(uint_ptr image_id, litehtml::size &size) {
  const auto image = (const Image *)image_id;
  if (!image) {
    size = litehtml::size(0, 0);
  } else if (image->video_node) {
    size = video_size(image->video_node);
  } else {
    size = css_size((float)image->width, (float)image->height);
  }
}

void PagePainter::draw_image(uint_ptr, const Layer &layer, uint_ptr image_id,
                             const clipping *clip) {
  const auto image = (const Image *)image_id;
  if (image && image->video_node) {
    draw_video_place(layer, image->video_node, clip);
    return;
  }
  if (!image || !image->surface || !image->width || !image->height) {
    return;
  }
  // The box that the picture, or its first copy, fills.
  const position &tile = layer.origin_box;
  if ((float)tile.width <= 0 || (float)tile.height <= 0) {
    return;
  }
  plutovg_surface_t *surface = image->surface.get();
  ItemHash hash = hash_of(ItemKind::IMAGE);
  hash.add(layer).add_address(surface).add((uint64_t)layer.repeat).add((uint64_t)image->revision);
  if (!begin_item(layer.border_box, clip, hash)) {
    return;
  }
  ClippedCanvas canvas(*this, clip);
  if (has_rounded_corners(layer.border_radius)) {
    Path box;
    add_rounded_rect(box, layer.border_box, layer.border_radius);
    plutovg_canvas_clip_path(canvas, box);
  }
  // Any repeat repeats in both directions here.
  const bool is_repeated = layer.repeat != background_repeat_no_repeat;
  position area = layer.clip_box.intersect(layer.border_box);
  if (!is_repeated) {
    area = area.intersect(tile);
  }
  const plutovg_matrix_t matrix = {
      (float)tile.width / plutovg_surface_get_width(surface),   0,      0,
      (float)tile.height / plutovg_surface_get_height(surface), tile.x, tile.y};
  plutovg_canvas_set_texture(canvas, surface,
                             is_repeated ? PLUTOVG_TEXTURE_TYPE_TILED : PLUTOVG_TEXTURE_TYPE_PLAIN,
                             1, &matrix);
  Path path;
  plutovg_path_add_rect(path, area.x, area.y, area.width, area.height);
  plutovg_canvas_fill_path(canvas, path);
}

// ---- icons ----

uint_ptr PagePainter::svg_load(const char *code) {
  SvgIcon &icon = find_svg_icon(code);
  return icon.is_valid() ? (uint_ptr)&icon : 0;
}

litehtml::size PagePainter::svg_size(uint_ptr svg_id) {
  const auto icon = (const SvgIcon *)svg_id;
  if (!icon) {
    return {};
  }
  const litehtml::size natural = icon->size();
  return css_size((float)natural.width, (float)natural.height);
}

void PagePainter::svg_draw(uint_ptr, uint_ptr svg_id, const position &box,
                           const web_color &current_color, const svg_paint &,
                           const clipping *clip) {
  const auto icon = (SvgIcon *)svg_id;
  if (!icon) {
    return;
  }
  ItemHash hash = hash_of(ItemKind::SVG);
  if (begin_item(box, clip, hash.add(box).add_address(icon).add(current_color))) {
    ClippedCanvas canvas(*this, clip);
    icon->draw(canvas, box, current_color);
  }
}

// ---- videos: only their place is drawn here. The host puts the player's pictures over it. ----

static const uint32_t VIDEO_BACKGROUND = 0xff000000;
static const uint32_t AUDIO_BACKGROUND = 0xff151b28;

// <video> and <audio> are laid out and drawn as pictures. The runtime writes them with the address
// "video:NODE".
element::ptr PagePainter::create_element(const char *tag, const string_map &attributes,
                                         const std::shared_ptr<document> &document) {
  if (!strcmp(tag, "canvas")) {
    return std::make_shared<el_image>(document);
  }
  const bool is_audio = !strcmp(tag, "audio");
  if (!is_audio && strcmp(tag, "video")) {
    return nullptr; // litehtml makes its own element
  }
  const auto attribute = [&](const char *name) {
    const auto found = attributes.find(name);
    return found == attributes.end() ? std::string() : found->second;
  };
  VideoPlace place;
  place.poster = attribute("poster");
  place.has_controls = attributes.find("controls") != attributes.end();
  place.audio_only = is_audio;
  videos_.add(atoi(attribute("data-n").c_str()), std::move(place));
  return std::make_shared<el_image>(document);
}

const VideoPlace &PagePainter::video_place(int node) const {
  static const VideoPlace NOTHING_KNOWN;
  const VideoPlace *place = videos_.find(node);
  return place ? *place : NOTHING_KNOWN;
}

litehtml::size PagePainter::video_size(int node) {
  const VideoPlace &place = video_place(node);
  if (place.audio_only) {
    return css_size(480, 72); // as in the browser's own style sheet
  }
  if (node == videos_.playing_node() && videos_.width()) {
    return css_size((float)videos_.width(), (float)videos_.height());
  }
  const Image *poster = images_.find(place.poster);
  if (poster && poster->width) {
    return css_size((float)poster->width, (float)poster->height);
  }
  return css_size(300, 150); // what the HTML standard says
}

void PagePainter::draw_video_place(const Layer &layer, int node, const clipping *clip) {
  const VideoPlace &place = video_place(node);
  const bool is_playing = node == videos_.playing_node();
  const bool has_video = is_playing && videos_.width();
  const Image *poster = has_video ? nullptr : images_.find(place.poster);
  plutovg_surface_t *still = poster ? poster->surface.get() : nullptr;

  ItemHash hash = hash_of(ItemKind::VIDEO);
  hash.add(layer).add_address(still).add((uint64_t)place.has_controls);
  hash.add((uint64_t)is_playing);
  if (is_playing) {
    hash.add((uint64_t)videos_.width() << 32 | (uint32_t)videos_.height());
  }
  if (!begin_item(layer.border_box, clip, hash)) {
    return;
  }

  const position &box = layer.clip_box;
  fill_rect(box, place.audio_only ? AUDIO_BACKGROUND : VIDEO_BACKGROUND, clip);
  if (has_video) {
    // The host shows the video wherever the screen has exactly this color. What the page draws
    // over it stays visible.
    fill_rect(box.intersect(layer.origin_box), from_rgb565(VIDEO_KEY_COLOR), clip);
  }
  ClippedCanvas canvas(*this, clip);
  if (still) {
    draw_poster(canvas, *poster, box);
  }
  // As soon as the element plays, engine/ui draws the controls over the finished page.
  if (place.has_controls && !is_playing) {
    draw_play_sign(canvas, box, place.audio_only);
  }
}

// In the middle of the box, as large as it goes.
void PagePainter::draw_poster(plutovg_canvas_t *canvas, const Image &poster, const position &box) {
  const float scale = std::min((float)box.width / poster.width, (float)box.height / poster.height);
  const float width = poster.width * scale;
  const float height = poster.height * scale;
  const float x = (float)box.x + ((float)box.width - width) / 2;
  const float y = (float)box.y + ((float)box.height - height) / 2;
  const plutovg_matrix_t matrix = {scale, 0, 0, scale, x, y};
  plutovg_canvas_set_texture(canvas, poster.surface.get(), PLUTOVG_TEXTURE_TYPE_PLAIN, 1, &matrix);
  plutovg_canvas_fill_rect(canvas, x, y, width, height);
}

// A triangle in a dark circle: a touch here begins to play.
void PagePainter::draw_play_sign(plutovg_canvas_t *canvas, const position &box, bool at_left) {
  const float MAX_RADIUS = 56;
  const float MIN_RADIUS = 6;
  const float half_width = (float)box.width / 2;
  const float half_height = (float)box.height / 2;
  const float radius = std::min({MAX_RADIUS, half_height - 6, half_width - 6});
  if (radius <= MIN_RADIUS) {
    return;
  }
  const float x = (float)box.x + (at_left ? half_height : half_width);
  const float y = (float)box.y + half_height;
  plutovg_canvas_set_rgba(canvas, .05f, .07f, .11f, .82f);
  plutovg_canvas_circle(canvas, x, y, radius);
  plutovg_canvas_fill(canvas);
  plutovg_canvas_set_rgba(canvas, 1, 1, 1, 1);
  plutovg_canvas_move_to(canvas, x - radius * .3f, y - radius * .46f);
  plutovg_canvas_line_to(canvas, x + radius * .5f, y);
  plutovg_canvas_line_to(canvas, x - radius * .3f, y + radius * .46f);
  plutovg_canvas_close_path(canvas);
  plutovg_canvas_fill(canvas);
}
