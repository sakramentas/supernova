/* SPDX-License-Identifier: MIT
 *
 * Brings the page's picture from the View into the window, and makes the link or button under the
 * finger lighter at once, before the page has thought about the touch.
 */
#pragma once

#include "abi/engine_api.h"
#include "engine/ui/shell.h"
#include "engine/view.h"
#include "engine/window.h"

class VideoController;

class PagePresenter {
public:
  PagePresenter(const EngineHost &host, Window &window, Shell &shell, View &view,
                VideoController &video)
      : host_(host), window_(window), shell_(shell), view_(view), video_(video) {}

  /* The page does not look any more as it was painted: its content has changed or it was
   * scrolled. The View knows which lines that means. */
  void request_repaint() { needs_repaint_ = true; }

  /* The same if something else has been drawn over the page. */
  void request_full_repaint();

  /* node: the DOM node under the finger. Only what can be pressed is highlighted. */
  void highlight(int node);
  void remove_highlight();

  bool has_work() const { return needs_repaint_ || highlight_.has_changed; }

  void paint();

  /* Puts the page's picture back into the lines from..to-1 of the window, where something had been
   * drawn over it. */
  void restore_lines(int from, int to);

  /* For EngineApi.stats. */
  unsigned last_paint_ms() const { return last_paint_ms_; }

private:
  /* The first pixel of the page in the window. */
  unsigned short *page_pixels();
  /* from, to: lines of the window */
  void mark_painted(int from, int to);

  void paint_page(int *from, int *to);
  void paint_highlight();
  void verify(int from, int to);

  const EngineHost &host_;
  Window &window_;
  Shell &shell_;
  View &view_;
  VideoController &video_;

  bool needs_repaint_ = false;
  unsigned last_paint_ms_ = 0;

  /* What is lighter now. Like all lines of the page it is counted from the top of the page's part
   * of the window. */
  struct Highlight {
    bool is_on = false;
    /* The window does not show yet that it was switched on or off. */
    bool has_changed = false;
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;
  } highlight_;
};
