// SPDX-License-Identifier: MIT
#include "engine/render/page_painter.h"

#include <algorithm>
#include <cmath>
#include <litehtml/render_item.h>

#include "engine/render/drawing.h"
#include "engine/render/pixels.h"

using namespace litehtml;

static const int BAND_LINES = BandCache::BAND_LINES;

// Items may reach a little out of the box that is given for them: smoothed edges, lines on the
// border.
static const float BOUNDS_MARGIN = 2;

void PagePainter::resize(int width, int height) {
  height_ = height;
  if (width_ != width) {
    width_ = width;
    layers_.resize(width, BandCache::STRIP_BANDS * BAND_LINES);
  }
}

void PagePainter::set_page(litehtml::document *document, float scroll_top) {
  document_ = document;
  scroll_top_ = scroll_top;
}

// ---- passes ----

const uint32_t *PagePainter::draw_layer(const std::shared_ptr<render_item> &item, float x, float y,
                                        int top, int lines) {
  pass_top_ = top;
  pass_bottom_ = top + lines;
  layers_.begin_strip(top, lines, 0);
  const position clip(0, top, width_, lines);
  draw_element_layer(item, 0, x, y, &clip, nullptr, nullptr, nullptr, nullptr);
  return layers_.strip_pixels();
}

ClipRect PagePainter::measure_layer(const std::shared_ptr<render_item> &item, float x, float y,
                                    int top, int lines) {
  pass_top_ = top;
  pass_bottom_ = top + lines;
  ClipRect area = {width_, top + lines, 0, top};
  std::vector<uint64_t> no_hashes; // a pass with hashes does not draw
  band_hashes_ = &no_hashes;
  painted_area_ = &area;
  const position clip(0, top, width_, lines);
  draw_element_layer(item, 0, x, y, &clip, nullptr, nullptr, nullptr, nullptr);
  painted_area_ = nullptr;
  band_hashes_ = nullptr;
  return area;
}

void PagePainter::measure_bands(int first, int last, std::vector<uint64_t> &hashes) {
  hashes.assign((size_t)(last - first), 1);
  band_hashes_ = &hashes;
  first_measured_band_ = first;
  walk_page(first * BAND_LINES, last * BAND_LINES);
  band_hashes_ = nullptr;
}

const uint32_t *PagePainter::draw_bands(int first, int last) {
  const int top = first * BAND_LINES;
  const int lines = (last - first) * BAND_LINES;
  layers_.begin_strip(top, lines);
  walk_page(top, top + lines);
  return layers_.strip_pixels();
}

// Has litehtml paint everything that touches the window's lines `top` to `bottom` - 1.
void PagePainter::walk_page(int top, int bottom) {
  pass_top_ = top;
  pass_bottom_ = bottom;
  if (!document_) {
    return;
  }
  // Keep raster coordinates anchored to the document. Subtracting each new scroll position
  // before rounding led to different edge pixels for the same cached row.
  PaintPass pass = pass_ ? *pass_ : PaintPass{};
  pass.viewport_y = scroll_top_;
  scroll_top_ = 0;
  // The background of a page goes on below the end of the page, but litehtml leaves it out when
  // nothing of the page is asked for. So a pass that begins below the end asks for the page's last
  // line too.
  position page;
  int last_line = -1;
  if (get_border_box(document_->root(), page)) {
    last_line = (int)((float)page.y - scroll_top_ + (float)page.height) - 1;
  }
  const int first_line = std::max(last_line, -(int)scroll_top_);
  const int clip_top = std::min(top, first_line);
  const position clip(0, clip_top, width_, bottom - clip_top);
  document_->draw(reinterpret_cast<uint_ptr>(&pass), 0, 0, &clip);
  draw_found_words();
  scroll_top_ = pass.viewport_y;
}

// Half transparent, so that the words can be read below, whatever the colours of the page.
void PagePainter::draw_found_words() {
  if (!finder_.is_active()) {
    return;
  }
  static const uint32_t FOUND = 0x66ff9c76;
  static const uint32_t CURRENT = 0x99df459d;
  for (const TextFinder::Mark &mark : finder_.marks()) {
    position box = mark.box;
    box.y -= scroll_top_;
    draw_rect(box, mark.is_current ? CURRENT : FOUND, nullptr);
  }
}

// ---- items ----

position PagePainter::pass_area() const {
  return position(0, pass_top_, width_, pass_bottom_ - pass_top_);
}

ClipRect PagePainter::visible_area(const clipping *clip, bool *has_round_corners) const {
  if (is_transformed()) {
    return {0, pass_top_, width_, pass_bottom_};
  }
  float x0 = 0;
  float y0 = pass_top_;
  float x1 = width_;
  float y1 = pass_bottom_;
  for (; clip; clip = clip->parent()) {
    const position &box = clip->pos();
    if (clip->clips_x()) {
      x0 = std::max(x0, (float)box.x);
      x1 = std::min(x1, (float)box.right());
    }
    if (clip->clips_y()) {
      y0 = std::max(y0, (float)box.y);
      y1 = std::min(y1, (float)box.bottom());
    }
    if (has_round_corners && has_rounded_corners(clip->radius())) {
      *has_round_corners = true;
    }
  }
  return {round_to_int(x0), round_to_int(y0), round_to_int(x1), round_to_int(y1)};
}

