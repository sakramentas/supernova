// SPDX-License-Identifier: MIT
#include "engine/page_area.h"

void PageArea::update() {
  resize(view_.width);
}

bool PageArea::resize(int window_width) {
  const int top = shell_.page_top();
  const int height = shell_.page_height();
  const bool has_moved = top != last_top_;
  const bool has_new_size = window_width != view_.width || height != view_.height;
  last_top_ = top;

  view_.bottom_inset = shell_.covered_lines();
  if (has_new_size) {
    view_.resize(window_width, height);
    view_.layout();
  }
  /* The page may stand further down than it can now. */
  view_.scroll_to(view_.scroll_top);

  if (has_moved || has_new_size) {
    presenter_.request_full_repaint(); // the window shows it at another place
  } else {
    presenter_.request_repaint();
  }
  return has_new_size;
}
