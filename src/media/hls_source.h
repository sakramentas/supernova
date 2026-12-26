// SPDX-License-Identifier: MIT
//
// The bytes of an HLS video: the segments of a media playlist, one after the other.
#pragma once

#include <string>
#include <vector>

#include "media/hls_decrypter.h"
#include "media/hls_playlist.h"
#include "media/http_stream.h"
#include "media/source.h"

class HlsSource : public Source {
public:
  // url: the address of the media playlist. headers: complete lines, to be sent with every
  // request.
  HlsSource(std::string url, std::string headers)
      : url_(std::move(url)), headers_(std::move(headers)) {}

  // text: the media playlist. A live video begins near its end, and that moment is second 0.
  // Returns false when there is nothing in it that can be played (see error()).
  bool open(const std::string &text);

  // Asks for the segments that come next. read() does it too; calling it early decides which of
  // two sources is served first.
  void request_ahead();

  // Ends at a discontinuity as if it was the end of the video, see continue_after_discontinuity().
  int read(unsigned char *to, int size) override;
  bool ready() override;

  // read() has ended because the time stamps, and perhaps the format, begin anew in the next
  // segment. Goes on with that segment; the caller has to read it with a new demuxer. Returns
  // false when that was not the reason.
  bool continue_after_discontinuity();

  // For a demuxer that lost its place in the middle of a segment: goes on with the next one, which
  // has to be read with a new demuxer. Returns false when there is none.
  bool continue_with_next_segment();

  // The next read() begins with the segment that contains this time. Not possible for something
  // live.
  bool seek_to_time(double seconds);

  // The time in the video, in seconds, of the first byte that read() gave after open(),
  // seek_to_time() or one of the functions that continue.
  double start_time() const { return start_time_; }

  // In seconds, or -1 for something live.
  double duration() const { return playlist_.duration(); }

private:
  // A segment, or the initialisation section that belongs to it.
  struct Request {
    HlsSegment segment;
    bool is_init_section = false;
    HttpStream stream;
    HlsDecrypter decrypter;
    long long bytes_read = 0;
    int retries = 0;

    const std::string &url() const { return is_init_section ? segment.init_url : segment.url; }

    const ByteRange &range() const { return is_init_section ? segment.init_range : segment.range; }
  };

  void begin_at_segment(size_t index);
  void add_request(const HlsSegment &segment, bool is_init_section);
  void finish_request();
  bool recover_request();
  void update_live_playlist();
  bool wait_for_segments();
  bool start_decrypting(Request &request);

  std::string url_;
  std::string headers_;
  HlsPlaylist playlist_;

  size_t next_segment_ = 0;       // the first one that was not asked for yet
  std::vector<Request> requests_; // the one that is being read, then the next ones
  std::string init_url_;          // the initialisation section that was sent last
  int failures_ = 0;              // since bytes came for the last time

  bool at_start_ = true;               // no byte was given since start_time() changed
  bool discontinuity_reached_ = false; // see continue_after_discontinuity()
  double start_time_ = 0;

  // A key is mostly used for many segments.
  std::string key_url_;
  std::string key_;

  // Something live: the playlist is read again and again.
  HttpStream playlist_stream_;
  std::string playlist_text_;
  unsigned playlist_requested_at_ = 0; // on the host's clock
  unsigned playlist_interval_ms_ = 0;
  int playlist_failures_ = 0;
};
