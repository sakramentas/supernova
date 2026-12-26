// SPDX-License-Identifier: MIT
#include "engine/page_presenter.h"

#include <algorithm>
#include <cstdlib>

#include "engine/log.h"
#include "engine/video_controller.h"

/* Taller things stay as they are. */
static constexpr float MAX_HIGHLIGHT_HEIGHT = 260;

unsigned short *PagePresenter::page_pixels() {
  return window_.line(shell_.page_top());
}

void PagePresenter::mark_painted(int from, int to) {
  window_.mark_changed(from, to);
  shell_.page_was_painted(from, to);
}

void PagePresenter::request_full_repaint() {
  view_.invalidate();
  needs_repaint_ = true;
}

void PagePresenter::restore_lines(int from, int to) {
  const int top = shell_.page_top();
  view_.copy_lines(page_pixels(), window_.width(), from - top, to - top);
  mark_painted(from, to);
}

/* ---- the highlight ---- */

void PagePresenter::highlight(int node) {
  const auto element = view_.pressable_ancestor(node);
  float box[4]; // x, y, width, height
  if (!element || !view_.element_box(element, box) || box[3] > MAX_HIGHLIGHT_HEIGHT) {
    return;
  }
  if (highlight_.has_changed) {
    request_full_repaint(); // the last one has not been taken away yet
  }
  highlight_.is_on = true;
  highlight_.has_changed = true;
  highlight_.left = std::max(0, (int)box[0]);
  highlight_.top = std::max(0, (int)box[1]);
  highlight_.right = std::min(view_.width, (int)(box[0] + box[2]));
  highlight_.bottom = std::min(view_.height, (int)(box[1] + box[3]));
}

void PagePresenter::remove_highlight() {
  if (highlight_.is_on) {
    highlight_.is_on = false;
    highlight_.has_changed = true;
  }
}

/* An RGB565 pixel with a quarter of middle grey mixed in, all three colours at once. The mask
 * removes the bits that the shift moves over from the next colour. */
static unsigned short lighter(unsigned short pixel) {
  constexpr unsigned QUARTER_MASK = 0x39e7;
  constexpr unsigned MIDDLE_GREY = 0x7bef;
  return (unsigned short)((pixel >> 2 & QUARTER_MASK) * 3 + (MIDDLE_GREY >> 2 & QUARTER_MASK));
}

void PagePresenter::paint_highlight() {
  const int top = highlight_.top;
  const int bottom = std::min(highlight_.bottom, shell_.visible_page_lines());
  /* Always from the page's own pixels, or they would become lighter with every painting. */
  view_.copy_lines(page_pixels(), window_.width(), top, bottom);
  if (highlight_.is_on) {
    for (int y = top; y < bottom; y++) {
      unsigned short *line = page_pixels() + (size_t)y * window_.width();
      for (int x = highlight_.left; x < highlight_.right; x++) {
        line[x] = lighter(line[x]);
      }
    }
  }
  if (top < bottom) {
    mark_painted(shell_.page_top() + top, shell_.page_top() + bottom);
  }
  highlight_.has_changed = false;
}

/* ---- the page ---- */

void PagePresenter::paint_page(int *from, int *to) {
  const unsigned started_at = host_.ticks();
  if (view_.paint(page_pixels(), window_.width(), shell_.visible_page_lines(), from, to)) {
    const int top = shell_.page_top();
    mark_painted(top + *from, top + *to);
    if (video_.overlaps_lines(top + *from, top + *to)) {
      shell_.video_controls().invalidate();
    }
  }
  last_paint_ms_ = host_.ticks() - started_at;
  verify(*from, *to);
}

void PagePresenter::paint() {
  if (video_.is_full_screen()) {
    if (needs_repaint_) {
      const int top = shell_.page_top();
      video_.paint_full_screen(top, top + shell_.visible_page_lines());
      shell_.video_controls().invalidate();
    }
    needs_repaint_ = false;
    highlight_.has_changed = false;
    return;
  }

  int from = 0;
  int to = 0;
  if (needs_repaint_) {
    paint_page(&from, &to);
    needs_repaint_ = false;
  }
  const bool was_painted_over = highlight_.is_on && from < highlight_.bottom && to > highlight_.top;
  if (highlight_.has_changed || was_painted_over) {
    paint_highlight();
  }
}

/* The View paints only what has changed. With VERIFY_PAINT=1 the desktop program compares each
 * result with a complete painting, and logs how many lines differ. */
void PagePresenter::verify(int from, int to) {
#ifdef __arm__
  (void)from;
  (void)to;
#else
  static const bool is_wanted = getenv("VERIFY_PAINT") != nullptr;
  if (!is_wanted || highlight_.is_on || highlight_.has_changed || video_.is_open()) {
    return;
  }
  static unsigned bands_before;
  const int wrong_lines =
      view_.count_wrong_pixels(page_pixels(), window_.width(), shell_.visible_page_lines());
  log_line(host_, "[verify] %u bands drawn, lines %d to %d, %d lines wrong",
           view_.bands_drawn - bands_before, from, to, wrong_lines);
  bands_before = view_.bands_drawn;
#endif
}
