// SPDX-License-Identifier: MIT
#include "media/http_file.h"

#include <algorithm>
#include <cstdlib>

#include "media/http_headers.h"
#include "media/url.h"

using std::string;

enum {
  FIRST_RANGE = 256 << 10, // small: perhaps only the beginning is wanted
  NEXT_RANGE = 512 << 10,
  AHEAD = 1536 << 10,       // so much is asked for before it is needed
  CHEAP_SKIP = 64 << 10,    // reading and dropping so much is quicker than a new request
  ENOUGH_TO_READ = 4 << 10, // with less, a read() would soon have to wait
  MAX_FAILURES = 4,
};

void HttpFile::add_request(long long from, long long end) {
  requests_.push_back({HttpStream(url_, headers_, from, end), from, end});
}

bool HttpFile::open() {
  for (int redirects = 0; redirects < MAX_REDIRECTS; redirects++) {
    requests_.clear();
    add_request(0, FIRST_RANGE);
    const char *answer;
    int status = requests_[0].stream.wait_for_answer(&answer);
    if (status == STREAM_INTERRUPTED) {
      return false;
    }
    if (is_redirect(status)) {
      string location = header_value(answer, "location");
      if (location.empty()) {
        break;
      }
      url_ = join_url(url_, location);
      continue;
    }
    if (status != 200 && status != 206) {
      log_line("[media] status %d", status);
      break;
    }
    understand_answer(status, answer);
    position_ = 0;
    request_ahead();
    return true;
  }
  error_ = MEDIA_ERROR_NETWORK;
  return false;
}

// Learns from the first answer how long the file is and whether the server supports ranges.
void HttpFile::understand_answer(int status, const char *headers) {
  Request &first = requests_[0];
  string range = header_value(headers, "content-range"); // "bytes 0-262143/1107337"
  size_t slash = range.find('/');
  if (status == 206 && slash != string::npos && range[slash + 1] != '*') {
    supports_ranges_ = true;
    size_ = atoll(range.c_str() + slash + 1);
    first.end = std::min(first.end, size_);
    return;
  }
  supports_ranges_ = false;
  string length = header_value(headers, "content-length");
  size_ = status == 200 && !length.empty() ? atoll(length.c_str()) : -1;
  first.end = -1;
}

// Keeps the server busy with what comes next.
void HttpFile::request_ahead() {
  if (!supports_ranges_) {
    return;
  }
  if (requests_.empty()) {
    add_request(position_, std::min(size_, position_ + FIRST_RANGE));
  }
  while (requests_.back().end < size_ && requests_.back().end - position_ < AHEAD) {
    long long from = requests_.back().end;
    add_request(from, std::min(size_, from + NEXT_RANGE));
  }
}

// For a server without ranges: everything once more, and what was read already is dropped.
void HttpFile::restart_from_beginning() {
  add_request(0, -1);
  bytes_to_skip_ = position_;
}

// After a failed request. Returns false when there is no sense in another one.
bool HttpFile::retry_later() {
  requests_.clear();
  if (++failures_ > MAX_FAILURES) {
    log_line("[media] the file does not come: gave up at %lld of %lld", position_, size_);
    error_ = MEDIA_ERROR_NETWORK;
    return false;
  }
  return pause_for(500 * (unsigned)failures_);
}

// Drops some of the bytes that restart_from_beginning() brings again. Returns false when read()
// has to give up.
bool HttpFile::skip_bytes() {
  unsigned char dropped[4096];
  int size = (int)std::min(bytes_to_skip_, (long long)sizeof dropped);
  int count = requests_[0].stream.read(dropped, size);
  if (count == STREAM_INTERRUPTED) {
    return false;
  }
  if (count > 0) {
    bytes_to_skip_ -= count;
    return true;
  }
  return retry_later();
}

int HttpFile::read(unsigned char *to, int size) {
  for (;;) {
    if (size_ >= 0 && position_ >= size_) {
      return 0;
    }
    if (requests_.empty()) {
      if (supports_ranges_) {
        request_ahead();
      } else {
        restart_from_beginning();
      }
    }
    if (bytes_to_skip_) {
      if (!skip_bytes()) {
        return -1;
      }
      continue;
    }

    Request &current = requests_[0];
    int wanted = size;
    if (current.end >= 0) {
      wanted = (int)std::min((long long)size, current.end - position_);
    }
    int count = wanted > 0 ? current.stream.read(to, wanted) : MEDIA_STREAM_END;
    if (count == STREAM_INTERRUPTED) {
      return -1;
    }
    bool first_bytes = position_ == current.from;
    if (count > 0 && supports_ranges_ && first_bytes && current.stream.status() != 206) {
      count = MEDIA_STREAM_CUT; // an error page is not a part of the video
    }
    if (count > 0) {
      position_ += count;
      failures_ = 0;
      request_ahead();
      return count;
    }
    if (count == MEDIA_STREAM_END && !supports_ranges_) {
      size_ = position_;
      return 0;
    }
    if (count == MEDIA_STREAM_END && position_ >= current.end) {
      requests_.erase(requests_.begin());
      continue;
    }
    if (!retry_later()) {
      return -1;
    }
  }
}

bool HttpFile::ready() {
  if (size_ >= 0 && position_ >= size_) {
    return true;
  }
  if (requests_.empty()) {
    request_ahead();
  }
  if (requests_.empty() || bytes_to_skip_) {
    return true; // read() has to begin again from the start
  }
  int available = requests_[0].stream.available();
  if (available == MEDIA_STREAM_END && supports_ranges_ && requests_.size() > 1) {
    return requests_[1].stream.available() > 0 || requests_[1].stream.finished();
  }
  return available >= ENOUGH_TO_READ || requests_[0].stream.finished();
}

// Goes forward to a place in the request that is being read, when its bytes are here or nearly so.
bool HttpFile::skip_within_first_request(long long position) {
  if (requests_.empty()) {
    return false;
  }
  Request &current = requests_[0];
  long long at = std::max(position_, current.from);
  if (position < at) {
    return false;
  }
  if (position - at > std::max(0, current.stream.available()) && position - at >= CHEAP_SKIP) {
    return false;
  }
  position_ = at;
  while (position_ < position) {
    unsigned char dropped[4096];
    int size = (int)std::min(position - position_, (long long)sizeof dropped);
    int count = current.stream.read(dropped, size);
    if (count <= 0) {
      return false;
    }
    position_ += count;
  }
  return true;
}

bool HttpFile::seek(long long position) {
  if (position < 0 || (size_ >= 0 && position > size_)) {
    return false;
  }
  if (position == position_) {
    return true;
  }
  if (!supports_ranges_) {
    return false;
  }
  while (!requests_.empty() && position >= requests_[0].end) {
    requests_.erase(requests_.begin());
  }
  if (skip_within_first_request(position)) {
    request_ahead();
    return true;
  }
  requests_.clear();
  position_ = position;
  return true;
}
