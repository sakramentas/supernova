// SPDX-License-Identifier: MIT
#include "media/demuxer.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "media/host_access.h"

enum {
  IO_BUFFER_SIZE = 32 << 10,
  // How much FFmpeg may read to find out what is in a file.
  PROBE_SIZE = 512 << 10,
  PROBE_DURATION_US = 2000000,
  // Time stamps that jump by more than this have begun anew.
  MAX_TIME_JUMP_US = 3000000,
  ENOUGH_BUFFERED = 8 << 10, // most packets are smaller
};

static int64_t to_us(int64_t time, const AVStream &stream) {
  return av_rescale_q(time, stream.time_base, MICROSECONDS);
}

// ---- the source ----

void Demuxer::set_source(OpenedSource opened) {
  playlist_ = opened.playlist.get();
  first_bytes_ = std::move(opened.first_bytes);
  first_bytes_used_ = 0;
  streams_logged_ = false;
  if (opened.playlist) {
    source_ = std::move(opened.playlist);
  } else {
    source_ = std::move(opened.file);
  }
}

void Demuxer::close() {
  close_format();
  source_.reset();
  playlist_ = nullptr;
  first_bytes_.clear();
  first_bytes_used_ = 0;
  ended_ = false;
  time_shift_us_ = 0;
}

int Demuxer::read_source(void *demuxer, uint8_t *to, int size) {
  Demuxer &self = *static_cast<Demuxer *>(demuxer);
  size_t left = self.first_bytes_.size() - self.first_bytes_used_;
  if (left) {
    int count = std::min(size, (int)left);
    memcpy(to, self.first_bytes_.data() + self.first_bytes_used_, (size_t)count);
    self.first_bytes_used_ += (size_t)count;
    return count;
  }
  int count = self.source_->read(to, size);
  if (count > 0) {
    return count;
  }
  if (count == 0) {
    return AVERROR_EOF;
  }
  self.read_interrupted_ = !self.source_->error();
  return AVERROR_EXIT;
}

int64_t Demuxer::seek_source(void *demuxer, int64_t position, int whence) {
  Demuxer &self = *static_cast<Demuxer *>(demuxer);
  if (whence & AVSEEK_SIZE) {
    return self.source_->size();
  }
  if ((whence & ~AVSEEK_FORCE) != SEEK_SET) {
    return -1;
  }
  self.first_bytes_used_ = self.first_bytes_.size();
  return self.source_->seek(position) ? position : -1;
}

// FFmpeg remembers an error and would not read again.
void Demuxer::forget_read_error() {
  io_->error = 0;
  io_->eof_reached = 0;
  read_interrupted_ = false;
}

// ---- opening ----

void Demuxer::close_format() {
  avformat_close_input(&format_);
  if (io_) {
    av_freep(&io_->buffer);
    avio_context_free(&io_);
  }
  video_index_ = -1;
  audio_index_ = -1;
  read_interrupted_ = false;
}

// Does the header of the file say all that the decoders have to know?
static bool streams_are_described(const AVFormatContext &format) {
  if (!format.nb_streams || strcmp(format.iformat->name, "mpegts") == 0) {
    return false;
  }
  for (unsigned i = 0; i < format.nb_streams; i++) {
    const AVCodecParameters &parameters = *format.streams[i]->codecpar;
    if (parameters.codec_type == AVMEDIA_TYPE_VIDEO && !parameters.width) {
      return false;
    }
    if (parameters.codec_type == AVMEDIA_TYPE_AUDIO && !parameters.sample_rate) {
      return false;
    }
  }
  return true;
}

bool Demuxer::open_format(Streams wanted, SegmentTimeBase *time_base) {
  ended_ = false;
  if (!read_format() || !find_streams(wanted)) {
    close_format();
    return false;
  }
  time_base_ = time_base;
  int64_t first_us = first_time_us();
  time_shift_known_ = !playlist_ || first_us != AV_NOPTS_VALUE;
  if (time_shift_known_) {
    set_time_shift(first_us == AV_NOPTS_VALUE ? 0 : first_us);
  }
  return true;
}

