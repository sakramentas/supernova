/* SPDX-License-Identifier: MIT
 *
 * The picture of the browser's whole window: the toolbar on top, the page below it, and the
 * keyboard or a list over the page. Everybody draws into it; the host fetches the lines that have
 * changed. What the lines show is the business of Shell, PagePresenter and VideoController.
 */
#pragma once

#include <cstddef>
#include <vector>

class Window {
public:
  /* The new picture is black. */
  void resize(int width, int height);

  int width() const { return width_; }

  /* RGB565, width() pixels in each line without a gap. */
  unsigned short *pixels() { return pixels_.data(); }

  unsigned short *line(int y) { return pixels_.data() + (size_t)y * width_; }

  /* The host has to fetch the lines from..to-1. */
  void mark_changed(int from, int to);

  bool has_changes() const { return has_changes_; }

  /* Copies the changed lines and forgets that they have changed. Returns false if there are none.
   * stride: pixels from one line of `out` to the next. */
  bool copy_changes(unsigned short *out, unsigned stride, int *from, int *to);

private:
  static constexpr int NO_LINE = 1 << 20;

  std::vector<unsigned short> pixels_;
  int width_ = 0;
  int height_ = 0;
  bool has_changes_ = false;
  int first_changed_ = NO_LINE;
  int end_changed_ = 0;
};
