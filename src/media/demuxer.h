// SPDX-License-Identifier: MIT
//
// Takes a source of bytes apart into packets of compressed pictures and sound, with FFmpeg, and
// puts their times on the player's time line, which begins at 0 with the beginning of the video.
#pragma once

#include <cstdint>
#include <memory>
#include <string>

extern "C" {
#include <libavformat/avformat.h>
}

#include "media/ffmpeg_pointers.h"
#include "media/open_source.h"
#include "media/source.h"

// The time stamps in the segments of HLS count from any number. All demuxers of a video share
// what has to be subtracted, or its sound and pictures would drift apart.
struct SegmentTimeBase {
  bool known = false;
  int64_t offset_us = 0;
};

class Demuxer {
public:
  enum class Streams { ALL, VIDEO_ONLY, AUDIO_ONLY };

  ~Demuxer() { close_format(); }

  void set_source(OpenedSource opened);

  bool has_source() const { return source_ != nullptr; }

  // Closes everything, the source too.
  void close();

  // Reads the beginning and finds out what is in it. Called again after a seek or a
  // discontinuity of HLS, where another kind of file may begin. Returns false when it is of no
  // known kind, has nothing for us, or a new command interrupted it. *time_base has to live as
  // long as the demuxer.
  bool open_format(Streams wanted, SegmentTimeBase *time_base);

  // After open_format() has failed: is there another part of the playlist, behind a
  // discontinuity? read_packet() goes on with it then.
  bool skip_to_next_part();

  // ---- what is in it ----

  const AVStream *video_stream() const { return stream(video_index_); }

  const AVStream *audio_stream() const { return stream(audio_index_); }

  void drop_video_stream() { video_index_ = -1; }

  void drop_audio_stream() { audio_index_ = -1; }

  // In microseconds, or -1 when there is no end (something live) or nobody knows it.
  int64_t duration_us() const;

  // ---- packets ----

  enum class ReadResult {
    VIDEO,
    AUDIO,
    OTHER,         // a packet that the player has no use for
    INTERRUPTED,   // a new command came; nothing is lost
    DISCONTINUITY, // the format has to be opened again, and then it goes on
    END,           // or an error, see source_error()
  };

  // Waits for the next packet. Its times are microseconds on the player's time line. After END
  // there is no sense in calling it again, until a seek.
  ReadResult read_packet(PacketPtr *packet);

  // A read_packet() would probably not have to wait.
  bool ready() const;

  // No more packets will come.
  void set_ended() { ended_ = true; }

  bool ended() const { return ended_; }

  int source_error() const { return source_->error(); }

  // ---- seeking ----

  // Files of HLS: asks for the segment with this time. open_format() has to follow. Returns
  // false when it is another kind of source, or something live.
  bool seek_playlist(int64_t time_us);
  // One file: goes to the last key frame before this time. Returns false when it cannot.
  bool seek_file(int64_t time_us);

  bool is_playlist() const { return playlist_ != nullptr; }

  // Something from a playlist: asks for the segments that come next.
  void request_ahead();

  // Where the packets begin after open_format(), in microseconds.
  int64_t start_time_us() const;

private:
  static int read_source(void *demuxer, uint8_t *to, int size);
  static int64_t seek_source(void *demuxer, int64_t position, int whence);
  void close_format();
  bool read_format();
  bool find_streams(Streams wanted);
  void log_streams() const;
  void set_time_shift(int64_t first_us);
  int64_t first_time_us() const;
  void forget_read_error();

  const AVStream *stream(int index) const { return index >= 0 ? format_->streams[index] : nullptr; }

  std::unique_ptr<Source> source_;
  // The same object as source_ when it comes from a playlist, otherwise 0.
  HlsSource *playlist_ = nullptr;
  // The first bytes of a file. They were read to see what it is, and are given to FFmpeg first.
  std::string first_bytes_;
  size_t first_bytes_used_ = 0;

  AVFormatContext *format_ = nullptr;
  AVIOContext *io_ = nullptr;
  int video_index_ = -1;
  int audio_index_ = -1;
  SegmentTimeBase *time_base_ = nullptr;
  int64_t time_shift_us_ = 0; // from the times in the file to the player's
  bool time_shift_known_ = false;
  bool streams_logged_ = false;
  bool ended_ = false;
  bool read_interrupted_ = false; // FFmpeg was told of an error, but it was only a new command
};
