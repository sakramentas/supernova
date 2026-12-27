// SPDX-License-Identifier: MIT
#include "engine/page_search.h"

void PageSearch::set_words(const std::string &words) {
  words_ = words;
  are_words_new_ = true;
}

void PageSearch::go_on(int steps) {
  view_.find_next(steps);
  presenter_.request_repaint();
}

void PageSearch::tick() {
  if (are_words_new_) {
    are_words_new_ = false;
    view_.find(words_);
    presenter_.request_repaint();
  }
  if (shell_.is_finding()) {
    shell_.set_find_result(view_.finder().current(), view_.finder().count());
  }
}
