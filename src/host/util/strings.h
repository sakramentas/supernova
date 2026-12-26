/* SPDX-License-Identifier: MIT
 *
 * Text helpers. The program is built without a C library, so the few functions that it needs are
 * here. They work on bytes; UTF-8 passes through unchanged. UTF-16, which Windows CE wants, is in
 * wide_strings.h.
 */
#pragma once

#include <ihu/ihu.h>

static inline int str_len(const char *s) {
  int length = 0;
  while (s[length]) {
    length++;
  }
  return length;
}

/* A copy of the first `length` bytes with a zero byte behind them. The caller releases it with
 * ihu_free. Returns 0 when there is no memory. */
static inline char *str_dup_n(const char *s, int length) {
  char *copy = ihu_alloc((DWORD)length + 1);
  if (copy) {
    memcpy(copy, s, (size_t)length);
  }
  return copy;
}

static inline char *str_dup(const char *s) {
  return str_dup_n(s, str_len(s));
}

static inline int str_eq(const char *a, const char *b) {
  while (*a && *a == *b) {
    a++;
    b++;
  }
  return *a == *b;
}

static inline int str_starts_with(const char *s, const char *prefix) {
  while (*prefix) {
    if (*s++ != *prefix++) {
      return 0;
    }
  }
  return 1;
}

static inline int ascii_lower(int c) {
  return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
}

static inline int is_digit(int c) {
  return c >= '0' && c <= '9';
}

static inline int is_letter(int c) {
  int lower = ascii_lower(c);
  return lower >= 'a' && lower <= 'z';
}

/* The value of a hexadecimal digit, or -1. */
static inline int hex_digit(int c) {
  c = ascii_lower(c);
  if (is_digit(c)) {
    return c - '0';
  }
  return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

/* The digits at the beginning of the text. No digits: 0. Too many: the largest number. */
static inline long long parse_int64(const char *s) {
  const long long largest = 0x7FFFFFFFFFFFFFFFLL;
  long long value = 0;
  for (; is_digit(*s); s++) {
    if (value > (largest - 9) / 10) {
      return largest;
    }
    value = value * 10 + (*s - '0');
  }
  return value;
}

static inline int parse_int(const char *s) {
  long long value = parse_int64(s);
  return value > 0x7FFFFFFF ? 0x7FFFFFFF : (int)value;
}

/* The longest text that format_int64 writes. */
enum { INT64_DIGITS = 20 };

/* Writes the number without a zero byte behind it. Returns the length. */
static inline int format_int64(char *to, long long value) {
  char reversed[INT64_DIGITS];
  unsigned long long rest =
      value < 0 ? 0ULL - (unsigned long long)value : (unsigned long long)value;
  int digits = 0;
  int length = 0;
  do {
    reversed[digits++] = (char)('0' + rest % 10);
    rest /= 10;
  } while (rest);
  if (value < 0) {
    to[length++] = '-';
  }
  while (digits) {
    to[length++] = reversed[--digits];
  }
  return length;
}

/* Whether the text begins with `lower_prefix`, which is written in lower case, in any mixture of
 * capital and small letters. */
static inline int str_starts_with_any_case(const char *s, const char *lower_prefix) {
  for (; *lower_prefix; s++, lower_prefix++) {
    if (ascii_lower(*s) != *lower_prefix) {
      return 0;
    }
  }
  return 1;
}

/* The value of a field in the head of an HTTP answer, or 0. `head` begins with the status line,
 * `lower_name` is in lower case. The value ends at the next \r or zero byte. */
static inline const char *header_value(const char *head, const char *lower_name) {
  for (; *head; head++) {
    if (*head != '\n' || !str_starts_with_any_case(head + 1, lower_name)) {
      continue;
    }
    const char *value = head + 1 + str_len(lower_name);
    if (*value != ':') {
      continue;
    }
    value++;
    while (*value == ' ') {
      value++;
    }
    return value;
  }
  return 0;
}
