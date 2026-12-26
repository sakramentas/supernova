// SPDX-License-Identifier: MIT
#include "engine/render/drawing.h"

#include <litehtml/render_item.h>

using namespace litehtml;

bool has_rounded_corners(const border_radiuses &radii) {
  return radii.top_left_x.value() > 0 || radii.top_right_x.value() > 0 ||
         radii.bottom_right_x.value() > 0 || radii.bottom_left_x.value() > 0;
}

void add_rounded_rect(plutovg_path_t *path, const position &box, const border_radiuses &radii) {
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

bool get_border_box(const element::ptr &element, position &box) {
  const auto item = element ? element->get_render_item() : nullptr;
  if (!item) {
    return false;
  }
  const position content = item->get_placement();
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
