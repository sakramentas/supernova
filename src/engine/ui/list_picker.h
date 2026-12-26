// SPDX-License-Identifier: MIT
//
// The list that a <select> opens, at the lower end of the window.
#pragma once
#include "engine/ui/painter.h"
#include <string>
#include <vector>

class ListPicker {
public:
  // `chosen` is the row that is chosen now, or -1. `page_top` and `bottom` say how much room
  // there is.
  void open(const std::vector<std::string> &rows, int chosen, int width, int page_top, int bottom);
  void layout(int width, int page_top, int bottom);
  void close();

  bool is_open() const { return open_; }

  int top() const { return top_; }

  void press(int y);
  void move(int y);
  // Returns the row that was touched, or -1 if the finger has scrolled the list.
  int release();
  void cancel();

  void invalidate() { stale_ = true; }

  void paint(Painter &painter);

private:
  int row_at(int y) const;
  void paint_row(Painter &painter, int index) const;

  bool open_ = false, stale_ = false;
  std::vector<std::string> rows_;
  int chosen_ = -1;
  int width_ = 0, top_ = 0, bottom_ = 0;
  int scroll_ = 0; // in pixels

  bool touched_ = false, has_moved_ = false;
  int pressed_row_ = -1;
  int press_y_ = 0, last_y_ = 0;
};
