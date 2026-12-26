// SPDX-License-Identifier: MIT
#include "engine/address.h"

#include <cctype>
#include <cstdio>

#include "engine/internal_pages.h"

using std::string;

namespace {

/* Its pages are plain HTML, which is all that this engine needs to show results. */
const char SEARCH_URL[] = "https://lite.duckduckgo.com/lite/?q=";

const char *const MEDIA_EXTENSIONS[] = {
    "mp4", "m4v", "mov", "webm", "mkv", "mp3", "aac", "m4a", "ogg", "opus", "m3u8", "m3u", "ts",
};

const char *const LOCKED_SERVICES[] = {
    ".youtube.com",    ".youtu.be",       ".netflix.com",
    ".primevideo.com", ".disneyplus.com", ".hbomax.com",
};

bool starts_with(const string &text, const char *prefix) {
  return text.rfind(prefix, 0) == 0;
}

bool ends_with(const string &text, const string &suffix) {
  return text.size() >= suffix.size() &&
         text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
}

string lower_case(string text) {
  for (char &c : text) {
    c = (char)tolower((unsigned char)c);
  }
  return text;
}

string percent_encoded(const string &text) {
  string encoded;
  char code[4];
  for (unsigned char c : text) {
    if (isalnum(c)) {
      encoded += (char)c;
    } else {
      snprintf(code, sizeof code, "%%%02X", c);
      encoded += code;
    }
  }
  return encoded;
}

string without_spaces_around(const string &text) {
  const size_t first = text.find_first_not_of(' ');
  if (first == string::npos) {
    return "";
  }
  return text.substr(first, text.find_last_not_of(' ') - first + 1);
}

} // namespace

bool is_media_url(const string &url) {
  if (!starts_with(url, "http") && !starts_with(url, "app://")) {
    return false;
  }
  const string path = url.substr(0, url.find_first_of("?#"));
  const size_t path_start = path.find('/', sizeof "https://" - 1);
  const size_t dot = path.rfind('.');
  if (dot == string::npos || path_start == string::npos || dot < path_start) {
    return false;
  }
  const string extension = lower_case(path.substr(dot + 1));
  for (const char *known : MEDIA_EXTENSIONS) {
    if (extension == known) {
      return true;
    }
  }
  return false;
}

const char *locked_streaming_service(const string &url) {
  const size_t scheme_end = url.find("://");
  if (!starts_with(url, "http") || scheme_end == string::npos) {
    return nullptr;
  }
  const size_t host_start = scheme_end + 3;
  const size_t host_end = url.find_first_of("/?#:", host_start);
  /* With a dot in front, so that "youtube.com" itself matches, but "notyoutube.com" does not. */
  const string host = "." + lower_case(url.substr(host_start, host_end - host_start));
  for (const char *service : LOCKED_SERVICES) {
    if (ends_with(host, service)) {
      return service;
    }
  }
  return nullptr;
}

string url_from_typed_text(string text) {
  text = without_spaces_around(text);
  const string internal_page = from_supernova_address(text);
  if (!internal_page.empty()) {
    return internal_page;
  }
  if (text.empty() || text.find("://") != string::npos) {
    return text;
  }
  const bool looks_like_host = text.find(' ') == string::npos && text.find('.') != string::npos;
  if (looks_like_host) {
    const bool has_path = text.find('/') != string::npos;
    return "https://" + text + (has_path ? "" : "/");
  }
  return SEARCH_URL + percent_encoded(text);
}
