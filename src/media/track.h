// SPDX-License-Identifier: MIT
//
// One of the two tracks of a video, its pictures or its sound, between the demuxer and the
// decoder: the packets that wait, and the decoder that takes them.
#pragma once

#include <cstdint>
#include <deque>

#include "media/ffmpeg_pointers.h"

class Track {
public:
  // The largest picture that the unit can show in time, in pixels: a little more than 1280 x 720.
  enum { MAX_PIXELS = 1280 * 736 };

  // Opens a decoder for what the demuxer has found. Returns false when there is none.
  bool open(const AVCodecParameters &parameters);
  void close();

  bool is_open() const { return codec_ != nullptr; }

  AVCodecContext *codec() const { return codec_.get(); }

  // ---- packets ----

  // Without a decoder the packet is dropped.
  void add(PacketPtr packet);
  PacketPtr take_first();

  const std::deque<PacketPtr> &packets() const { return packets_; }

  bool empty() const { return packets_.empty(); }

  size_t bytes() const { return bytes_; }

  // The time up to which packets have come, whether they are decoded already or not. 0 without a
  // decoder.
  int64_t loaded_until_us() const { return loaded_until_us_; }

  // No more packets will be added.
  void set_complete() { complete_ = true; }

  bool complete() const { return complete_; }

  // ---- decoding ----

  // Receives the next picture or piece of sound. When the decoder needs more it is given one
  // packet, and the caller tries again later.
  enum Result {
    STARVED, // there is no packet to give it
    FED,     // it was given one, or told that there are no more
    GOT_FRAME,
    DRAINED, // it has given everything
  };

  // before_packet: called with every packet that is about to be given to the decoder. When it
  // returns false the packet is dropped. May be 0.
  template <typename BeforePacket>
  Result decode(AVFrame *frame, BeforePacket before_packet) {
    if (drained_) {
      return DRAINED;
    }
    int result = avcodec_receive_frame(codec_.get(), frame);
    if (result >= 0) {
      return GOT_FRAME;
    }
    if (result != AVERROR(EAGAIN)) {
      drained_ = true;
      return DRAINED;
    }
    if (packets_.empty()) {
      if (!complete_) {
        return STARVED;
      }
      avcodec_send_packet(codec_.get(), nullptr);
      return FED;
    }
    PacketPtr packet = take_first();
    if (before_packet(*packet)) {
      avcodec_send_packet(codec_.get(), packet.get()); // a damaged one is left out
    }
    return FED;
  }

  bool drained() const { return drained_; }

  // The decoder shall take packets again after it was drained.
  void resume();

  // Forgets everything between the demuxer and the screen, because it goes on at another time.
  void restart_at(int64_t time_us);

private:
  CodecPtr codec_;
  std::deque<PacketPtr> packets_;
  size_t bytes_ = 0;
  int64_t loaded_until_us_ = 0;
  bool complete_ = false;
  bool drained_ = false;
};
