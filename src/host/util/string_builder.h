/* SPDX-License-Identifier: MIT
 *
 * Puts a text together in a buffer of a fixed size. What does not fit is left out, and there is
 * always a zero byte at the end.
 */
#pragma once

#include "host/util/strings.h"

typedef struct StringBuilder {
  char *text;
  unsigned length;
  unsigned capacity; /* bytes of the buffer, with the zero byte */
} StringBuilder;

/* The buffer belongs to the caller. */
static inline StringBuilder string_builder(char *buffer, unsigned capacity) {
  buffer[0] = 0;
  return (StringBuilder){.text = buffer, .length = 0, .capacity = capacity};
}

static inline void append_bytes(StringBuilder *b, const void *bytes, unsigned size) {
  unsigned room = b->capacity - 1 - b->length;
  if (size > room) {
    size = room;
  }
  memcpy(b->text + b->length, bytes, size);
  b->length += size;
  b->text[b->length] = 0;
}

static inline void append(StringBuilder *b, const char *text) {
  append_bytes(b, text, (unsigned)str_len(text));
}

static inline void append_char(StringBuilder *b, char c) {
  append_bytes(b, &c, 1);
}

static inline void append_int(StringBuilder *b, long long value) {
  char digits[INT64_DIGITS];
  append_bytes(b, digits, (unsigned)format_int64(digits, value));
}

/* 0x and eight digits, as addresses are written. */
static inline void append_hex(StringBuilder *b, unsigned value) {
  append(b, "0x");
  for (int shift = 28; shift >= 0; shift -= 4) {
    append_char(b, "0123456789abcdef"[value >> shift & 15]);
  }
}
