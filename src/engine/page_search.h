/* SPDX-License-Identifier: MIT
 *
 * "Find in page": between the bar in the Shell, where the words are typed, and the View, which
 * marks them.
 */
#pragma once

#include <string>

#include "engine/page_presenter.h"
#include "engine/ui/shell.h"
#include "engine/view.h"

class PageSearch {
public:
  PageSearch(Shell &shell, View &view, PagePresenter &presenter)
      : shell_(shell), view_(view), presenter_(presenter) {}

  /* The person has typed. The search follows with the next tick, when the letter is on the
   * screen. "" ends it. */
  void set_words(const std::string &words);

  /* 1: to the next place, -1: to the one before. */
  void go_on(int steps);

  void close() { shell_.close_find_bar(); }

  /* To be called with every tick: the page may have changed, and with it the number of places. */
  void tick();

private:
  Shell &shell_;
  View &view_;
  PagePresenter &presenter_;

  std::string words_;
  bool are_words_new_ = false;
};
