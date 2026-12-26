// SPDX-License-Identifier: MIT
#include "media/clock.h"

// What the host counts with when it is asked for a clock without sound.
static const int SILENT_RATE = 48000;

void Clock::restart(int64_t time_us) {
  run(false);
  rate_ = 0;
  origin_us_ = time_us;
  samples_written_ = 0;
  has_run_ = false;
}

void Clock::open_sound(int rate) {
  rate_ = rate;
  host->audio_open(rate);
}

void Clock::open_silent() {
  rate_ = SILENT_RATE;
  host->audio_open(0);
}

void Clock::run(bool on) {
  if (on == running_) {
    return;
  }
  running_ = on;
  has_run_ |= on;
  host->audio_run(on);
}

int64_t Clock::now_us() const {
  return rate_ ? time_at(position()) : origin_us_;
}

int64_t Clock::written_until_us() const {
  return rate_ ? time_at(samples_written_) : origin_us_;
}

void Clock::write(const short *stereo, int samples) {
  host->audio_write(stereo, samples);
  samples_written_ += (unsigned)samples;
}
