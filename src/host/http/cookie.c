/* SPDX-License-Identifier: MIT */
#include "host/http/cookie.h"
#include "host/util/calendar.h"

enum {
  LONGEST_LINE = 4096,
  LARGEST_NUMBER = 1000000000, /* in dates and ages; anything above is as good as this */
};

/* 400 days, as in other browsers */
static const long long LONGEST_AGE_S = 34560000;

void cookie_free(Cookie *cookie) {
  ihu_free(cookie->name);
  ihu_free(cookie->value);
  ihu_free(cookie->path);
  ihu_free(cookie);
}

/* ---- Hosts ---- */

int cookie_host(const char *url, char host[URL_HOST_SIZE]) {
  int length = url_host(url, host);
  for (int i = 0; i < length; i++) {
    host[i] = (char)ascii_lower(host[i]);
  }
  return length;
}

/* The place of the last dot before `end`, or -1. */
static int find_dot_before(const char *host, int end) {
  int i = end - 1;
  while (i >= 0 && host[i] != '.') {
    i--;
  }
  return i;
}

/* The part of a host that belongs to one owner: example.com of a.b.example.com, and example.com.br
 * of www.example.com.br. There is a list of about a hundred kilobytes for this (the Public Suffix
 * List). Two rules do for most of it: usually it is the last two labels, and three where the last
 * two are as short as in "com.br" or "co.uk". */
const char *cookie_owner_domain(const char *host) {
  int length = str_len(host);
  int last_dot = find_dot_before(host, length);
  int second_dot = find_dot_before(host, last_dot);
  if (second_dot < 0) {
    return host;
  }
  int last_label = length - last_dot - 1;
  int second_label = last_dot - second_dot - 1;
  if (last_label == 2 && second_label <= 3) {
    return host + find_dot_before(host, second_dot) + 1;
  }
  return host + second_dot + 1;
}

int cookie_is_in_domain(const char *host, const char *domain) {
  int host_length = str_len(host);
  int domain_length = str_len(domain);
  if (host_length <= domain_length) {
    return str_eq(host, domain);
  }
  const char *tail = host + host_length - domain_length;
  return tail[-1] == '.' && str_eq(tail, domain);
}

/* ---- Reading a line of Set-Cookie ---- */

/* lower: in lower case */
static int span_is(Span span, const char *lower) {
  return span_length(span) == str_len(lower) && str_starts_with_any_case(span.start, lower);
}

static Span trim_spaces(Span span) {
  while (span.start < span.end && *span.start == ' ') {
    span.start++;
  }
  while (span.start < span.end && span.end[-1] == ' ') {
    span.end--;
  }
  return span;
}

static int is_space_or_quote(char c) {
  return c == ' ' || c == '"';
}

static Span trim_spaces_and_quotes(Span span) {
  while (span.start < span.end && is_space_or_quote(*span.start)) {
    span.start++;
  }
  while (span.start < span.end && is_space_or_quote(span.end[-1])) {
    span.end--;
  }
  return span;
}

/* The next part of the line up to a ';', cut in two at the first '='. */
typedef struct Pair {
  Span name;
  Span value; /* empty if there is no '=' */
  int has_value;
} Pair;

/* Moves line->start behind the part. */
static Pair read_pair(Span *line) {
  Pair pair = {{0}, {0}, 0};
  const char *at = line->start;
  pair.name.start = at;
  while (at < line->end && *at != ';' && *at != '=') {
    at++;
  }
  pair.name.end = at;
  if (at < line->end && *at == '=') {
    pair.has_value = 1;
    at++;
  }
  pair.value.start = at;
  while (at < line->end && *at != ';') {
    at++;
  }
  pair.value.end = at;
  line->start = at < line->end ? at + 1 : at;
  return pair;
}

/* Reads all digits. */
static long long read_number(Span *text) {
  long long number = 0;
  for (; text->start < text->end && is_digit(*text->start); text->start++) {
    if (number < LARGEST_NUMBER) {
      number = number * 10 + (*text->start - '0');
    }
  }
  return number;
}

/* The month that the text begins with, 1 to 12, or 0. */
static int read_month(Span text) {
  static const char names[12][4] = {"jan", "feb", "mar", "apr", "may", "jun",
                                    "jul", "aug", "sep", "oct", "nov", "dec"};
  for (int i = 0; i < 12 && span_length(text) >= 3; i++) {
    if (str_starts_with_any_case(text.start, names[i])) {
      return i + 1;
    }
  }
  return 0;
}

/* What follows the hour: ":07:28" or ":07". Returns seconds. */
static long long read_minutes(Span *text) {
  long long seconds = 0;
  for (int unit = 60; unit && text->start < text->end && *text->start == ':'; unit /= 60) {
    text->start++;
    seconds += read_number(text) * unit;
  }
  return seconds;
}

/* Reads "Wed, 21 Oct 2026 07:28:00 GMT" and its relatives, for example with '-' in the date or only
 * two digits of the year. Returns 0 if it is not a date. */
static int read_date(Span text, long long *ms) {
  long long day = 0;
  long long year = 0;
  long long seconds = 0;
  int month = 0;
  while (text.start < text.end) {
    if (is_digit(*text.start)) {
      const char *start = text.start;
      long long number = read_number(&text);
      if (text.start < text.end && *text.start == ':') {
        seconds = number * 3600 + read_minutes(&text);
      } else if (text.start - start <= 2 && !day) {
        day = number;
      } else if (!year) {
        year = number;
        if (year < 100) {
          year += year < 70 ? 2000 : 1900;
        }
      }
    } else if (is_letter(*text.start)) {
      if (!month) {
        month = read_month(text);
      }
      while (text.start < text.end && is_letter(*text.start)) {
        text.start++;
      }
    } else {
      text.start++;
    }
  }
  if (!day || !month || year < 1601 || year > 9999) {
    return 0;
  }
  *ms = calendar_ms_since_1970((int)year, month, (int)day, seconds);
  return 1;
}

