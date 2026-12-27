// SPDX-License-Identifier: MIT
#include "engine/scroll_notice.h"

/* The page is at rest when it has not moved for so long. */
static constexpr unsigned REST_MS = 60;
static constexpr int NOTHING_DUE = 1000;

int ScrollNotice::tick(unsigned now) {
  if (view_.times_scrolled != seen_) {
    seen_ = view_.times_scrolled;
    seen_at_ = now;
  }
  if (seen_ == told_) {
    return NOTHING_DUE;
  }
  const int remaining = (int)(seen_at_ + REST_MS - now);
  if (remaining > 0) {
    return remaining;
  }
  told_ = seen_;
  script_.call("scrolled");
  return 0;
}
