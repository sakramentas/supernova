// SPDX-License-Identifier: MIT
#include "media/open_source.h"

#include "media/hls_playlist.h"
#include "media/host_access.h"

using std::string;

static OpenedSource failed(int error, const char *reason) {
  OpenedSource nothing;
  if (!host->interrupted()) { // otherwise that is the reason, and the player tries again later
    nothing.error = error;
    nothing.reason = reason;
  }
  return nothing;
}

static OpenedSource open_playlist(string url, const string &headers, string text) {
  OpenedSource opened;
  if (is_master_playlist(text)) {
    HlsVariant variant = choose_variant(text, url, host->language());
    if (!variant.playable) {
      return failed(MEDIA_ERROR_UNSUPPORTED, "the playlist has no variant that can be played");
    }
    log_line("[media] chose the variant %d x %d, %d bits per second%s", variant.width,
             variant.height, variant.bandwidth,
             variant.audio_url.empty() ? "" : ", with the sound by itself");
    opened.audio_url = variant.audio_url;
    url = variant.video_url;
    if (!fetch_text(&url, headers, &text)) {
      return failed(MEDIA_ERROR_NETWORK, "the playlist of the variant does not come");
    }
  }
  opened.playlist = std::make_unique<HlsSource>(url, headers);
  if (!opened.playlist->open(text)) {
    return failed(opened.playlist->error(), "the playlist cannot be played");
  }
  return opened;
}

OpenedSource open_source(const string &url, const string &headers) {
  auto file = std::make_unique<HttpFile>(url, headers);
  if (!file->open()) {
    return failed(file->error(), "it does not come");
  }
  unsigned char buffer[2048];
  int count = file->read(buffer, sizeof buffer);
  if (count <= 0) {
    return failed(MEDIA_ERROR_NETWORK, "nothing in it");
  }
  string beginning((const char *)buffer, (size_t)count);
  if (!is_playlist(beginning)) {
    OpenedSource opened;
    opened.file = std::move(file);
    opened.first_bytes = beginning;
    return opened;
  }

  string text = beginning;
  while (count > 0 && text.size() < MAX_TEXT_SIZE) {
    count = file->read(buffer, sizeof buffer);
    if (count > 0) {
      text.append((const char *)buffer, (size_t)count);
    }
  }
  if (count < 0) {
    return failed(MEDIA_ERROR_NETWORK, "the playlist does not come");
  }
  string final_url = file->url();
  file.reset(); // its connection is of use for the next request
  return open_playlist(final_url, headers, text);
}
