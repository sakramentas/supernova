// SPDX-License-Identifier: MIT
#include "media/audio_decoder.h"

#include <algorithm>

#include "media/sound_samples.h"

// Time stamps may be wrong by this part of a second without a correction, which would be heard.
static const int TOLERANCE_DIVISOR = 20;
// The longest gap that is filled with silence, in seconds.
static const int MAX_SILENCE_S = 5;

bool AudioDecoder::work() {
  return write_samples() || decode();
}

void AudioDecoder::close() {
  track.close();
  discard_samples();
  silence_ = 0;
}

void AudioDecoder::restart_at(int64_t time_us) {
  track.restart_at(time_us);
  discard_samples();
  silence_ = 0;
}

void AudioDecoder::discard_samples() {
  samples_.clear();
  next_sample_ = 0;
}

bool AudioDecoder::finished() const {
  return track.drained() && samples_.empty() && clock_.samples_waiting() <= (int)silence_;
}

void AudioDecoder::add_silence() {
  static const short SILENCE[1024 * 2] = {};
  const int count = 1024;
  bool sound_remains = !track.drained() || !samples_.empty();
  if (sound_remains || clock_.samples_waiting() > clock_.rate() / 4 ||
      host->audio_space() < count) {
    return;
  }
  clock_.write(SILENCE, count);
  silence_ += (unsigned)count;
}

bool AudioDecoder::write_samples() {
  if (samples_.empty()) {
    return false;
  }
  int count = std::min(host->audio_space(), (int)((samples_.size() - next_sample_) / 2));
  if (count <= 0) {
    return false;
  }
  clock_.write(&samples_[next_sample_], count);
  next_sample_ += (size_t)count * 2;
  if (next_sample_ >= samples_.size()) {
    discard_samples();
  }
  return true;
}

bool AudioDecoder::decode() {
  if (!track.is_open() || !samples_.empty() || track.drained()) {
    return false;
  }
  auto take_every_packet = [](const AVPacket &) { return true; };
  Track::Result result = track.decode(frame_.get(), take_every_packet);
  if (result != Track::GOT_FRAME) {
    return result != Track::STARVED;
  }
  if (frame_->sample_rate > 0 && frame_->sample_rate != clock_.rate()) {
    set_rate(frame_->sample_rate);
  }
  int64_t time_us = frame_->best_effort_timestamp;
  append_as_stereo16(*frame_, &samples_);
  av_frame_unref(frame_.get());
  if (time_us != AV_NOPTS_VALUE && clock_.rate()) {
    align_with_clock(time_us);
  }
  return true;
}

// The clock counts samples, so a new rate means a new clock. It goes on where the sound of the old
// one ends.
void AudioDecoder::set_rate(int rate) {
  if (clock_.rate()) {
    clock_.restart(clock_.written_until_us());
    frames_.discard_waiting(); // their times are those of the old clock
  }
  clock_.open_sound(rate);
}

// Compares the time at which the new samples belong with the time at which they would be heard,
// and adds silence or leaves some out.
void AudioDecoder::align_with_clock(int64_t time_us) {
  int rate = clock_.rate();
  int64_t gap = clock_.samples_at(time_us) - (int64_t)clock_.samples_written();
  if (gap > rate / TOLERANCE_DIVISOR) {
    int64_t silence = std::min(gap, (int64_t)rate * MAX_SILENCE_S);
    samples_.insert(samples_.begin(), (size_t)silence * 2, 0);
  } else if (gap < -rate / TOLERANCE_DIVISOR) {
    size_t late = std::min((size_t)-gap * 2, samples_.size());
    samples_.erase(samples_.begin(), samples_.begin() + (long)late);
  }
}
