// SPDX-License-Identifier: MIT
//
// PagePainter: check boxes, radio buttons, the arrow of a <select> and scroll bars.
#include <algorithm>

#include "engine/render/drawing.h"
#include "engine/render/page_painter.h"

using namespace litehtml;

namespace {

struct Color {
  float red, green, blue;
};

const Color BLUE = {.1f, .45f, .9f};
const Color GREY = {.5f, .5f, .5f};
const Color DISABLED_GREY = {.6f, .6f, .6f};
const Color WHITE = {1, 1, 1};

const float LINE_WIDTH = 2;

void set_color(plutovg_canvas_t *canvas, const Color &color) {
  plutovg_canvas_set_rgb(canvas, color.red, color.green, color.blue);
}

} // namespace

void PagePainter::draw_checkbox(uint_ptr, const position &box, bool checked, bool disabled,
                                const clipping *clip) {
  const uint64_t state = checked | disabled << 1;
  if (!begin_item(box, clip, hash_of(ItemKind::CHECKBOX).add(box).add(state))) {
    return;
  }
  ClippedCanvas canvas(*this, clip);
  const float side = std::min((float)box.width, (float)box.height) - LINE_WIDTH;
  const float x = (float)box.x + ((float)box.width - side) / 2;
  const float y = (float)box.y + ((float)box.height - side) / 2;
  const float corner = side / 5;
  Path square;
  plutovg_path_add_round_rect(square, x, y, side, side, corner, corner);
  if (!checked) {
    set_color(canvas, GREY);
    plutovg_canvas_set_line_width(canvas, LINE_WIDTH);
    plutovg_canvas_stroke_path(canvas, square);
    return;
  }
  set_color(canvas, disabled ? DISABLED_GREY : BLUE);
  plutovg_canvas_fill_path(canvas, square);
  Path tick;
  plutovg_path_move_to(tick, x + side * .22f, y + side * .52f);
  plutovg_path_line_to(tick, x + side * .42f, y + side * .72f);
  plutovg_path_line_to(tick, x + side * .78f, y + side * .3f);
  set_color(canvas, WHITE);
  plutovg_canvas_set_line_width(canvas, side / 8);
  plutovg_canvas_stroke_path(canvas, tick);
}

void PagePainter::draw_radio(uint_ptr, const position &box, bool checked, bool,
                             const clipping *clip) {
  if (!begin_item(box, clip, hash_of(ItemKind::RADIO_BUTTON).add(box).add((uint64_t)checked))) {
    return;
  }
  ClippedCanvas canvas(*this, clip);
  const float radius = std::min((float)box.width, (float)box.height) / 2 - 1;
  const float x = (float)box.x + (float)box.width / 2;
  const float y = (float)box.y + (float)box.height / 2;
  Path circle;
  plutovg_path_add_circle(circle, x, y, radius);
  set_color(canvas, checked ? BLUE : GREY);
  plutovg_canvas_set_line_width(canvas, LINE_WIDTH);
  plutovg_canvas_stroke_path(canvas, circle);
  if (checked) {
    Path dot;
    plutovg_path_add_circle(dot, x, y, radius * .55f);
    plutovg_canvas_fill_path(canvas, dot);
  }
}

void PagePainter::draw_combobox_marker(uint_ptr, const position &box, const web_color &color,
                                       const clipping *clip) {
  if (!begin_item(box, clip, hash_of(ItemKind::SELECT_ARROW).add(box).add(color))) {
    return;
  }
  ClippedCanvas canvas(*this, clip);
  const float x = (float)box.x + (float)box.width / 2;
  const float y = (float)box.y + (float)box.height / 2;
  const float size = std::min((float)box.width, (float)box.height) / 4;
  Path arrow;
  plutovg_path_move_to(arrow, x - size, y - size / 2);
  plutovg_path_line_to(arrow, x, y + size / 2);
  plutovg_path_line_to(arrow, x + size, y - size / 2);
  const plutovg_color_t canvas_color = to_plutovg(color);
  plutovg_canvas_set_color(canvas, &canvas_color);
  plutovg_canvas_set_line_width(canvas, LINE_WIDTH);
  plutovg_canvas_stroke_path(canvas, arrow);
}

// Only the thumb: it shows that there is more; scrolling is done on the content itself.
void PagePainter::draw_scrollbar(uint_ptr, scrollbar_type, const position &, const position &thumb,
                                 const web_color &, const web_color &thumb_color,
                                 const clipping *clip) {
  draw_rect(thumb, to_argb(thumb_color), clip);
}