bool Demuxer::skip_to_next_part() {
  return playlist_ && playlist_->continue_after_discontinuity();
}

// Reads as much as is necessary to know what is in it.
bool Demuxer::read_format() {
  close_format();
  uint8_t *buffer = (uint8_t *)av_malloc(IO_BUFFER_SIZE);
  io_ = avio_alloc_context(buffer, IO_BUFFER_SIZE, 0, this, read_source, nullptr, seek_source);
  io_->seekable = source_->can_seek() ? AVIO_SEEKABLE_NORMAL : 0;
  format_ = avformat_alloc_context();
  format_->pb = io_;
  format_->probesize = PROBE_SIZE;
  format_->max_analyze_duration = PROBE_DURATION_US;
  if (avformat_open_input(&format_, "", nullptr, nullptr) < 0) {
    return false; // format_ is 0 then
  }
  // Decoding something to find out more takes time, so only where it is necessary.
  if (!streams_are_described(*format_) && avformat_find_stream_info(format_, nullptr) < 0) {
    return false;
  }
  // FFmpeg may be content with less than there is.
  return !read_interrupted_;
}

// Chooses the best video and the best audio stream. Returns false when there is neither.
bool Demuxer::find_streams(Streams wanted) {
  const AVCodec *decoder;
  if (wanted != Streams::AUDIO_ONLY) {
    int index = av_find_best_stream(format_, AVMEDIA_TYPE_VIDEO, -1, -1, &decoder, 0);
    // The cover of an album is a video stream with one picture. It is not worth a decoder.
    if (index >= 0 && !(format_->streams[index]->disposition & AV_DISPOSITION_ATTACHED_PIC)) {
      video_index_ = index;
    }
  }
  if (wanted != Streams::VIDEO_ONLY) {
    int index = av_find_best_stream(format_, AVMEDIA_TYPE_AUDIO, -1, -1, &decoder, 0);
    audio_index_ = std::max(index, -1);
  }
  for (unsigned i = 0; i < format_->nb_streams; i++) {
    bool used = (int)i == video_index_ || (int)i == audio_index_;
    format_->streams[i]->discard = used ? AVDISCARD_DEFAULT : AVDISCARD_ALL;
  }
  if (!streams_logged_) {
    streams_logged_ = true;
    log_streams();
  }
  return video_index_ >= 0 || audio_index_ >= 0;
}

void Demuxer::log_streams() const {
  for (unsigned i = 0; i < format_->nb_streams; i++) {
    const AVCodecParameters &parameters = *format_->streams[i]->codecpar;
    const char *type = av_get_media_type_string(parameters.codec_type);
    bool used = (int)i == video_index_ || (int)i == audio_index_;
    log_line("[media] %s: %s %s %d x %d, %d Hz, %d channels%s", format_->iformat->name,
             type ? type : "?", avcodec_get_name(parameters.codec_id), parameters.width,
             parameters.height, parameters.sample_rate, parameters.ch_layout.nb_channels,
             used ? "" : ", not used");
  }
}

// The time stamp with which the file begins, or AV_NOPTS_VALUE when its header does not say it.
int64_t Demuxer::first_time_us() const {
  if (format_->start_time != AV_NOPTS_VALUE) {
    return format_->start_time;
  }
  int64_t first_us = AV_NOPTS_VALUE;
  for (const AVStream *stream : {video_stream(), audio_stream()}) {
    if (!stream || stream->start_time == AV_NOPTS_VALUE) {
      continue;
    }
    int64_t start_us = to_us(stream->start_time, *stream);
    if (first_us == AV_NOPTS_VALUE || start_us < first_us) {
      first_us = start_us;
    }
  }
  return first_us;
}