// The smallest upright rectangle around the transformed one.
static void transform_bounds(const plutovg_matrix_t &matrix, float &x0, float &y0, float &x1,
                             float &y1) {
  float x[4] = {x0, x1, x0, x1};
  float y[4] = {y0, y0, y1, y1};
  for (int i = 0; i < 4; i++) {
    plutovg_matrix_map(&matrix, x[i], y[i], &x[i], &y[i]);
  }
  x0 = *std::min_element(x, x + 4);
  x1 = *std::max_element(x, x + 4);
  y0 = *std::min_element(y, y + 4);
  y1 = *std::max_element(y, y + 4);
}

bool PagePainter::begin_item(const position &bounds, const clipping *clip, const ItemHash &hash) {
  float x0 = (float)bounds.x - BOUNDS_MARGIN;
  float y0 = (float)bounds.y - BOUNDS_MARGIN;
  float x1 = (float)bounds.right() + BOUNDS_MARGIN;
  float y1 = (float)bounds.bottom() + BOUNDS_MARGIN;
  if (is_transformed()) {
    transform_bounds(transforms_.back(), x0, y0, x1, y1);
  }
  // Limited to the pass before the conversion to int: a page may put things far outside.
  x0 = std::max(x0, 0.f);
  y0 = std::max(y0, (float)pass_top_);
  x1 = std::min(x1, (float)width_);
  y1 = std::min(y1, (float)pass_bottom_);
  ClipRect area = visible_area(clip);
  area.x0 = std::max(area.x0, (int)floorf(x0));
  area.y0 = std::max(area.y0, (int)floorf(y0));
  area.x1 = std::min(area.x1, (int)ceilf(x1));
  area.y1 = std::min(area.y1, (int)ceilf(y1));
  if (area.x0 >= area.x1 || area.y0 >= area.y1) {
    return false;
  }
  if (band_hashes_) {
    add_to_bands(area, clip, hash);
    return false;
  }
  layers_.mark_painted(area);
  return true;
}

void PagePainter::add_to_bands(const ClipRect &area, const clipping *clip, ItemHash hash) {
  if (painted_area_) {
    painted_area_->x0 = std::min(painted_area_->x0, area.x0);
    painted_area_->y0 = std::min(painted_area_->y0, area.y0);
    painted_area_->x1 = std::max(painted_area_->x1, area.x1);
    painted_area_->y1 = std::max(painted_area_->y1, area.y1);
    return;
  }
  if (!group_hashes_.empty()) {
    hash.add(group_hashes_.back());
  }
  for (; clip; clip = clip->parent()) {
    hash.add(clip->pos()).add(clip->radius());
  }
  const int first = (area.y0 + (int)scroll_top_) / BAND_LINES;
  const int last = (area.y1 - 1 + (int)scroll_top_) / BAND_LINES;
  for (int band = first; band <= last; band++) {
    // The order counts: what comes later covers what came before.
    uint64_t &band_hash = (*band_hashes_)[(size_t)(band - first_measured_band_)];
    band_hash = combine_hashes(band_hash, hash.value());
  }
}

PagePainter::ClippedCanvas::ClippedCanvas(PagePainter &painter, const clipping *clip)
    : canvas_(painter.layers_.canvas()) {
  plutovg_canvas_save(canvas_);
  if (painter.is_transformed()) {
    painter.clip_transformed(canvas_, clip);
    return;
  }
  bool has_round_corners = false;
  const ClipRect area = painter.visible_area(clip, &has_round_corners);
  plutovg_canvas_clip_rect(canvas_, area.x0, area.y0, std::max(0, area.x1 - area.x0),
                           std::max(0, area.y1 - area.y0));
  if (!has_round_corners) {
    return;
  }
  for (; clip; clip = clip->parent()) {
    if (has_rounded_corners(clip->radius())) {
      Path path;
      add_rounded_rect(path, clip->pos(), clip->radius());
      plutovg_canvas_clip_path(canvas_, path);
    }
  }
}

// Under a transform the clips of the elements around it are still where they were: each counts with
// the transforms that were at work when litehtml made it.
void PagePainter::clip_transformed(plutovg_canvas_t *canvas, const clipping *clip) {
  plutovg_matrix_t current;
  plutovg_canvas_get_matrix(canvas, &current);
  for (; clip; clip = clip->parent()) {
    plutovg_matrix_t matrix;
    plutovg_matrix_init_translate(&matrix, 0, (float)-pass_top_);
    const int depth = std::min(clip->transform_depth(), (int)transforms_.size());
    if (depth > 0) {
      plutovg_matrix_multiply(&matrix, &transforms_[(size_t)depth - 1], &matrix);
    }
    plutovg_canvas_set_matrix(canvas, &matrix);
    Path path;
    add_rounded_rect(path, clip->pos(), clip->radius());
    plutovg_canvas_clip_path(canvas, path);
  }
  plutovg_canvas_set_matrix(canvas, &current);
}

