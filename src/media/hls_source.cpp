// SPDX-License-Identifier: MIT
#include "media/hls_source.h"

#include "media/host_access.h"

using std::string;

enum {
  REQUESTS_AHEAD = 2,        // initialisation sections count too
  LIVE_SEGMENTS_BEHIND = 3,  // so far from its end something live begins
  MAX_FAILURES = 6,          // of segments, one after the other
  MAX_RETRIES = 2,           // of one segment
  MAX_PLAYLIST_FAILURES = 8, // of a live playlist, one after the other
  ENOUGH_TO_READ = 4 << 10,  // with less, a read() would soon have to wait
  WAIT_FOR_PLAYLIST_MS = 50, // between two looks at a live playlist that has nothing new
  RETRY_DELAY_MS = 300,      // times the number of failures
};

bool HlsSource::open(const string &text) {
  if (!playlist_.read(text, url_) || playlist_.segments.empty()) {
    error_ = MEDIA_ERROR_DECODE;
    return false;
  }
  if (playlist_.needs_license) {
    log_line("[media] this video is encrypted for licensed players");
    error_ = MEDIA_ERROR_UNSUPPORTED;
    return false;
  }
  std::vector<HlsSegment> &segments = playlist_.segments;
  bool live = !playlist_.complete;
  if (live && segments.size() > LIVE_SEGMENTS_BEHIND) {
    next_segment_ = segments.size() - LIVE_SEGMENTS_BEHIND;
  }
  if (live) {
    double now = segments[next_segment_].start;
    for (HlsSegment &segment : segments) {
      segment.start -= now;
    }
  }
  start_time_ = segments[next_segment_].start;
  playlist_requested_at_ = host->ticks();
  playlist_interval_ms_ = (unsigned)(playlist_.target_duration * 1000);
  return true;
}

// ---- requests ----

void HlsSource::add_request(const HlsSegment &segment, bool is_init_section) {
  Request request;
  request.segment = segment;
  request.is_init_section = is_init_section;
  const ByteRange &range = request.range();
  request.stream = HttpStream(request.url(), headers_, range.from, range.end);
  requests_.push_back(std::move(request));
}

void HlsSource::request_ahead() {
  while (next_segment_ < playlist_.segments.size() && requests_.size() < REQUESTS_AHEAD) {
    HlsSegment segment = playlist_.segments[next_segment_];
    next_segment_++;
    bool new_demuxer = (at_start_ && requests_.empty()) || segment.discontinuity;
    if (!segment.init_url.empty() && (new_demuxer || segment.init_url != init_url_)) {
      init_url_ = segment.init_url;
      add_request(segment, true);
      segment.discontinuity = false; // it lies before the initialisation section now
    }
    add_request(segment, false);
  }
}

// Goes on with the next segment.
void HlsSource::finish_request() {
  requests_.erase(requests_.begin());
  request_ahead();
}

// The first request was cut off or brought an error page. Asks for the rest of it if that makes
// sense, otherwise leaves it out. Returns false when read() has to give up.
bool HlsSource::recover_request() {
  Request &request = requests_.front();
  bool missing = request.stream.status() >= 400;
  if (++failures_ > MAX_FAILURES) {
    error_ = MEDIA_ERROR_NETWORK;
    return false;
  }
  if (!pause_for(RETRY_DELAY_MS * (unsigned)failures_)) {
    return false;
  }
  // Of an encrypted segment the rest cannot be asked for: bytes_read counts what was decrypted, and
  // that is not the place where the connection broke.
  if (missing || request.decrypter.started() || request.retries >= MAX_RETRIES) {
    finish_request();
    return true;
  }
  request.retries++;
  const ByteRange &range = request.range();
  request.stream = HttpStream(request.url(), headers_, range.from + request.bytes_read, range.end);
  return true;
}

bool HlsSource::start_decrypting(Request &request) {
  const HlsSegment &segment = request.segment;
  if (request.is_init_section || segment.key_url.empty() || request.decrypter.started()) {
    return true;
  }
  if (segment.key_url != key_url_) {
    string url = segment.key_url;
    string key;
    if (!fetch_text(&url, headers_, &key) || key.size() != HlsDecrypter::KEY_SIZE) {
      if (host->interrupted()) {
        return false;
      }
      log_line("[media] the key of this video does not come");
      error_ = MEDIA_ERROR_UNSUPPORTED;
      return false;
    }
    key_url_ = segment.key_url;
    key_ = key;
  }
  if (!request.decrypter.start(key_, segment.iv)) {
    error_ = MEDIA_ERROR_UNSUPPORTED;
    return false;
  }
  return true;
}

// ---- something live ----