void Demuxer::set_time_shift(int64_t first_us) {
  if (!playlist_) {
    time_shift_us_ = -first_us;
    return;
  }
  int64_t expected_us = start_time_us();
  const char *format = format_->iformat->name;
  if (strcmp(format, "aac") == 0 || strcmp(format, "mp3") == 0) {
    time_shift_us_ = expected_us - first_us; // such files have no time stamps; the playlist knows
    return;
  }
  // Normally the time stamps count on from segment to segment, more exactly than the playlist
  // says.
  bool jumped = llabs(first_us - time_base_->offset_us - expected_us) > MAX_TIME_JUMP_US;
  if (!time_base_->known || jumped) {
    time_base_->offset_us = first_us - expected_us;
    time_base_->known = true;
  }
  time_shift_us_ = -time_base_->offset_us;
}

int64_t Demuxer::start_time_us() const {
  return playlist_ ? (int64_t)(playlist_->start_time() * 1e6) : 0;
}

int64_t Demuxer::duration_us() const {
  if (playlist_) {
    double seconds = playlist_->duration();
    return seconds < 0 ? -1 : (int64_t)(seconds * 1e6);
  }
  int64_t duration = std::max(format_->duration, (int64_t)0);
  if (!duration) {
    for (const AVStream *stream : {video_stream(), audio_stream()}) {
      if (stream && stream->duration > 0) {
        duration = std::max(duration, to_us(stream->duration, *stream));
      }
    }
  }
  return duration > 0 ? duration : -1;
}

// ---- packets ----

bool Demuxer::ready() const {
  if (!format_ || first_bytes_used_ < first_bytes_.size()) {
    return true;
  }
  return io_->buf_end - io_->buf_ptr > ENOUGH_BUFFERED || source_->ready();
}

Demuxer::ReadResult Demuxer::read_packet(PacketPtr *result) {
  if (!format_) { // open_format() was interrupted after the last discontinuity
    return ReadResult::DISCONTINUITY;
  }
  if (read_interrupted_) {
    // The last read was interrupted, but FFmpeg still had a packet to give, so it went unnoticed.
    forget_read_error();
  }
  PacketPtr packet(av_packet_alloc());
  if (av_read_frame(format_, packet.get()) < 0) {
    if (read_interrupted_ || host->interrupted()) {
      forget_read_error();
      return ReadResult::INTERRUPTED;
    }
    // After an interruption the demuxer for MP4 does not go on in the middle of a file.
    if (skip_to_next_part() || (playlist_ && playlist_->continue_with_next_segment())) {
      return ReadResult::DISCONTINUITY;
    }
    return ReadResult::END;
  }

  int index = packet->stream_index;
  if (index != video_index_ && index != audio_index_) {
    return ReadResult::OTHER;
  }
  av_packet_rescale_ts(packet.get(), format_->streams[index]->time_base, MICROSECONDS);
  int64_t time_us = packet->dts != AV_NOPTS_VALUE ? packet->dts : packet->pts;
  if (!time_shift_known_ && time_us != AV_NOPTS_VALUE) {
    // The headers of MP4 segments do not say when they begin, only the packets do.
    set_time_shift(time_us);
    time_shift_known_ = true;
  }
  if (packet->pts != AV_NOPTS_VALUE) {
    packet->pts += time_shift_us_;
  }
  if (packet->dts != AV_NOPTS_VALUE) {
    packet->dts += time_shift_us_;
  }
  *result = std::move(packet);
  return index == video_index_ ? ReadResult::VIDEO : ReadResult::AUDIO;
}

// ---- seeking ----

void Demuxer::request_ahead() {
  if (playlist_) {
    playlist_->request_ahead();
  }
}

bool Demuxer::seek_playlist(int64_t time_us) {
  return playlist_ && playlist_->seek_to_time((double)time_us / 1e6);
}

bool Demuxer::seek_file(int64_t time_us) {
  if (!io_->seekable) {
    return false;
  }
  forget_read_error();
  int64_t file_time = time_us - time_shift_us_;
  if (av_seek_frame(format_, -1, file_time, AVSEEK_FLAG_BACKWARD) < 0 &&
      av_seek_frame(format_, -1, file_time, 0) < 0) { // nothing before it: the next one after it
    return false;
  }
  ended_ = false;
  return true;
}
