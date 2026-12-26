// SPDX-License-Identifier: MIT
//
// Decoded pictures on their way to the screen. The player's thread puts them in; one other thread,
// the one that draws, takes the picture whose time has come. There are no locks: every slot has a
// state, and each side changes only the states that are its own.
#pragma once

#include <atomic>

#include "abi/media_api.h"
#include "media/ffmpeg_pointers.h"

class FrameQueue {
public:
  FrameQueue();

  // ---- for the player's thread ----

  struct Slot {
    // FREE and DONE belong to the player's thread, SHOWN to the drawing thread. READY belongs to
    // both: whoever changes it first has it.
    enum State { FREE, READY, SHOWN, DONE };

    std::atomic<int> state{FREE};
    FramePtr picture; // owns the memory that `frame` points to
    MediaFrame frame = {};
    int video = 0; // the number of the video that it belongs to
  };

  // Another video begins: no picture of the one before will be shown from now on.
  void begin_video() { video_++; }

  // A slot for the next picture, or 0 when `limit` pictures are kept already.
  Slot *find_free_slot(int limit);
  // Gives the slot, with its picture in it, to the drawing thread.
  void add(Slot *slot);

  // Drops the pictures that were not shown yet. The one on the screen stays.
  void discard_waiting();
  // Gives back the memory of the pictures that nobody needs any more.
  void release_done();

  struct Contents {
    int waiting;      // pictures that were not shown yet
    bool has_picture; // there is one, on the screen or waiting
  };

  Contents contents() const;

  // Pictures that were left out because a later one was due already, since the program began.
  int dropped() const { return dropped_; }

  // The most pictures there can be. They bridge the moments in which the decoder needs longer than
  // a picture lasts.
  enum { CAPACITY = 6 };

  // ---- for the drawing thread ----

  // The picture that is to be on the screen at this moment (in samples of the clock), or 0. It
  // stays valid until the next call.
  const MediaFrame *frame_at(unsigned now);

private:
  Slot slots_[CAPACITY];
  Slot *shown_ = nullptr; // for the drawing thread only
  std::atomic<int> video_{0};
  std::atomic<int> dropped_{0};
};
