/* SPDX-License-Identifier: MIT */
#include "host/http/response.h"
#include "host/util/strings.h"

enum { LARGEST_CHUNK = 16 << 20 }; /* also the most that a whole answer may have */

static int parse_status(const char *head) {
  static const char example[] = "HTTP/1.1 200";
  if (!str_starts_with(head, "HTTP/1.") || str_len(head) < (int)sizeof example - 1) {
    return 0;
  }
  return parse_int(head + sizeof "HTTP/1.1");
}

HttpHead http_parse_head(const char *head, int is_head_request) {
  HttpHead parsed = {.status = parse_status(head), .content_length = -1};
  const char *encoding = header_value(head, "transfer-encoding");
  const char *length = header_value(head, "content-length");
  const char *connection = header_value(head, "connection");
  if (is_head_request || parsed.status == 204 || parsed.status == 304) {
    parsed.content_length = 0;
  } else {
    parsed.chunked = encoding && ascii_lower(*encoding) == 'c';
    if (length) {
      parsed.content_length = parse_int64(length);
    }
  }
  int closes = connection && ascii_lower(*connection) == 'c'; /* "close", not "keep-alive" */
  int has_an_end = parsed.chunked || parsed.content_length >= 0;
  parsed.keeps_connection = str_starts_with(head, "HTTP/1.1") && !closes && has_an_end;
  return parsed;
}

static int is_media_type(const char *content_type) {
  char type[40];
  int length = 0;
  while (length < (int)sizeof type - 1 && content_type[length] && content_type[length] != '\r' &&
         content_type[length] != ';') {
    type[length] = (char)ascii_lower(content_type[length]);
    length++;
  }
  type[length] = 0;
  return str_starts_with(type, "video/") || str_starts_with(type, "audio/") ||
         str_eq(type, "application/vnd.apple.mpegurl") || str_eq(type, "application/x-mpegurl");
}

/* Looks for the empty line that ends the head. Returns 0 when it has not arrived yet. */
static int find_head(char *bytes, unsigned size, HttpProgress *progress) {
  unsigned at = progress->checked;
  while (at + 4 <= size && memcmp(bytes + at, "\r\n\r\n", 4)) {
    at++;
  }
  progress->checked = at;
  if (at + 4 > size) {
    return 0;
  }
  bytes[at + 2] = 0; /* the head is a text of its own for a moment */
  progress->head = http_parse_head(bytes, progress->is_head_request);
  const char *type = header_value(bytes, "content-type");
  progress->is_media =
      progress->stops_at_media && progress->head.status == 200 && type && is_media_type(type);
  bytes[at + 2] = '\r';
  progress->head_size = (int)at + 4;
  progress->checked = at + 4;
  return 1;
}

/* Reads the line before a chunk, which has its size as a hexadecimal number and may go on after a
 * semicolon. Moves *at behind the line. Returns the size, or -1 when the line is not complete. */
static int read_chunk_size(const char *bytes, unsigned size, unsigned *at) {
  unsigned i = *at;
  int chunk = 0;
  for (; i < size && hex_digit(bytes[i]) >= 0; i++) {
    if (chunk <= LARGEST_CHUNK) {
      chunk = chunk * 16 + hex_digit(bytes[i]);
    }
  }
  while (i < size && bytes[i] != '\n') {
    i++;
  }
  if (i >= size) {
    return -1;
  }
  *at = i + 1;
  return chunk;
}

/* After the last chunk may come more fields, as in the head, and then an empty line. */
static int has_empty_line(const char *bytes, unsigned size, unsigned line) {
  for (unsigned i = line; i + 1 < size; i++) {
    if (bytes[i - 1] == '\n' && bytes[i] == '\r' && bytes[i + 1] == '\n') {
      return 1;
    }
  }
  return 0;
}

static int has_all_chunks(const char *bytes, unsigned size, HttpProgress *progress) {
  for (;;) {
    unsigned at = progress->checked;
    int chunk = read_chunk_size(bytes, size, &at);
    if (chunk < 0) {
      return 0;
    }
    if (!chunk) {
      return has_empty_line(bytes, size, at);
    }
    unsigned next = at + (unsigned)chunk + 2; /* with the line break behind the chunk */
    if (chunk > LARGEST_CHUNK || next > size) {
      return 0;
    }
    progress->checked = next;
  }
}

int http_is_complete(char *bytes, unsigned size, void *progress_) {
  HttpProgress *progress = progress_;
  if (!progress->head_size && !find_head(bytes, size, progress)) {
    return 0;
  }
  if (progress->is_media) {
    return 1;
  }
  if (progress->head.chunked) {
    return has_all_chunks(bytes, size, progress);
  }
  return progress->head.content_length >= 0 &&
         size - (unsigned)progress->head_size >= progress->head.content_length;
}

unsigned http_join_chunks(char *body, unsigned size) {
  unsigned at = 0;
  unsigned joined = 0;
  while (at < size) {
    int chunk = read_chunk_size(body, size, &at);
    if (chunk <= 0 || (unsigned)chunk > size - at) {
      break;
    }
    memmove(body + joined, body + at, (size_t)chunk);
    joined += (unsigned)chunk;
    at += (unsigned)chunk + 2; /* the line break behind the chunk */
  }
  return joined;
}
