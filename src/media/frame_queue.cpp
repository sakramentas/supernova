// SPDX-License-Identifier: MIT
#include "media/frame_queue.h"

// A picture counts as due this many samples (about 9 ms) early, so that it is shown at the refresh
// of the screen that is nearest to its time, not at the one after it.
static const int EARLY_SAMPLES = 400;

using Slot = FrameQueue::Slot;

FrameQueue::FrameQueue() {
  for (Slot &slot : slots_) {
    slot.picture.reset(av_frame_alloc());
  }
}

// Both threads may want to change a slot that is READY; only one of them gets it.
static bool take_ready(Slot &slot, Slot::State new_state) {
  int expected = Slot::READY;
  return slot.state.compare_exchange_strong(expected, new_state);
}

// Is a before b on the clock? The clock may pass the largest number and begin at 0 again.
static bool is_before(unsigned a, unsigned b) {
  return (int)(b - a) > 0;
}

const MediaFrame *FrameQueue::frame_at(unsigned now) {
  // The latest one of those that are due.
  Slot *due = nullptr;
  for (Slot &slot : slots_) {
    if (slot.state.load(std::memory_order_acquire) != Slot::READY || slot.video != video_) {
      continue;
    }
    bool is_due = !is_before(now + EARLY_SAMPLES, slot.frame.due);
    if (is_due && (!due || is_before(due->frame.due, slot.frame.due))) {
      due = &slot;
    }
  }

  if (due && take_ready(*due, Slot::SHOWN)) {
    for (Slot &slot : slots_) {
      if (&slot != due && slot.state == Slot::READY && is_before(slot.frame.due, due->frame.due) &&
          take_ready(slot, Slot::DONE)) {
        dropped_++;
      }
    }
    if (shown_) {
      shown_->state.store(Slot::DONE, std::memory_order_release);
    }
    shown_ = due;
  }

  if (shown_ && shown_->video != video_) {
    shown_->state.store(Slot::DONE, std::memory_order_release);
    shown_ = nullptr;
  }
  return shown_ ? &shown_->frame : nullptr;
}

void FrameQueue::release_done() {
  for (Slot &slot : slots_) {
    if (slot.state.load(std::memory_order_acquire) == Slot::DONE) {
      av_frame_unref(slot.picture.get());
      slot.state.store(Slot::FREE, std::memory_order_release);
    }
  }
}

void FrameQueue::discard_waiting() {
  for (Slot &slot : slots_) {
    take_ready(slot, Slot::DONE);
  }
  release_done();
}

Slot *FrameQueue::find_free_slot(int limit) {
  release_done();
  int used = 0;
  Slot *free_slot = nullptr;
  for (Slot &slot : slots_) {
    if (slot.state.load(std::memory_order_acquire) == Slot::FREE) {
      free_slot = &slot;
    } else {
      used++;
    }
  }
  return used < limit ? free_slot : nullptr;
}

void FrameQueue::add(Slot *slot) {
  slot->video = video_;
  slot->state.store(Slot::READY, std::memory_order_release);
}

FrameQueue::Contents FrameQueue::contents() const {
  Contents contents = {0, false};
  for (const Slot &slot : slots_) {
    int state = slot.state.load(std::memory_order_acquire);
    if (slot.video != video_ || (state != Slot::READY && state != Slot::SHOWN)) {
      continue;
    }
    contents.has_picture = true;
    if (state == Slot::READY) {
      contents.waiting++;
    }
  }
  return contents;
}
