// SPDX-License-Identifier: MIT
//
// The sound: decodes it and hands it to the host in time.
#pragma once

#include <vector>

#include "media/clock.h"
#include "media/ffmpeg_pointers.h"
#include "media/frame_queue.h"
#include "media/track.h"

class AudioDecoder {
public:
  AudioDecoder(Clock &clock, FrameQueue &frames)
      : clock_(clock), frames_(frames), frame_(av_frame_alloc()) {}

  Track track;

  // Decodes a little, or hands decoded sound to the host. Returns false when there is nothing to
  // do now.
  bool work();

  void close();
  // The video goes on at another time.
  void restart_at(int64_t time_us);

  // Everything that the video has was decoded and has left the loudspeaker.
  bool finished() const;

  // After the end of the sound: keeps the clock going with silence, for pictures that last longer.
  void add_silence();

private:
  bool write_samples();
  void discard_samples();
  bool decode();
  void set_rate(int rate);
  void align_with_clock(int64_t time_us);

  Clock &clock_;
  FrameQueue &frames_;
  FramePtr frame_;
  std::vector<short> samples_; // stereo, decoded; from next_sample_ on not handed over yet
  size_t next_sample_ = 0;
  unsigned silence_ = 0; // samples written by add_silence()
};
