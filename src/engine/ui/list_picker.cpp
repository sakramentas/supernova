// SPDX-License-Identifier: MIT
#include "engine/ui/list_picker.h"
#include "engine/ui/theme.h"
#include <algorithm>
#include <cstdlib>

namespace {

constexpr int ROW_HEIGHT = theme::LIST_ROW_HEIGHT;
constexpr int MIN_VISIBLE_ROWS = 3;
constexpr int ROWS_LEFT_TO_PAGE = 3; // a part of the page stays in sight above a long list
constexpr int SCROLL_THRESHOLD = 12; // a finger is never quite still

} // namespace

void ListPicker::open(const std::vector<std::string> &rows, int chosen, int width, int page_top,
                      int bottom) {
  open_ = true;
  rows_ = rows;
  chosen_ = chosen;
  cancel();
  layout(width, page_top, bottom);
}

void ListPicker::layout(int width, int page_top, int bottom) {
  if (!open_) {
    return;
  }
  width_ = width;
  bottom_ = bottom;
  int count = (int)rows_.size();
  int room = std::max(MIN_VISIBLE_ROWS, (bottom - page_top) / ROW_HEIGHT - ROWS_LEFT_TO_PAGE);
  int visible = std::max(1, std::min(count, room));
  top_ = bottom - visible * ROW_HEIGHT;
  int first = std::max(0, std::min(count - visible, chosen_ - visible / 2));
  scroll_ = first * ROW_HEIGHT;
  stale_ = true;
}

void ListPicker::close() {
  open_ = stale_ = false;
  rows_.clear();
  cancel();
}

int ListPicker::row_at(int y) const {
  return (y - top_ + scroll_) / ROW_HEIGHT;
}

void ListPicker::press(int y) {
  touched_ = true;
  has_moved_ = false;
  press_y_ = last_y_ = y;
  pressed_row_ = row_at(y);
  stale_ = true;
}

void ListPicker::move(int y) {
  if (!touched_) {
    return;
  }
  has_moved_ |= std::abs(y - press_y_) > SCROLL_THRESHOLD;
  if (has_moved_) {
    int furthest = std::max(0, (int)rows_.size() * ROW_HEIGHT - (bottom_ - top_));
    int scroll = std::max(0, std::min(furthest, scroll_ + last_y_ - y));
    stale_ |= scroll != scroll_ || pressed_row_ >= 0;
    scroll_ = scroll;
    pressed_row_ = -1;
  }
  last_y_ = y;
}

int ListPicker::release() {
  int row = pressed_row_;
  cancel();
  return row < (int)rows_.size() ? row : -1;
}

void ListPicker::cancel() {
  touched_ = has_moved_ = false;
  pressed_row_ = -1;
  stale_ = open_;
}

void ListPicker::paint(Painter &painter) {
  if (!open_ || !stale_) {
    return;
  }
  stale_ = false;
  for (int row = scroll_ / ROW_HEIGHT; row * ROW_HEIGHT - scroll_ < bottom_ - top_; row++) {
    paint_row(painter, row);
  }
}

void ListPicker::paint_row(Painter &painter, int index) const {
  Rect rect = {0, top_ + index * ROW_HEIGHT - scroll_, width_, ROW_HEIGHT};
  bool chosen = index == chosen_;
  painter.begin(rect, index == pressed_row_ ? theme::PRESSED : theme::MIDNIGHT);
  painter.round_rect(0, (float)rect.y, (float)rect.w, 1, 0, theme::OUTLINE);
  if (index < (int)rows_.size()) {
    painter.text(30, rect.center_y() + 9, rows_[(size_t)index], 24,
                 chosen ? theme::LILAC : theme::TEXT, chosen, width_ - 20);
  }
  // The first row may begin above the list and must not run into the page there.
  painter.end(std::max(0, top_ - rect.y));
}
