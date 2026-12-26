// SPDX-License-Identifier: MIT
//
// PagePainter: fonts, words and list markers.
#include <algorithm>
#include <cmath>

#include "engine/render/drawing.h"
#include "engine/render/page_painter.h"
#include "engine/text/utf8.h"

using namespace litehtml;

namespace {

// There is a regular and a semibold face. This is the first weight for the latter.
const int SEMIBOLD_FROM_WEIGHT = 550;

// What litehtml's font handles point to.
struct PageFont {
  Font font;
  bool underline;
  bool strike_through;
  bool has_line_color; // false: the lines have the color of the text
  uint32_t line_color;
};

const PageFont &page_font(uint_ptr handle) {
  return *(const PageFont *)handle;
}

} // namespace

// The family and italics have no influence: there is only one family without italics.
uint_ptr PagePainter::create_font(const font_description &description, const document *,
                                  font_metrics *metrics) {
  auto result = new PageFont{};
  Font &font = result->font;
  font.face = description.weight >= SEMIBOLD_FROM_WEIGHT ? FONT_SEMIBOLD : FONT_REGULAR;
  font.size = std::max(1.f, (float)description.size);
  font_measure(font);
  result->underline = description.decoration_line & text_decoration_line_underline;
  result->strike_through = description.decoration_line & text_decoration_line_line_through;
  result->has_line_color = !description.decoration_color.is_current_color;
  result->line_color = to_argb(description.decoration_color);
  if (metrics) {
    metrics->font_size = description.size;
    metrics->ascent = font.ascent;
    metrics->descent = font.descent;
    metrics->height = font.line_height;
    metrics->x_height = font.x_height;
    metrics->ch_width = font.zero_width;
    metrics->draw_spaces = result->underline || result->strike_through;
    metrics->sub_shift = description.size / 5.f;
    metrics->super_shift = description.size / 3.f;
  }
  return (uint_ptr)result;
}

void PagePainter::delete_font(uint_ptr font) {
  delete (PageFont *)font;
}

pixel_t PagePainter::text_width(const char *text, uint_ptr font) {
  return ::text_width(page_font(font).font, text);
}

// Knows the letters of ASCII and Latin-1, where the small letter is always 32 after the capital.
void PagePainter::transform_text(std::string &text, text_transform transform) {
  if (transform == text_transform_none) {
    return;
  }
  const unsigned MULTIPLICATION_SIGN = 0xd7;
  const unsigned DIVISION_SIGN = 0xf7;
  std::string result;
  bool is_first = true;
  for (const char *rest = text.c_str(); *rest;) {
    unsigned c = utf8_next(rest);
    const bool is_lower = (c >= 'a' && c <= 'z') || (c >= 0xe0 && c <= 0xfe && c != DIVISION_SIGN);
    const bool is_upper =
        (c >= 'A' && c <= 'Z') || (c >= 0xc0 && c <= 0xde && c != MULTIPLICATION_SIGN);
    const bool wants_upper = transform == text_transform_uppercase ||
                             (transform == text_transform_capitalize && is_first);
    if (is_lower && wants_upper) {
      c -= 32;
    } else if (is_upper && transform == text_transform_lowercase) {
      c += 32;
    }
    utf8_append(result, c);
    is_first = false;
  }
  text = result;
}

void PagePainter::draw_text(uint_ptr, const char *text, const draw_text_opt &options) {
  const PageFont &style = page_font(options.font);
  const Font &font = style.font;
  const uint32_t color = to_argb(options.color);
  const bool is_visible = color >> 24;
  if (!is_visible) {
    return;
  }
  const float x = options.pos.x;
  const float width = options.pos.width;
  // The box is as high as the line. Half of the font's line gap is above the text.
  const float line_gap = font.line_height - font.ascent - font.descent;
  const float baseline = (float)options.pos.y + line_gap / 2 + font.ascent;

  ItemHash hash = hash_of(ItemKind::TEXT);
  hash.add((uint64_t)color).add(text).add(position(x, baseline, 0, 0));
  hash.add_length(font.size);
  hash.add((uint64_t)(font.face << 2 | style.underline << 1 | (int)style.strike_through));
  if (style.has_line_color) {
    hash.add((uint64_t)style.line_color);
  }
  const position bounds(x, baseline - font.ascent - 2, width + font.size / 2,
                        font.ascent + font.descent + 4);
  if (!begin_item(bounds, options.clip, hash)) {
    return;
  }

  if (is_transformed()) {
    ClippedCanvas canvas(*this, options.clip);
    Path outline;
    text_path(outline, font, x, baseline, text);
    const plutovg_color_t canvas_color = to_plutovg(options.color);
    plutovg_canvas_set_color(canvas, &canvas_color);
    plutovg_canvas_fill_path(canvas, outline);
  } else {
    text_draw(layers_.row(0), width_, visible_area(options.clip), font, x, baseline, text, color);
  }

  const float line_width = std::max(1.f, roundf(font.size / 14));
  const uint32_t line_color = style.has_line_color ? style.line_color : color;
  if (style.underline) {
    const float y = roundf(baseline + font.descent * .35f);
    fill_rect(position(x, y, width, line_width), line_color, options.clip);
  }
  if (style.strike_through) {
    const float y = roundf(baseline - font.x_height / 2);
    fill_rect(position(x, y, width, line_width), line_color, options.clip);
  }
}

