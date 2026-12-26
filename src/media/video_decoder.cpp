// SPDX-License-Identifier: MIT
#include "media/video_decoder.h"

#include <algorithm>

extern "C" {
#include <libavformat/avformat.h>
}

#include "media/host_access.h"

enum {
  // For videos that do not say how long a picture lasts.
  DEFAULT_FRAME_US = 33333,
  MIN_FRAME_US = 8000,
  MAX_FRAME_US = 200000,

  // Decoded pictures need much memory: 1.4 MB each at 1280 x 720. Of large ones fewer are kept.
  LARGE_PICTURE = 640 * 368,
  MAX_LARGE_PICTURES = 4,

  // Pictures that lie this far before the one that is wanted are decoded in a hurry.
  HURRY_US = 300000,
  // While nobody sees the pictures, everything since the last key frame is kept so that they are
  // back at once, unless it is more than this.
  MAX_HIDDEN_BYTES = 3 << 19,

  // Taller pictures without a remark about their colours follow the standard for HD.
  MAX_SD_HEIGHT = 576,
};

// ---- opening ----

static int64_t frame_duration_us(const AVStream &stream) {
  AVRational rate = stream.avg_frame_rate;
  if (rate.num <= 0 || rate.den <= 0) {
    return DEFAULT_FRAME_US;
  }
  int64_t duration = (int64_t)1000000 * rate.den / rate.num;
  return std::min(std::max(duration, (int64_t)MIN_FRAME_US), (int64_t)MAX_FRAME_US);
}

bool VideoDecoder::open(const AVStream &stream) {
  const AVCodecParameters &parameters = *stream.codecpar;
  bool too_large = (int64_t)parameters.width * parameters.height > Track::MAX_PIXELS;
  if (!track.open(parameters) || too_large) {
    log_line("[media] these pictures cannot be played: %d x %d", parameters.width,
             parameters.height);
    track.close();
    return false;
  }
  // The pixels of a video need not be square.
  AVRational shape = stream.sample_aspect_ratio;
  if (!shape.num) {
    shape = parameters.sample_aspect_ratio;
  }
  display_width_ = parameters.width;
  display_height_ = parameters.height;
  if (shape.num > 0 && shape.den > 0) {
    display_width_ = (int)((int64_t)parameters.width * shape.num / shape.den);
  }
  frame_duration_us_ = frame_duration_us(stream);
  return true;
}

void VideoDecoder::close() {
  track.close();
  needs_key_frame_ = true;
  keep_up_.reset();
}

void VideoDecoder::restart_at(int64_t time_us) {
  track.restart_at(time_us);
  needs_key_frame_ = true;
  show_from_us_ = time_us;
  last_picture_us_ = time_us;
}

// ---- decoding ----

int VideoDecoder::max_waiting_pictures() const {
  const AVCodecContext &codec = *track.codec();
  return codec.width * codec.height > LARGE_PICTURE ? (int)MAX_LARGE_PICTURES
                                                    : (int)FrameQueue::CAPACITY;
}

// Is called before a packet goes into the decoder. Returns false when it is of no use.
bool VideoDecoder::prepare_packet(const AVPacket &packet) {
  if (needs_key_frame_) {
    if (!(packet.flags & AV_PKT_FLAG_KEY)) {
      return false;
    }
    avcodec_flush_buffers(track.codec());
    needs_key_frame_ = false;
  }
  int64_t time_us = packet.pts != AV_NOPTS_VALUE ? packet.pts : packet.dts;
  bool hurry =
      time_us != AV_NOPTS_VALUE && time_us < std::max(show_from_us_, clock_.origin_us()) - HURRY_US;
  keep_up_.configure(track.codec(), hurry);
  return true;
}

