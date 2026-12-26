// SPDX-License-Identifier: MIT
//
// The pictures: decodes them and puts them into the queue for the screen, each with its time on
// the clock.
#pragma once

#include <cstdint>

#include "media/clock.h"
#include "media/ffmpeg_pointers.h"
#include "media/frame_queue.h"
#include "media/keep_up.h"
#include "media/track.h"

struct AVStream;

class VideoDecoder {
public:
  VideoDecoder(Clock &clock, FrameQueue &frames)
      : clock_(clock), frames_(frames), frame_(av_frame_alloc()) {}

  Track track;

  // Returns false when there is no decoder for it, or the pictures are too large for the unit.
  bool open(const AVStream &stream);
  void close();

  // The size at which the pictures have to be shown.
  int display_width() const { return display_width_; }

  int display_height() const { return display_height_; }

  // Decodes a little. Returns false when there is nothing to do now. The track is closed
  // afterwards when the pictures turn out to be of a kind that the host cannot show.
  bool work();

  // While nobody sees the pictures they are not decoded. This drops the packets that are too old
  // to be of use. Returns false when there were none.
  bool drop_old_packets();
  // Somebody sees them again: decodes quickly up to the place where the sound is.
  void catch_up();

  // The video goes on at another time.
  void restart_at(int64_t time_us);

  // Samples of the clock between the time of the last picture and now; negative when it is not
  // its turn yet.
  int samples_since_last_picture() const;

  // Every picture was decoded, and the last one was on the screen for as long as it should.
  bool finished() const;

  int skip_level() const { return keep_up_.level(); }

private:
  bool prepare_packet(const AVPacket &packet);
  void show_frame(FrameQueue::Slot *slot, int64_t time_us);
  int max_waiting_pictures() const;

  Clock &clock_;
  FrameQueue &frames_;
  FramePtr frame_;
  KeepUp keep_up_;
  int display_width_ = 0;
  int display_height_ = 0;
  int64_t frame_duration_us_ = 0;
  int64_t last_picture_us_ = 0;
  // Pictures before this time are decoded, because others are built upon them, but not shown.
  int64_t show_from_us_ = 0;
  // Packets are of no use before the next key frame.
  bool needs_key_frame_ = true;
  unsigned pictures_ = 0; // counts on for ever, so that every picture has another number
};
