/* SPDX-License-Identifier: MIT */
#include "host/http/cookies.h"
#include "host/app/files.h"
#include "host/app/services.h"
#include "host/http/cookie.h"
#include "host/http/url.h"
#include "host/util/string_builder.h"

enum {
  MAX_COOKIES = 200,
  SAVE_DELAY_MS = 1500,
};

static const char COOKIE_FILE[] = "cookies.txt";

static Cookie *cookies; /* those with long paths first: that is the order in which they are sent */
static int cookie_count;
static int is_loaded;
static int is_changed; /* since the file was written */
static DWORD changed_at;

static long long now_ms(void) {
  long long ms;
  service_utc(&ms);
  return ms;
}

/* ---- The list ---- */

static void insert(Cookie *cookie) {
  int length = str_len(cookie->path);
  Cookie **at = &cookies;
  while (*at && str_len((*at)->path) >= length) {
    at = &(*at)->next;
  }
  cookie->next = *at;
  *at = cookie;
  cookie_count++;
}

/* Removes the cookie to which `at`, a place in the list, points. */
static void remove_at(Cookie **at) {
  Cookie *cookie = *at;
  *at = cookie->next;
  cookie_free(cookie);
  cookie_count--;
}

/* Removes the cookie that would expire first. Those without a date come last. */
static void remove_least_important(void) {
  Cookie **victim = &cookies;
  for (Cookie **at = &cookies; *at; at = &(*at)->next) {
    long long expires = (*at)->expires;
    if (expires && (!(*victim)->expires || expires < (*victim)->expires)) {
      victim = at;
    }
  }
  remove_at(victim);
}

/* Whether a page may use the cookies of a host. page 0: a person goes there. */
static int may_use_cookies(const char *page, const char *host) {
  char page_host[URL_HOST_SIZE];
  return !page || (cookie_host(page, page_host) &&
                   str_eq(cookie_owner_domain(host), cookie_owner_domain(page_host)));
}

/* ---- The file. One cookie per line, with tabs between:
 * expires, host, host_only, secure, http_only, path, name, value ---- */

enum { FIELDS = 8 };

/* Reads one line and moves *at behind it. Returns 0 if it does not have all fields. */
static int read_fields(const char **at, Span fields[FIELDS]) {
  const char *text = *at;
  int count = 0;
  int is_line_end = 0;
  while (count < FIELDS && !is_line_end) {
    fields[count].start = text;
    while (*text && *text != '\t' && *text != '\n') {
      text++;
    }
    fields[count++].end = text;
    is_line_end = *text != '\t';
    text += !is_line_end;
  }
  while (*text && *text != '\n') {
    text++;
  }
  *at = *text ? text + 1 : text;
  return count == FIELDS;
}

static Cookie *cookie_from_fields(const Span fields[FIELDS]) {
  Cookie *cookie = ihu_alloc(sizeof *cookie);
  if (!cookie) {
    return 0;
  }
  cookie->expires = parse_int64(fields[0].start);
  memcpy(cookie->host, fields[1].start, (size_t)span_length(fields[1]));
  cookie->host_only = *fields[2].start == '1';
  cookie->secure = *fields[3].start == '1';
  cookie->http_only = *fields[4].start == '1';
  cookie->path = span_copy(fields[5]);
  cookie->name = span_copy(fields[6]);
  cookie->value = span_copy(fields[7]);
  if (!cookie->path || !cookie->name || !cookie->value) {
    cookie_free(cookie);
    return 0;
  }
  return cookie;
}

static void load_once(void) {
  if (is_loaded) {
    return;
  }
  is_loaded = 1;
  unsigned size = 0;
  char *file = files_read(COOKIE_FILE, &size);
  if (!file) {
    return;
  }
  long long now = now_ms();
  const char *at = file;
  while (*at && cookie_count < MAX_COOKIES) {
    Span fields[FIELDS];
    if (!read_fields(&at, fields) || span_length(fields[1]) >= URL_HOST_SIZE ||
        parse_int64(fields[0].start) <= now) {
      continue;
    }
    Cookie *cookie = cookie_from_fields(fields);
    if (cookie) {
      insert(cookie);
    }
  }
  ihu_free(file);
}

static void append_cookie_line(StringBuilder *text, const Cookie *cookie) {
  append_int(text, cookie->expires);
  append(text, "\t");
  append(text, cookie->host);
  append(text, cookie->host_only ? "\t1" : "\t0");
  append(text, cookie->secure ? "\t1" : "\t0");
  append(text, cookie->http_only ? "\t1\t" : "\t0\t");
  append(text, cookie->path);
  append(text, "\t");
  append(text, cookie->name);
  append(text, "\t");
  append(text, cookie->value);
  append(text, "\n");
}

