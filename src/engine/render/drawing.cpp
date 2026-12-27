// SPDX-License-Identifier: MIT
#include "engine/render/drawing.h"

#include <litehtml/render_item.h>

using namespace litehtml;

bool has_rounded_corners(const border_radiuses &radii) {
  return radii.top_left_x.value() > 0 || radii.top_right_x.value() > 0 ||
         radii.bottom_right_x.value() > 0 || radii.bottom_left_x.value() > 0;
}

void add_rounded_rect(plutovg_path_t *path, const position &box, const border_radiuses &requested) {
  border_radiuses radii = requested;
  radii.fix_values(box.width, box.height);
  // The control points of a cubic curve that follows a quarter of an ellipse, as a part of its
  // radius.
  const float k = .5522848f;
  const float left = box.x;
  const float top = box.y;
  const float right = box.right();
  const float bottom = box.bottom();
  if (!has_rounded_corners(radii)) {
    plutovg_path_add_rect(path, left, top, right - left, bottom - top);
    return;
  }
  const float top_left_x = radii.top_left_x;
  const float top_left_y = radii.top_left_y;
  const float top_right_x = radii.top_right_x;
  const float top_right_y = radii.top_right_y;
  const float bottom_right_x = radii.bottom_right_x;
  const float bottom_right_y = radii.bottom_right_y;
  const float bottom_left_x = radii.bottom_left_x;
  const float bottom_left_y = radii.bottom_left_y;

  plutovg_path_move_to(path, left + top_left_x, top);
  plutovg_path_line_to(path, right - top_right_x, top);
  plutovg_path_cubic_to(path, right - top_right_x + top_right_x * k, top, right,
                        top + top_right_y - top_right_y * k, right, top + top_right_y);
  plutovg_path_line_to(path, right, bottom - bottom_right_y);
  plutovg_path_cubic_to(path, right, bottom - bottom_right_y + bottom_right_y * k,
                        right - bottom_right_x + bottom_right_x * k, bottom, right - bottom_right_x,
                        bottom);
  plutovg_path_line_to(path, left + bottom_left_x, bottom);
  plutovg_path_cubic_to(path, left + bottom_left_x - bottom_left_x * k, bottom, left,
                        bottom - bottom_left_y + bottom_left_y * k, left, bottom - bottom_left_y);
  plutovg_path_line_to(path, left, top + top_left_y);
  plutovg_path_cubic_to(path, left, top + top_left_y - top_left_y * k,
                        left + top_left_x - top_left_x * k, top, left + top_left_x, top);
  plutovg_path_close(path);
}

// An inline element, such as a link in a text, has a box in each line. `place` is that of the item.
static bool get_box_around_lines(const render_item &item, const position &place, position &box) {
  bool has_boxes = false;
  float right = 0;
  float bottom = 0;
  item.for_inline_boxes([&](const position &line, bool is_first, bool) {
    box.x = is_first ? (float)line.x : std::min((float)box.x, (float)line.x);
    box.y = is_first ? (float)line.y : std::min((float)box.y, (float)line.y);
    right = is_first ? (float)line.right() : std::max(right, (float)line.right());
    bottom = is_first ? (float)line.bottom() : std::max(bottom, (float)line.bottom());
    has_boxes = true;
    return true;
  });
  if (has_boxes) {
    box.width = right - (float)box.x;
    box.height = bottom - (float)box.y;
    box.x += place.x;
    box.y += place.y;
  }
  return has_boxes;
}

bool get_border_box(const element::ptr &element, position &box) {
  const auto item = element ? element->get_render_item() : nullptr;
  if (!item) {
    return false;
  }
  const position content = item->get_placement();
  if (get_box_around_lines(*item, content, box)) {
    return true;
  }
  if (item->background_origin_box(box)) { // rows of a table have only the area of their cells
    box.x += content.x;
    box.y += content.y;
    return true;
  }
  const auto padding = item->get_paddings();
  const auto border = item->get_borders();
  const float left = (float)padding.left + (float)border.left;
  const float top = (float)padding.top + (float)border.top;
  box.x = (float)content.x - left;
  box.y = (float)content.y - top;
  box.width = (float)content.width + left + (float)padding.right + (float)border.right;
  box.height = (float)content.height + top + (float)padding.bottom + (float)border.bottom;
  return true;
}