bool VideoDecoder::work() {
  if (!track.is_open() || track.drained()) {
    return false;
  }
  FrameQueue::Slot *slot = frames_.find_free_slot(max_waiting_pictures());
  if (!slot) {
    return false;
  }
  Track::Result result =
      track.decode(frame_.get(), [this](const AVPacket &packet) { return prepare_packet(packet); });
  if (result != Track::GOT_FRAME) {
    return result != Track::STARVED;
  }

  int64_t time_us = frame_->best_effort_timestamp;
  if (time_us == AV_NOPTS_VALUE) {
    time_us = last_picture_us_ + frame_duration_us_;
  }
  int64_t show_from_us = std::max(show_from_us_, clock_.origin_us()) - frame_duration_us_ / 2;
  bool is_last = track.complete() && track.empty(); // better too early than no picture at all
  if (time_us < show_from_us && !is_last) {
    av_frame_unref(frame_.get());
    return true;
  }
  if (frame_->format != AV_PIX_FMT_YUV420P && frame_->format != AV_PIX_FMT_YUVJ420P) {
    av_frame_unref(frame_.get());
    log_line("[media] the pictures are of a format that cannot be shown");
    track.close();
    return true;
  }
  show_frame(slot, time_us);
  return true;
}

// Puts the decoded picture into the queue and looks whether it comes in time.
void VideoDecoder::show_frame(FrameQueue::Slot *slot, int64_t time_us) {
  MediaFrame &out = slot->frame;
  for (int i = 0; i < 3; i++) {
    out.plane[i] = frame_->data[i];
  }
  out.stride[0] = frame_->linesize[0];
  out.stride[1] = frame_->linesize[1];
  out.width = frame_->width;
  out.height = frame_->height;
  out.chroma_width = (frame_->width + 1) / 2;
  out.chroma_height = (frame_->height + 1) / 2;
  out.bt709 = frame_->colorspace == AVCOL_SPC_BT709 ||
              (frame_->colorspace == AVCOL_SPC_UNSPECIFIED && frame_->height > MAX_SD_HEIGHT);
  out.full_range = frame_->format == AV_PIX_FMT_YUVJ420P || frame_->color_range == AVCOL_RANGE_JPEG;
  out.due = (unsigned)std::max((int64_t)0, clock_.samples_at(time_us));
  out.number = ++pictures_;
  last_picture_us_ = time_us;
  unsigned due = out.due;
  av_frame_move_ref(slot->picture.get(), frame_.get());
  frames_.add(slot);

  if (clock_.running() && keep_up_.judge((int)(clock_.position() - due), clock_.rate())) {
    needs_key_frame_ = true;
  }
}

int VideoDecoder::samples_since_last_picture() const {
  int64_t due = std::max((int64_t)0, clock_.samples_at(last_picture_us_));
  return (int)(clock_.position() - (unsigned)due);
}

bool VideoDecoder::finished() const {
  int frame_samples = (int)(frame_duration_us_ * clock_.rate() / 1000000);
  return track.drained() && samples_since_last_picture() >= frame_samples;
}

// ---- while nobody sees the pictures ----

bool VideoDecoder::drop_old_packets() {
  int64_t now_us = clock_.now_us();
  size_t old_packets = 0;
  size_t last_key_frame = 0;
  for (const PacketPtr &packet : track.packets()) {
    if (packet->dts != AV_NOPTS_VALUE && packet->dts >= now_us) {
      break;
    }
    if (packet->flags & AV_PKT_FLAG_KEY) {
      last_key_frame = old_packets;
    }
    old_packets++;
  }
  size_t useless = track.bytes() < MAX_HIDDEN_BYTES ? last_key_frame : old_packets;
  for (size_t i = 0; i < useless; i++) {
    track.take_first();
  }
  return useless > 0;
}

void VideoDecoder::catch_up() {
  if (!track.is_open()) {
    return;
  }
  track.resume();
  frames_.discard_waiting();
  needs_key_frame_ = true;
  show_from_us_ = clock_.now_us() + HURRY_US; // where the sound will be when the decoder is there
  keep_up_.excuse();
}
