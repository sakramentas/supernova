// SPDX-License-Identifier: MIT
//
// Finds out what an address leads to: a media file, or a playlist of HLS.
#pragma once

#include <memory>
#include <string>

#include "media/hls_source.h"
#include "media/http_file.h"

struct OpenedSource {
  // One of the two is set, unless it failed.
  std::unique_ptr<HttpFile> file;
  std::unique_ptr<HlsSource> playlist;
  // Of a file: its beginning, which was read to see what it is.
  std::string first_bytes;
  // Of a playlist: the address of the sound when it comes by itself, or "".
  std::string audio_url;

  // Why it failed: MEDIA_ERROR_..., and a text for the log. When a new command interrupted it,
  // error is 0 and nothing is set.
  int error = 0;
  const char *reason = "";
};

// Asks for the address and waits for the beginning of the answer. Of a master playlist the
// variant that suits the unit best is opened.
OpenedSource open_source(const std::string &url, const std::string &headers);
