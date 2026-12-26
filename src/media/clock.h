// SPDX-License-Identifier: MIT
//
// The player's clock. It is the sound: the number of samples that have left the loudspeaker since
// restart(). Pictures are shown when it is their turn on this clock, so they follow the sound even
// when the sound has to wait. A video without sound runs on a silent clock of the host that counts
// in the same way.
#pragma once

#include <cstdint>

#include "media/host_access.h"

class Clock {
public:
  // Stops, and forgets the rate and all that was scheduled. Sample 0 stands for this time now.
  void restart(int64_t time_us);

  // Samples per second, or 0 as long as nobody knows what the clock is made of.
  int rate() const { return rate_; }

  // Opens the loudspeaker at sample 0.
  void open_sound(int rate);
  // Opens a clock that makes no sound.
  void open_silent();

  void run(bool on);

  bool running() const { return running_; }

  // Has it run since restart()?
  bool has_run() const { return has_run_; }

  // The time of sample 0.
  int64_t origin_us() const { return origin_us_; }

  // Samples since restart().
  unsigned position() const { return host->audio_played(); }

  int64_t now_us() const;

  // Hands sound to the host. There has to be room for it.
  void write(const short *stereo, int samples);

  // Samples that were written since restart(), and the time at which their sound ends.
  unsigned samples_written() const { return samples_written_; }

  int64_t written_until_us() const;

  // Samples that were written and not heard yet.
  int samples_waiting() const { return (int)(samples_written_ - position()); }

  // The place of a time on this clock, in samples; negative before restart()'s time.
  int64_t samples_at(int64_t time_us) const { return (time_us - origin_us_) * rate_ / 1000000; }

  int64_t time_at(unsigned samples) const {
    return origin_us_ + (int64_t)samples * 1000000 / rate_;
  }

private:
  int rate_ = 0;
  int64_t origin_us_ = 0;
  unsigned samples_written_ = 0;
  bool running_ = false;
  bool has_run_ = false;
};