// Asks for the playlist when it is time, and reads the answer when it is here. Does not wait.
void HlsSource::update_live_playlist() {
  if (playlist_.complete) {
    return;
  }
  if (!playlist_stream_) {
    if (host->ticks() - playlist_requested_at_ >= playlist_interval_ms_) {
      playlist_stream_ = HttpStream(url_, headers_);
      playlist_text_.clear();
      playlist_requested_at_ = host->ticks();
    }
    return;
  }

  char buffer[4096];
  int count = playlist_stream_.read_available(buffer, sizeof buffer);
  while (count > 0 && playlist_text_.size() < MAX_TEXT_SIZE) {
    playlist_text_.append(buffer, (size_t)count);
    count = playlist_stream_.read_available(buffer, sizeof buffer);
  }
  if (count >= 0) {
    return; // more of it is on the way
  }

  size_t known_segments = playlist_.segments.size();
  if (count == MEDIA_STREAM_END && playlist_.read(playlist_text_, url_)) {
    playlist_failures_ = 0;
  } else if (++playlist_failures_ > MAX_PLAYLIST_FAILURES) {
    error_ = MEDIA_ERROR_NETWORK;
    playlist_.complete = true;
  }
  // The standard asks for half the interval when the playlist has not changed.
  bool has_grown = playlist_.segments.size() > known_segments;
  playlist_interval_ms_ = (unsigned)(playlist_.target_duration * (has_grown ? 1000 : 500));
  playlist_stream_ = HttpStream();
  request_ahead();
}

// Everything that the playlist names has been read. Returns false when a new command came.
bool HlsSource::wait_for_segments() {
  update_live_playlist();
  return pause_for(WAIT_FOR_PLAYLIST_MS);
}

// ---- reading ----

bool HlsSource::ready() {
  update_live_playlist();
  if (requests_.empty()) {
    bool at_end = next_segment_ >= playlist_.segments.size() && playlist_.complete;
    return discontinuity_reached_ || at_end;
  }
  const Request &current = requests_.front();
  if (current.segment.discontinuity && !at_start_) {
    return true;
  }
  return current.stream.available() >= ENOUGH_TO_READ || current.stream.finished();
}

int HlsSource::read(unsigned char *to, int size) {
  for (;;) {
    if (host->interrupted()) {
      return -1;
    }
    if (requests_.empty()) {
      request_ahead();
    }
    if (requests_.empty()) {
      if (playlist_.complete) {
        return error_ ? -1 : 0;
      }
      if (!wait_for_segments()) {
        return -1;
      }
      continue;
    }

    Request &current = requests_.front();
    if (current.segment.discontinuity && !at_start_) {
      discontinuity_reached_ = true;
      return 0;
    }
    if (at_start_) {
      at_start_ = false;
      start_time_ = current.segment.start;
    }
    current.segment.discontinuity = false;
    if (!start_decrypting(current)) {
      return -1;
    }

    int count = current.decrypter.started() ? current.decrypter.read(current.stream, to, size)
                                            : current.stream.read(to, size);
    if (count == STREAM_INTERRUPTED) {
      return -1;
    }
    if (count > 0 && !current.bytes_read) {
      int status = current.stream.status();
      if (status != 200 && status != 206) {
        count = MEDIA_STREAM_CUT; // an error page is not a part of the video
      }
    }
    if (count > 0) {
      current.bytes_read += count;
      failures_ = 0;
      return count;
    }
    if (count == MEDIA_STREAM_END) {
      if (!current.bytes_read) {
        failures_++;
      }
      finish_request();
      continue;
    }
    if (!recover_request()) {
      return -1;
    }
  }
}

void HlsSource::begin_at_segment(size_t index) {
  requests_.clear();
  next_segment_ = index;
  init_url_.clear();
  at_start_ = true;
  discontinuity_reached_ = false;
}

bool HlsSource::seek_to_time(double seconds) {
  if (!playlist_.complete) {
    return false;
  }
  const std::vector<HlsSegment> &segments = playlist_.segments;
  size_t i = 0;
  while (i + 1 < segments.size() && segments[i + 1].start <= seconds) {
    i++;
  }
  begin_at_segment(i);
  start_time_ = segments[i].start;
  return true;
}

bool HlsSource::continue_after_discontinuity() {
  if (!discontinuity_reached_) {
    return false;
  }
  discontinuity_reached_ = false;
  at_start_ = true;
  return true;
}

bool HlsSource::continue_with_next_segment() {
  size_t next = next_segment_;
  for (const Request &request : requests_) {
    bool lost = request.bytes_read > 0; // only the first one can be
    if (!request.is_init_section && !lost) {
      next--;
    }
  }
  bool at_end = next >= playlist_.segments.size() && playlist_.complete;
  if (error_ || at_end) {
    return false;
  }
  begin_at_segment(next);
  return true;
}