static unsigned longest_cookie_line(const Cookie *cookie) {
  int texts = str_len(cookie->host) + str_len(cookie->path) + str_len(cookie->name) +
              str_len(cookie->value);
  return (unsigned)texts + INT64_DIGITS + 2 * FIELDS;
}

void cookies_save(int at_once) {
  if (!is_changed || (!at_once && GetTickCount() - changed_at < SAVE_DELAY_MS)) {
    return;
  }
  unsigned room = 1;
  for (const Cookie *cookie = cookies; cookie; cookie = cookie->next) {
    room += longest_cookie_line(cookie);
  }
  char *buffer = ihu_alloc(room);
  if (!buffer) {
    return;
  }
  StringBuilder text = string_builder(buffer, room);
  long long now = now_ms();
  for (const Cookie *cookie = cookies; cookie; cookie = cookie->next) {
    if (cookie->expires > now) {
      append_cookie_line(&text, cookie);
    }
  }
  if (files_write(COOKIE_FILE, buffer, text.length)) {
    is_changed = 0;
  }
  changed_at = GetTickCount(); /* if the disk is full, the next try comes after the usual delay */
  ihu_free(buffer);
}

/* ---- Taking cookies in and giving them out ---- */

static int is_same_cookie(const Cookie *a, const Cookie *b) {
  return str_eq(a->name, b->name) && str_eq(a->host, b->host) && str_eq(a->path, b->path);
}

static Cookie **find_same(const Cookie *cookie) {
  Cookie **at = &cookies;
  while (*at && !is_same_cookie(*at, cookie)) {
    at = &(*at)->next;
  }
  return at;
}

void cookies_store(const char *url, const char *page, const char *line, int from_script) {
  char host[URL_HOST_SIZE];
  int is_expired = 0;
  load_once();
  if (!cookie_host(url, host) || !may_use_cookies(page, host)) {
    return;
  }
  Cookie *cookie = cookie_parse(line, url, now_ms(), &is_expired);
  if (!cookie) {
    return;
  }
  Cookie **old = find_same(cookie);
  int is_hidden = cookie->http_only || (*old && (*old)->http_only);
  if (from_script && is_hidden) {
    cookie_free(cookie);
    return;
  }
  if (*old) {
    remove_at(old);
  }
  is_changed = 1;
  changed_at = GetTickCount();
  if (is_expired) { /* this is how a site deletes a cookie */
    cookie_free(cookie);
    return;
  }
  while (cookie_count >= MAX_COOKIES) {
    remove_least_important();
  }
  insert(cookie);
}

/* Whether the path of an address lies in the folder of a cookie. */
static int path_matches(const char *path, const char *cookie_path) {
  if (str_eq(cookie_path, "/")) {
    return 1;
  }
  if (!str_starts_with(path, cookie_path)) {
    return 0;
  }
  int length = str_len(cookie_path);
  char next = path[length];
  return cookie_path[length - 1] == '/' || !next || next == '/' || next == '?' || next == '#';
}

static int is_wanted(const Cookie *cookie, const char *host, const char *path, long long now,
                     int for_script) {
  if (cookie->expires && cookie->expires <= now) {
    return 0;
  }
  if (for_script && cookie->http_only) {
    return 0;
  }
  int host_matches =
      cookie->host_only ? str_eq(host, cookie->host) : cookie_is_in_domain(host, cookie->host);
  return host_matches && path_matches(path, cookie->path);
}

char *cookies_header(const char *url, const char *page, int for_script) {
  char host[URL_HOST_SIZE];
  load_once();
  if (!cookies || !cookie_host(url, host) || !may_use_cookies(page, host)) {
    return 0;
  }
  const char *path = url_path(url);
  long long now = now_ms();
  unsigned room = 0;
  for (const Cookie *cookie = cookies; cookie; cookie = cookie->next) {
    if (is_wanted(cookie, host, path, now, for_script)) {
      room += (unsigned)(str_len(cookie->name) + str_len(cookie->value)) + sizeof "; =";
    }
  }
  char *buffer = room ? ihu_alloc(room) : 0;
  if (!buffer) {
    return 0;
  }
  StringBuilder text = string_builder(buffer, room);
  for (const Cookie *cookie = cookies; cookie; cookie = cookie->next) {
    if (is_wanted(cookie, host, path, now, for_script)) {
      append(&text, text.length ? "; " : "");
      append(&text, cookie->name);
      append(&text, "=");
      append(&text, cookie->value);
    }
  }
  return buffer;
}

void cookies_clear(void) {
  load_once();
  while (cookies) {
    remove_at(&cookies);
  }
  is_changed = 1;
  cookies_save(1);
}
