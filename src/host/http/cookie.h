/* SPDX-License-Identifier: MIT
 *
 * One cookie: what it consists of, how it is read from a line of Set-Cookie, and which hosts it
 * belongs to. The collection of all cookies is in cookies.h.
 */
#pragma once

#include "host/http/url.h"
#include "host/util/strings.h"

typedef struct Cookie {
  struct Cookie *next;
  char *name;
  char *value;
  char *path;
  char host[URL_HOST_SIZE];
  int host_only; /* not for hosts below this one */
  int secure;
  int http_only;     /* hidden from scripts */
  long long expires; /* in ms since 1970; 0: when the app is closed */
} Cookie;

/* Reads a line of Set-Cookie or document.cookie, up to a line break or zero byte. `url` is the
 * address that sends it, `now` the time in ms since 1970. *is_expired: the site wants the cookie
 * to be deleted. Returns 0 if this is not a cookie, or one that the site may not set; otherwise the
 * caller releases it with cookie_free. */
Cookie *cookie_parse(const char *line, const char *url, long long now, int *is_expired);

void cookie_free(Cookie *cookie);

/* Writes the host of an https:// address in lower case and returns its length, or 0. */
int cookie_host(const char *url, char host[URL_HOST_SIZE]);

/* The part of a host that belongs to one owner: example.com of a.b.example.com. It is the end of
 * the same text. */
const char *cookie_owner_domain(const char *host);

/* Whether the host is the domain or below it. */
int cookie_is_in_domain(const char *host, const char *domain);

/* A part of a text that belongs to somebody else. */
typedef struct Span {
  const char *start;
  const char *end;
} Span;

static inline int span_length(Span span) {
  return (int)(span.end - span.start);
}

static inline char *span_copy(Span span) {
  return str_dup_n(span.start, span_length(span));
}
