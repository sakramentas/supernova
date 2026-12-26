// SPDX-License-Identifier: MIT
//
// Owners for the objects of FFmpeg, which come and go through pairs of functions.
#pragma once

#include <memory>

extern "C" {
#include <libavcodec/avcodec.h>
}

struct PacketDeleter {
  void operator()(AVPacket *packet) const { av_packet_free(&packet); }
};

struct FrameDeleter {
  void operator()(AVFrame *frame) const { av_frame_free(&frame); }
};

struct CodecDeleter {
  void operator()(AVCodecContext *codec) const { avcodec_free_context(&codec); }
};

using PacketPtr = std::unique_ptr<AVPacket, PacketDeleter>;
using FramePtr = std::unique_ptr<AVFrame, FrameDeleter>;
using CodecPtr = std::unique_ptr<AVCodecContext, CodecDeleter>;

// The player's unit of time in all its queues and for FFmpeg.
static constexpr AVRational MICROSECONDS = {1, 1000000};
