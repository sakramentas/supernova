// SPDX-License-Identifier: MIT
//
// The files that a video comes from: usually one, but in HLS the sound may come in files of its
// own next to those with the pictures.
#pragma once

#include <cstdint>
#include <string>

#include "media/demuxer.h"
#include "media/track.h"

class MediaInput {
public:
  // Why something failed. The code is one of MEDIA_ERROR_..., or 0 when nothing is wrong or a new
  // command came in between.
  struct Error {
    int code = 0;
    const char *reason = "";
  };

  // Finds the files and reads their beginnings. After false close() has to follow.
  bool open(const std::string &url, const std::string &headers, Error *error);
  void close();

  // Asks for the next bytes. This does not wait for them.
  void request_ahead();

  // ---- what is in it: 0 when there is no such track ----

  const AVStream *video_stream() const { return main_file_.video_stream(); }

  const AVStream *audio_stream() const { return audio_source().audio_stream(); }

  // A track without a decoder is not read.
  void drop_video_stream() { main_file_.drop_video_stream(); }

  void drop_audio_stream();

  // The time with which it begins, and its duration or -1, in microseconds.
  int64_t start_time_us() const { return main_file_.start_time_us(); }

  int64_t duration_us() const { return main_file_.duration_us(); }

  // Has everything been read?
  bool ended() const { return main_file_.ended(); }

  // ---- reading ----

  // Reads one packet of each file that has one at hand and adds it to its track. Returns false
  // when there was nothing to do.
  bool read_packets(Track *video, Track *audio, Error *error);

  enum class SeekResult {
    MOVED,        // the packets that come next begin at a key frame before the time
    NOT_POSSIBLE, // it goes on where it was
    FAILED,
  };

  SeekResult seek(int64_t time_us, Error *error);

private:
  bool open_source_into(Demuxer *demuxer, const std::string &url, const std::string &headers,
                        std::string *audio_url, Error *error);
  bool open_formats(Error *error);
  bool open_format(Demuxer &demuxer);
  void read_packet(Demuxer &demuxer, Track *video, Track *audio, Error *error);
  void handle_end(Demuxer &demuxer, Track *video, Track *audio, Error *error);

  // The file that brings the sound.
  const Demuxer &audio_source() const {
    return audio_file_.has_source() ? audio_file_ : main_file_;
  }

  Demuxer main_file_;
  Demuxer audio_file_; // only where the sound comes in files of its own
  SegmentTimeBase segment_times_;
};
