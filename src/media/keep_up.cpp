// SPDX-License-Identifier: MIT
#include "media/keep_up.h"

extern "C" {
#include <libavcodec/avcodec.h>
}

#include "media/host_access.h"

enum {
  MAX_LEVEL = 3,
  // A new level needs this time to show what it is good for.
  MIN_MS_BEFORE_MORE = 700,
  // Going back too early would only make the decoder late again.
  MIN_MS_BEFORE_LESS = 15000,
  // Parts of a second.
  LATE_DIVISOR = 15,
  EARLY_DIVISOR = 20,
};

void KeepUp::set_level(int level) {
  level_ = level;
  changed_at_ = host->ticks();
}

void KeepUp::excuse() {
  changed_at_ = host->ticks();
}

bool KeepUp::judge(int late, int rate) {
  unsigned ms_since_change = host->ticks() - changed_at_;
  if (late > rate / LATE_DIVISOR && ms_since_change > MIN_MS_BEFORE_MORE && level_ < MAX_LEVEL) {
    set_level(level_ + 1);
    log_line("[media] pictures are late by %d ms: leaves out more (level %d)", late * 1000 / rate,
             level_);
    return false;
  }
  if (late > rate && ms_since_change > MIN_MS_BEFORE_MORE) {
    excuse();
    return true;
  }
  if (late < -rate / EARLY_DIVISOR && ms_since_change > MIN_MS_BEFORE_LESS && level_ > 0) {
    set_level(level_ - 1);
  }
  return false;
}

void KeepUp::configure(AVCodecContext *codec, bool hurry) const {
  int level = hurry ? (int)MAX_LEVEL : level_;
  codec->skip_loop_filter = AVDISCARD_DEFAULT;
  if (level == 1) {
    codec->skip_loop_filter = AVDISCARD_NONREF;
  } else if (level >= 2) {
    codec->skip_loop_filter = AVDISCARD_ALL;
  }
  codec->skip_frame = level >= 3 ? AVDISCARD_NONREF : AVDISCARD_DEFAULT;
}