/* A cookie while its line is being read. */
typedef struct Draft {
  Cookie *cookie;
  const char *sender; /* the host that sends it */
  long long now;
  int has_max_age; /* it counts more than Expires */
  int is_expired;
  int has_domain;
  int is_refused;
} Draft;

static void set_expiry(Draft *draft, long long expires) {
  draft->is_expired = expires <= draft->now;
  draft->cookie->expires = expires;
}

static void read_max_age(Draft *draft, Span value) {
  int is_negative = value.start < value.end && *value.start == '-';
  value.start += is_negative;
  if (value.start == value.end || !is_digit(*value.start)) {
    return;
  }
  long long age = read_number(&value);
  if (is_negative) {
    age = 0;
  } else if (age > LONGEST_AGE_S) {
    age = LONGEST_AGE_S;
  }
  draft->has_max_age = 1;
  set_expiry(draft, draft->now + age * 1000);
}

/* A site may give a cookie to all hosts of its owner, but not to those of another one, and not to
 * everybody's below "com". */
static void read_domain(Draft *draft, Span value) {
  char domain[URL_HOST_SIZE] = {0};
  if (*value.start == '.') {
    value.start++;
  }
  int length = span_length(value);
  if (length >= URL_HOST_SIZE) {
    draft->is_refused = 1;
    return;
  }
  for (int i = 0; i < length; i++) {
    domain[i] = (char)ascii_lower(value.start[i]);
  }
  if (!cookie_is_in_domain(draft->sender, domain) ||
      length < str_len(cookie_owner_domain(draft->sender))) {
    draft->is_refused = 1;
    return;
  }
  memcpy(draft->cookie->host, domain, sizeof domain);
  draft->cookie->host_only = 0;
  draft->has_domain = 1;
}

static void read_attribute(Draft *draft, Pair attribute) {
  Cookie *cookie = draft->cookie;
  Span name = trim_spaces(attribute.name);
  Span value = trim_spaces_and_quotes(attribute.value);
  int has_value = value.start < value.end;
  long long expires;
  if (span_is(name, "secure")) {
    cookie->secure = 1;
  } else if (span_is(name, "httponly")) {
    cookie->http_only = 1;
  } else if (span_is(name, "max-age")) {
    read_max_age(draft, value);
  } else if (span_is(name, "expires")) {
    if (!draft->has_max_age && read_date(value, &expires)) {
      set_expiry(draft, expires);
    }
  } else if (span_is(name, "path")) {
    if (has_value && *value.start == '/') {
      ihu_free(cookie->path);
      cookie->path = span_copy(value);
    }
  } else if (span_is(name, "domain")) {
    if (has_value) {
      read_domain(draft, value);
    }
  }
}

/* The folder of the page, without the '/' at its end. */
static char *default_path(const char *url) {
  const char *path = url_path(url);
  int length = 0;
  for (int i = 0; path[i] && path[i] != '?' && path[i] != '#'; i++) {
    if (path[i] == '/') {
      length = i;
    }
  }
  return length ? str_dup_n(path, length) : str_dup("/");
}

/* Names with these beginnings promise something about the cookie, and it must be true. */
static int keeps_promise_of_name(const Draft *draft) {
  const Cookie *cookie = draft->cookie;
  if (str_starts_with(cookie->name, "__Secure-")) {
    return cookie->secure;
  }
  if (str_starts_with(cookie->name, "__Host-")) {
    return cookie->secure && !draft->has_domain && str_eq(cookie->path, "/");
  }
  return 1;
}

/* Cuts the line at its end. Returns 0 if it is too long or has control characters in it. */
static int read_line(const char *text, Span *line) {
  const char *end = text;
  while (*end && *end != '\r' && *end != '\n') {
    if ((unsigned char)*end < ' ') {
      return 0;
    }
    end++;
  }
  *line = (Span){text, end};
  return end - text <= LONGEST_LINE;
}

/* Fills draft->cookie from the line. Returns 0 if this is not a cookie or we do not take it. */
static int read_cookie(Draft *draft, const char *url, Span line) {
  Cookie *cookie = draft->cookie;
  Pair first = read_pair(&line);
  Span name = trim_spaces(first.name);
  if (!first.has_value || !span_length(name)) {
    return 0;
  }
  memcpy(cookie->host, draft->sender, URL_HOST_SIZE);
  cookie->host_only = 1;
  while (line.start < line.end) {
    read_attribute(draft, read_pair(&line));
  }
  if (!cookie->path) {
    cookie->path = default_path(url);
  }
  cookie->name = span_copy(name);
  cookie->value = span_copy(trim_spaces(first.value));
  if (draft->is_refused || !cookie->name || !cookie->value || !cookie->path) {
    return 0;
  }
  return keeps_promise_of_name(draft);
}

Cookie *cookie_parse(const char *text, const char *url, long long now, int *is_expired) {
  char sender[URL_HOST_SIZE] = {0};
  Span line;
  if (!cookie_host(url, sender) || !read_line(text, &line)) {
    return 0;
  }
  Cookie *cookie = ihu_alloc(sizeof *cookie);
  if (!cookie) {
    return 0;
  }
  Draft draft = {.cookie = cookie, .sender = sender, .now = now};
  if (!read_cookie(&draft, url, line)) {
    cookie_free(cookie);
    return 0;
  }
  *is_expired = draft.is_expired;
  return cookie;
}
