// SPDX-License-Identifier: MIT
#include "media/http_stream.h"

#include "media/http_headers.h"
#include "media/url.h"

using std::string;

// How long the host may sleep when neither the network nor the decoders have anything for us.
static const int IDLE_WAIT_MS = 10;

static bool nothing_to_do() {
  return false;
}

bool (*work_while_waiting)() = nothing_to_do;

bool pause_for(unsigned ms) {
  unsigned start = host->ticks();
  while (host->ticks() - start < ms) {
    if (host->interrupted()) {
      return false;
    }
    host->stream_read(nullptr, nullptr, 0, work_while_waiting() ? 0 : IDLE_WAIT_MS);
  }
  return true;
}

HttpStream::HttpStream(const string &url, const string &headers, long long from, long long end)
    : stream_(host->stream_open(url.c_str(), headers.c_str(), from, end)) {}

int HttpStream::read(void *to, int size) {
  if (!stream_) { // the host had no memory for it, and would wait for ever
    return MEDIA_STREAM_CUT;
  }
  int wait_ms = 0;
  for (;;) {
    int count = host->stream_read(stream_.get(), to, size, wait_ms);
    if (count) {
      return count;
    }
    if (host->interrupted()) {
      return STREAM_INTERRUPTED;
    }
    wait_ms = work_while_waiting() ? 0 : IDLE_WAIT_MS;
  }
}

int HttpStream::read_available(void *to, int size) {
  return host->stream_read(stream_.get(), to, size, 0);
}

int HttpStream::wait_for_answer(const char **headers) {
  *headers = "";
  for (;;) {
    int status = 0;
    const char *answer = nullptr;
    int bytes = host->stream_available(stream_.get(), &status, &answer);
    if (answer) {
      *headers = answer;
      return status;
    }
    if (bytes < 0) {
      return 0;
    }
    if (host->interrupted()) {
      return STREAM_INTERRUPTED;
    }
    host->stream_read(stream_.get(), nullptr, 0, work_while_waiting() ? 0 : IDLE_WAIT_MS);
  }
}

int HttpStream::available() const {
  int status;
  const char *headers;
  return host->stream_available(stream_.get(), &status, &headers);
}

int HttpStream::status() const {
  int status = 0;
  const char *headers;
  host->stream_available(stream_.get(), &status, &headers);
  return status;
}

bool HttpStream::finished() const {
  return host->stream_finished(stream_.get());
}

bool is_redirect(int status) {
  return status >= 301 && status <= 308 && status != 304; // 304: not modified
}

static bool read_all(HttpStream &stream, string *text) {
  char buffer[4096];
  for (;;) {
    int count = stream.read(buffer, sizeof buffer);
    if (count == MEDIA_STREAM_END) {
      return true;
    }
    if (count <= 0 || text->size() > MAX_TEXT_SIZE) {
      return false;
    }
    text->append(buffer, (size_t)count);
  }
}

bool fetch_text(string *url, const string &headers, string *text) {
  text->clear();
  for (int redirects = 0; redirects < MAX_REDIRECTS; redirects++) {
    HttpStream stream(*url, headers);
    const char *answer;
    int status = stream.wait_for_answer(&answer);
    if (is_redirect(status)) {
      string location = header_value(answer, "location");
      if (location.empty()) {
        return false;
      }
      *url = join_url(*url, location);
      continue;
    }
    if (status != 200) {
      log_line("[media] status %d instead of a playlist or key", status);
      return false;
    }
    return read_all(stream, text);
  }
  return false;
}
