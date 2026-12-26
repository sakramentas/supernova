// SPDX-License-Identifier: MIT
#include "engine/window.h"

#include <algorithm>
#include <cstring>

void Window::resize(int width, int height) {
  width_ = width;
  height_ = height;
  pixels_.assign((size_t)width * height, 0);
}

void Window::mark_changed(int from, int to) {
  first_changed_ = std::min(first_changed_, from);
  end_changed_ = std::max(end_changed_, to);
  has_changes_ = true;
}

bool Window::copy_changes(unsigned short *out, unsigned stride, int *from, int *to) {
  if (!has_changes_) {
    return false;
  }
  *from = std::max(0, first_changed_);
  *to = std::min(height_, end_changed_);
  has_changes_ = false;
  first_changed_ = NO_LINE;
  end_changed_ = 0;
  for (int y = *from; y < *to; y++) {
    memcpy(out + (size_t)y * stride, line(y), (size_t)width_ * sizeof(unsigned short));
  }
  return *from < *to;
}