// ---- rectangles, the most frequent item besides words ----

void PagePainter::draw_rect(const position &box, uint32_t color, const clipping *clip) {
  const bool is_visible = color >> 24;
  if (is_visible &&
      begin_item(box, clip, hash_of(ItemKind::RECTANGLE).add(box).add((uint64_t)color))) {
    fill_rect(box, color, clip);
  }
}

void PagePainter::fill_rect(const position &box, uint32_t color, const clipping *clip) {
  const unsigned alpha = color >> 24;
  bool has_round_corners = false;
  const ClipRect area = visible_area(clip, &has_round_corners);
  if (is_transformed() || has_round_corners) {
    ClippedCanvas canvas(*this, clip);
    plutovg_canvas_set_rgba(canvas, (color >> 16 & 255) / 255.f, (color >> 8 & 255) / 255.f,
                            (color & 255) / 255.f, alpha / 255.f);
    plutovg_canvas_fill_rect(canvas, box.x, box.y, box.width, box.height);
    return;
  }
  // Straight into the pixels, which is much faster than plutovg.
  const int x0 = std::max(area.x0, round_to_int(box.x));
  const int y0 = std::max(area.y0, round_to_int(box.y));
  int x1 = std::min(area.x1, round_to_int(box.right()));
  int y1 = std::min(area.y1, round_to_int(box.bottom()));
  // A line thinner than a pixel is still a line.
  if (x1 == x0 && (float)box.width > 0 && x0 < area.x1) {
    x1++;
  }
  if (y1 == y0 && (float)box.height > 0 && y0 < area.y1) {
    y1++;
  }
  if (x0 >= x1) {
    return;
  }
  if (alpha == 255) {
    for (int y = y0; y < y1; y++) {
      uint32_t *row = layers_.row(y);
      std::fill(row + x0, row + x1, color);
    }
    return;
  }
  const uint32_t source = (scale_channels(color, alpha) & 0x00ffffff) | alpha << 24;
  for (int y = y0; y < y1; y++) {
    uint32_t *row = layers_.row(y);
    for (int x = x0; x < x1; x++) {
      row[x] = blend_over(source, row[x]);
    }
  }
}

// ---- opacity and transforms ----

ItemHash PagePainter::hash_of_group(ItemKind kind) const {
  ItemHash hash = hash_of(kind);
  if (!group_hashes_.empty()) {
    hash.add(group_hashes_.back());
  }
  return hash;
}

void PagePainter::push_opacity(uint_ptr, float opacity) {
  if (band_hashes_) {
    group_hashes_.push_back(hash_of_group(ItemKind::OPACITY).add_fine(opacity).value());
    return;
  }
  layers_.push(opacity);
}

void PagePainter::pop_opacity(uint_ptr) {
  if (band_hashes_) {
    group_hashes_.pop_back();
  } else {
    layers_.pop();
  }
}

void PagePainter::push_transform(uint_ptr, const transform_matrix &matrix) {
  const plutovg_matrix_t own = {(float)matrix.xx, (float)matrix.yx, (float)matrix.xy,
                                (float)matrix.yy, (float)matrix.x0, (float)matrix.y0};
  plutovg_matrix_t to_window = own;
  if (is_transformed()) {
    plutovg_matrix_multiply(&to_window, &own, &transforms_.back());
  }
  transforms_.push_back(to_window);

  if (band_hashes_) {
    // The matrix works on places in the window. The hash takes the same transform for places
    // counted from the top of the page, so that it does not depend on scrolling.
    const plutovg_matrix_t &m = to_window;
    const float page_e = m.e - m.c * scroll_top_;
    const float page_f = m.f - m.d * scroll_top_ + scroll_top_;
    ItemHash hash = hash_of_group(ItemKind::TRANSFORM);
    hash.add_fine(m.a).add_fine(m.b).add_fine(m.c).add_fine(m.d);
    group_hashes_.push_back(hash.add_length(page_e).add_length(page_f).value());
    return;
  }
  plutovg_canvas_save(layers_.canvas());
  plutovg_canvas_transform(layers_.canvas(), &own);
}

void PagePainter::pop_transform(uint_ptr) {
  transforms_.pop_back();
  if (band_hashes_) {
    group_hashes_.pop_back();
  } else {
    plutovg_canvas_restore(layers_.canvas());
  }
}

// ---- what the container is like ----

// Where the window is in the page. litehtml needs its place for elements that stay in the window.
void PagePainter::get_viewport(position &viewport) const {
  viewport = position(0, scroll_top_, width_, height_);
}

void PagePainter::get_media_features(media_features &media) const {
  media.type = media_type_screen;
  media.width = media.device_width = width_;
  media.height = media.device_height = height_;
  media.color = 8;
  media.color_index = 0;
  media.monochrome = 0;
  media.resolution = 96;
  media.hover = media.any_hover = media_hover_none;
  media.pointer = media.any_pointer = media_pointer_coarse;
}

// litehtml does not ask for it as long as it does not know :lang().
void PagePainter::get_language(std::string &language, std::string &culture) const {
  language.clear();
  culture.clear();
}
