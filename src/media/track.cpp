// SPDX-License-Identifier: MIT
#include "media/track.h"

#include <algorithm>

bool Track::open(const AVCodecParameters &parameters) {
  close();
  const AVCodec *decoder = avcodec_find_decoder(parameters.codec_id);
  if (!decoder) {
    return false;
  }
  codec_.reset(avcodec_alloc_context3(decoder));
  if (!codec_) {
    return false;
  }
  avcodec_parameters_to_context(codec_.get(), &parameters);
  codec_->thread_count = 1;
  codec_->max_pixels = MAX_PIXELS;
  codec_->pkt_timebase = MICROSECONDS;
  return avcodec_open2(codec_.get(), decoder, nullptr) >= 0;
}

void Track::close() {
  packets_.clear();
  bytes_ = 0;
  codec_.reset();
  complete_ = false;
  drained_ = false;
  loaded_until_us_ = 0;
}

void Track::add(PacketPtr packet) {
  if (!codec_) {
    return;
  }
  int64_t time_us = packet->pts != AV_NOPTS_VALUE ? packet->pts : packet->dts;
  if (time_us != AV_NOPTS_VALUE) {
    // Pictures do not always say how long they last.
    bool is_sound = codec_->codec_type == AVMEDIA_TYPE_AUDIO;
    loaded_until_us_ = std::max(loaded_until_us_, time_us + (is_sound ? packet->duration : 0));
  }
  bytes_ += (size_t)packet->size;
  packets_.push_back(std::move(packet));
}

PacketPtr Track::take_first() {
  PacketPtr packet = std::move(packets_.front());
  packets_.pop_front();
  bytes_ -= (size_t)packet->size;
  return packet;
}

void Track::resume() {
  avcodec_flush_buffers(codec_.get());
  drained_ = false;
}

void Track::restart_at(int64_t time_us) {
  packets_.clear();
  bytes_ = 0;
  complete_ = false;
  drained_ = false;
  loaded_until_us_ = time_us;
  if (codec_) {
    avcodec_flush_buffers(codec_.get());
  }
}
