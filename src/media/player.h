// SPDX-License-Identifier: MIT
//
// The media player: opens a video or a piece of sound, obeys commands, and keeps the state that
// the page sees. docs/architecture/media.md gives the whole picture.
//
// One thread, the player's, calls everything here except current_frame(). There is no other
// thread behind it: step() does a little of whatever is most urgent, and where the player has to
// wait for the network, HttpStream calls work_while_waiting() so that decoding goes on.
#pragma once

#include <cstdint>
#include <string>

#include "abi/media_api.h"
#include "media/audio_decoder.h"
#include "media/clock.h"
#include "media/frame_queue.h"
#include "media/media_input.h"
#include "media/video_decoder.h"

class Player {
public:
  Player();

  // The functions of MediaApi; see there.
  void open(const char *url, const char *headers, int serial);
  void command(int command, int value);
  int step();
  void get_state(MediaState *state);

  // May be called by one other thread.
  const MediaFrame *current_frame() { return frames_.frame_at(clock_.position()); }

private:
  // Opening
  void close_media();
  void open_media();
  bool open_decoders();
  void update_duration();
  // error: 0 when nothing is wrong, then this does nothing.
  void fail(int error, const char *reason);

  // Commands
  void play();
  void set_visible(bool visible);
  void seek(int64_t time_us);
  void set_held(bool held);
  void restart_at(int64_t time_us);

  // Reading
  int64_t loaded_ahead_us() const;
  bool wants_packets() const;
  bool read_packets();

  // Decoding
  bool decode();
  bool decode_video();
  bool prepare_clock();

  // Standing or running
  bool audio_is_active() const;
  bool video_is_active() const;
  bool can_begin() const;
  bool is_starved() const;
  bool has_enough_to_run() const;
  bool pictures_finished() const;
  bool everything_played() const;
  void update_playback();
  void finish();

  Clock clock_;
  FrameQueue frames_;
  AudioDecoder audio_{clock_, frames_};
  VideoDecoder video_{clock_, frames_};

  MediaInput input_;

  std::string url_;
  std::string headers_;
  MediaState state_ = {};

  bool open_requested_ = false;
  bool opened_ = false;
  int seek_after_open_ms_ = -1; // asked for before the video was open; -1: nothing
  bool play_wanted_ = false;
  bool loop_ = false;
  bool visible_ = true;
  // The end was reached and it has to begin anew. That has to wait until nobody is in the middle
  // of reading.
  bool restart_pending_ = false;
};
