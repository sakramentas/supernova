// SPDX-License-Identifier: MIT
#include "media/sound_samples.h"

extern "C" {
#include <libavutil/samplefmt.h>
}

static const float FULL_SCALE = 32767.f;

static inline short clip16(float value) {
  if (value > 32767) {
    return 32767;
  }
  if (value < -32768) {
    return -32768;
  }
  return (short)value;
}

// One sample of any format, in the range of 16 bits.
static float sample_at(const AVFrame &frame, int channel, int index) {
  auto format = (AVSampleFormat)frame.format;
  const uint8_t *data = frame.extended_data[0];
  int at = index * frame.ch_layout.nb_channels + channel;
  if (av_sample_fmt_is_planar(format)) {
    data = frame.extended_data[channel];
    at = index;
  }
  switch (av_get_packed_sample_fmt(format)) {
  case AV_SAMPLE_FMT_FLT:
    return ((const float *)data)[at] * FULL_SCALE;
  case AV_SAMPLE_FMT_S16:
    return ((const int16_t *)data)[at];
  case AV_SAMPLE_FMT_S32:
    return (float)(((const int32_t *)data)[at] >> 16);
  default:
    return 0; // none of our decoders gives another one
  }
}

// The usual case: what the decoders for AAC, MP3, Opus and Vorbis give for one or two channels.
static void convert_planar_float(const AVFrame &frame, short *to) {
  const float *left = (const float *)frame.extended_data[0];
  const float *right = (const float *)frame.extended_data[frame.ch_layout.nb_channels - 1];
  for (int i = 0; i < frame.nb_samples; i++) {
    to[2 * i] = clip16(left[i] * FULL_SCALE);
    to[2 * i + 1] = clip16(right[i] * FULL_SCALE);
  }
}

// Surround sound: the centre and the rear channels go to both sides. The order of the channels is
// left, right, centre, bass, rear left, rear right.
static void convert_surround(const AVFrame &frame, short *to) {
  const float side_gain = .7f;
  const float total_gain = .55f; // so that the sum is not too loud
  bool has_rear = frame.ch_layout.nb_channels >= 6;
  for (int i = 0; i < frame.nb_samples; i++) {
    float centre = sample_at(frame, 2, i) * side_gain;
    float rear_left = has_rear ? sample_at(frame, 4, i) * side_gain : 0;
    float rear_right = has_rear ? sample_at(frame, 5, i) * side_gain : 0;
    to[2 * i] = clip16((sample_at(frame, 0, i) + centre + rear_left) * total_gain);
    to[2 * i + 1] = clip16((sample_at(frame, 1, i) + centre + rear_right) * total_gain);
  }
}

static void convert_mono_or_stereo(const AVFrame &frame, short *to) {
  int right = frame.ch_layout.nb_channels - 1;
  for (int i = 0; i < frame.nb_samples; i++) {
    to[2 * i] = clip16(sample_at(frame, 0, i));
    to[2 * i + 1] = clip16(sample_at(frame, right, i));
  }
}

void append_as_stereo16(const AVFrame &frame, std::vector<short> *samples) {
  size_t old_size = samples->size();
  samples->resize(old_size + (size_t)frame.nb_samples * 2);
  short *to = samples->data() + old_size;
  if (frame.ch_layout.nb_channels > 2) {
    convert_surround(frame, to);
  } else if (frame.format == AV_SAMPLE_FMT_FLTP) {
    convert_planar_float(frame, to);
  } else {
    convert_mono_or_stereo(frame, to);
  }
}
