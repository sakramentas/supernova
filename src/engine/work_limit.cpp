/* SPDX-License-Identifier: MIT */
#include "engine/work_limit.h"

#include "engine/ui/shell.h"

/* The clock is looked at once in so many questions. */
static constexpr unsigned QUESTIONS_PER_LOOK = 32;

void WorkLimit::start(unsigned ms) {
  started_at_ = host_.ticks();
  duration_ms_ = ms;
  questions_ = 0;
  is_over_ = false;
  somebody_leaves_ = false;
}

bool WorkLimit::is_over() {
  if (is_over_ || ++questions_ % QUESTIONS_PER_LOOK != 0) {
    return is_over_;
  }
  int x;
  int y;
  somebody_leaves_ = host_.waiting_touch(&x, &y) && shell_.leaves_page_at(x, y);
  is_over_ = somebody_leaves_ || host_.ticks() - started_at_ >= duration_ms_;
  return is_over_;
}
