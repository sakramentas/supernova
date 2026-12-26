// SPDX-License-Identifier: MIT
//
// A rectangle in the window, in pixels.
#pragma once

struct Rect {
  int x = 0, y = 0, w = 0, h = 0;

  int right() const { return x + w; }

  int bottom() const { return y + h; }

  float center_x() const { return x + w / 2.f; }

  float center_y() const { return y + h / 2.f; }

  bool contains(int px, int py) const {
    return px >= x && px < right() && py >= y && py < bottom();
  }

  bool operator==(const Rect &other) const {
    return x == other.x && y == other.y && w == other.w && h == other.h;
  }

  bool operator!=(const Rect &other) const { return !(*this == other); }
};
