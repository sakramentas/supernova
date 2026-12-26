// SPDX-License-Identifier: MIT
//
// Requests for bytes from the network, and waiting for them. While the player waits it goes on
// decoding, and it stops waiting as soon as a new command makes the present work pointless.
#pragma once

#include <memory>
#include <string>

#include "media/host_access.h"

// Is called again and again while the player waits, so that sound and pictures go on. Returns
// false when it had nothing to do. Never 0.
extern bool (*work_while_waiting)();

// Lets some time pass. Returns false at once when a new command interrupts it.
bool pause_for(unsigned ms);

// What the functions below return, besides the values MEDIA_STREAM_...
enum { STREAM_INTERRUPTED = -3 };

// One request and its answer. The host forgets both when the object goes.
class HttpStream {
public:
  HttpStream() = default;
  // Asks for the bytes from..end; end is the first one that is not wanted, -1 means everything.
  // headers: complete lines, to be sent with the request.
  HttpStream(const std::string &url, const std::string &headers, long long from = 0,
             long long end = -1);

  explicit operator bool() const { return stream_ != nullptr; }

  // Waits for bytes. Returns how many came, MEDIA_STREAM_... or STREAM_INTERRUPTED.
  int read(void *to, int size);
  // The same without waiting: 0 when nothing is here yet.
  int read_available(void *to, int size);
  // Waits until the answer begins and returns its status, 0 when none came, or
  // STREAM_INTERRUPTED. *headers belongs to the stream; it is "" when no answer came.
  int wait_for_answer(const char **headers);

  // The number of bytes that can be read now, or MEDIA_STREAM_...
  int available() const;
  // The status of the answer, 0 as long as it has not begun.
  int status() const;
  // Nothing more comes: what is here is all.
  bool finished() const;

private:
  struct Closer {
    void operator()(void *stream) const { host->stream_close(stream); }
  };

  std::unique_ptr<void, Closer> stream_;
};

// How often the player follows a redirection before it gives up.
enum { MAX_REDIRECTS = 8 };

// Does this status send the client to another address?
bool is_redirect(int status);

// Reads something small, such as a playlist or a key, up to 4 MB. *url becomes the address that
// it really came from. Returns false when it does not come or a new command interrupts it.
bool fetch_text(std::string *url, const std::string &headers, std::string *text);

// The size up to which fetch_text() and its relatives believe that something is a playlist.
enum { MAX_TEXT_SIZE = 4 << 20 };
