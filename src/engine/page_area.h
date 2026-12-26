/* SPDX-License-Identifier: MIT
 *
 * The part of the window that is left for the page. It changes when the toolbar or the navigation
 * bar comes or goes, and when the keyboard or a list covers the lower end of the page.
 */
#pragma once

#include "engine/page_presenter.h"
#include "engine/ui/shell.h"
#include "engine/view.h"

class PageArea {
public:
  PageArea(Shell &shell, View &view, PagePresenter &presenter)
      : shell_(shell), view_(view), presenter_(presenter) {}

  /* Fits the View into what the Shell leaves. To be called whenever that may have changed.
   *
   * Lines that are only covered do not lead to a new layout. The page can be scrolled further by as
   * many instead, so that its end can still be reached. */
  void update();

  /* The same for a window of another width. Returns true if the page has another size now. */
  bool resize(int window_width);

private:
  Shell &shell_;
  View &view_;
  PagePresenter &presenter_;
  int last_top_ = 0;
};
