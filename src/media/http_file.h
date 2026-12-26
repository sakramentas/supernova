// SPDX-License-Identifier: MIT
//
// One media file on a server.
#pragma once

#include <string>
#include <vector>

#include "media/http_stream.h"
#include "media/source.h"

// The file is asked for in ranges of bytes, as far as the server supports that. The unit has only
// one line to the network, and between two ranges the requests of the page get their turn on it.
class HttpFile : public Source {
public:
  // headers: complete lines, to be sent with every request.
  HttpFile(std::string url, std::string headers)
      : url_(std::move(url)), headers_(std::move(headers)) {}

  // Waits for the answer to the first request. Returns false when none came (see error()) or a new
  // command interrupted it.
  bool open();

  // The address that the file really comes from, after redirections.
  const std::string &url() const { return url_; }

  int read(unsigned char *to, int size) override;
  bool ready() override;

  long long size() const override { return size_; }

  bool can_seek() const override { return supports_ranges_ && size_ > 0; }

  bool seek(long long position) override;

private:
  // The bytes from..end of the file; end is -1 for everything.
  struct Request {
    HttpStream stream;
    long long from;
    long long end;
  };

  void add_request(long long from, long long end);
  void request_ahead();
  void restart_from_beginning();
  void understand_answer(int status, const char *headers);
  bool skip_bytes();
  bool retry_later();
  bool skip_within_first_request(long long position);

  std::string url_;
  std::string headers_;
  // The one that is being read, then those that follow it without a gap.
  std::vector<Request> requests_;
  long long position_ = 0;
  long long size_ = -1;
  bool supports_ranges_ = false;
  // The server could not continue in the middle: so many bytes were read before.
  long long bytes_to_skip_ = 0;
  int failures_ = 0; // since bytes came for the last time
};
