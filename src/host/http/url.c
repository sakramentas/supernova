/* SPDX-License-Identifier: MIT */
#include "host/http/url.h"
#include "host/util/strings.h"

static const char HTTP[] = "http://";
static const char HTTPS[] = "https://";

enum { HTTP_LENGTH = sizeof HTTP - 1, HTTPS_LENGTH = sizeof HTTPS - 1 };

static int ends_host(char c) {
  return !c || c == '/' || c == '?' || c == '#';
}

int url_host(const char *url, char host[URL_HOST_SIZE]) {
  int length = 0;
  host[0] = 0;
  if (!str_starts_with(url, HTTPS)) {
    return 0;
  }
  const char *at = url + HTTPS_LENGTH;
  while (!ends_host(*at) && *at != ':') {
    if (length == URL_HOST_SIZE - 1) {
      /* Not the beginning of it: that would be the name of another host, with its cookies. */
      host[0] = 0;
      return 0;
    }
    host[length++] = *at++;
  }
  host[length] = 0;
  return length;
}

const char *url_path(const char *url) {
  if (!str_starts_with(url, HTTPS)) {
    return url + str_len(url);
  }
  url += HTTPS_LENGTH;
  while (!ends_host(*url)) {
    url++;
  }
  return url;
}

int url_same_origin(const char *a, const char *b) {
  size_t length = (size_t)(url_path(a) - a);
  return length == (size_t)(url_path(b) - b) && !memcmp(a, b, length);
}

/* A new text from the first bytes of `start`, all of `middle` and the first bytes of `end`. */
static char *join(const char *start, int start_length, const char *middle, const char *end,
                  int end_length) {
  int middle_length = str_len(middle);
  char *joined = ihu_alloc((DWORD)(start_length + middle_length + end_length) + 1);
  if (joined) {
    memcpy(joined, start, (size_t)start_length);
    memcpy(joined + start_length, middle, (size_t)middle_length);
    memcpy(joined + start_length + middle_length, end, (size_t)end_length);
  }
  return joined;
}

char *url_with_https(const char *http_url) {
  const char *rest = http_url + HTTP_LENGTH;
  return join("", 0, HTTPS, rest, str_len(rest));
}

/* The length of the address up to the last '/' of its path, with that '/'. 0: it has no '/'. */
static int folder_length(const char *url) {
  int length = 0;
  for (int i = (int)(url_path(url) - url); url[i] && url[i] != '?' && url[i] != '#'; i++) {
    if (url[i] == '/') {
      length = i + 1;
    }
  }
  return length;
}

char *url_follow(const char *base, const char *location, int length) {
  if (str_starts_with(location, HTTPS)) {
    return str_dup_n(location, length);
  }
  if (str_starts_with(location, HTTP)) {
    return join("", 0, HTTPS, location + HTTP_LENGTH, length - HTTP_LENGTH);
  }
  if (str_starts_with(location, "//")) {
    return join("", 0, "https:", location, length);
  }
  int host_length = (int)(url_path(base) - base);
  if (*location == '/') {
    return join(base, host_length, "", location, length);
  }
  int folder = folder_length(base);
  if (!folder) {
    return join(base, host_length, "/", location, length);
  }
  return join(base, folder, "", location, length);
}