// Shadows of text are not blurred. Half as strong, a sharp one comes near to a blurred one.
void PagePainter::draw_text_shadow(uint_ptr context, const char *text,
                                   const text_shadow_paint &shadow, const draw_text_opt &options) {
  draw_text_opt shadow_options = options;
  shadow_options.pos.x += shadow.x;
  shadow_options.pos.y += shadow.y;
  shadow_options.color = shadow.color;
  if ((float)shadow.blur > 0) {
    shadow_options.color.alpha /= 2;
  }
  draw_text(context, text, shadow_options);
}

void PagePainter::draw_list_marker(uint_ptr, const list_marker &marker, const clipping *clip) {
  switch (marker.marker_type) {
  case list_style_type_disc:
  case list_style_type_circle:
    draw_bullet(marker, clip);
    break;
  case list_style_type_disclosure_closed:
  case list_style_type_disclosure_open:
    draw_disclosure_triangle(marker, clip);
    break;
  default: // a square; numbers and letters come as text
    draw_rect(marker.pos, to_argb(marker.color), clip);
  }
}

void PagePainter::draw_bullet(const list_marker &marker, const clipping *clip) {
  const bool is_filled = marker.marker_type == list_style_type_disc;
  const float size = marker.pos.height;
  const position bounds(marker.pos.x, marker.pos.y, size + 5, size + 5);
  const ItemKind kind = is_filled ? ItemKind::DISC_MARKER : ItemKind::CIRCLE_MARKER;
  if (!begin_item(bounds, clip, hash_of(kind).add(marker.pos).add(marker.color))) {
    return;
  }
  ClippedCanvas canvas(*this, clip);
  const plutovg_color_t color = to_plutovg(marker.color);
  plutovg_canvas_set_color(canvas, &color);
  const float radius = std::max(2.f, size / 2);
  Path circle;
  plutovg_path_add_circle(circle, (float)marker.pos.x + radius, (float)marker.pos.y + radius,
                          radius);
  if (is_filled) {
    plutovg_canvas_fill_path(canvas, circle);
  } else {
    plutovg_canvas_stroke_path(canvas, circle);
  }
}

// The triangle of <summary>: to the right when closed, down when open.
void PagePainter::draw_disclosure_triangle(const list_marker &marker, const clipping *clip) {
  const bool is_open = marker.marker_type == list_style_type_disclosure_open;
  // litehtml gives the place of a disc, which is too small for a triangle.
  const float size = (float)marker.pos.height * 1.7f;
  const float x = marker.pos.x;
  const float y = (float)marker.pos.y - ((float)marker.pos.height * .35f);
  const ItemKind kind = is_open ? ItemKind::OPEN_MARKER : ItemKind::CLOSED_MARKER;
  if (!begin_item(position(x, y, size + 1, size + 1), clip,
                  hash_of(kind).add(marker.pos).add(marker.color))) {
    return;
  }
  ClippedCanvas canvas(*this, clip);
  const plutovg_color_t color = to_plutovg(marker.color);
  plutovg_canvas_set_color(canvas, &color);
  const float inset = size * .13f;
  Path triangle;
  if (is_open) {
    plutovg_path_move_to(triangle, x, y + inset);
    plutovg_path_line_to(triangle, x + size, y + inset);
    plutovg_path_line_to(triangle, x + size / 2, y + size - inset);
  } else {
    plutovg_path_move_to(triangle, x + inset, y);
    plutovg_path_line_to(triangle, x + size - inset, y + size / 2);
    plutovg_path_line_to(triangle, x + inset, y + size);
  }
  plutovg_path_close(triangle);
  plutovg_canvas_fill_path(canvas, triangle);
}
