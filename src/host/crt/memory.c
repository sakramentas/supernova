/* SPDX-License-Identifier: MIT
 *
 * The memory functions that clang and BearSSL call. The host has no C library. The engine and the
 * player do not use these; they bring their own.
 */
#include <stddef.h>

/* May point to memory of any type */
typedef unsigned __attribute__((may_alias)) Word;

/* Tells the compiler that memory has been touched. Without it, it would recognise the loop and
 * replace it by a call to the very function that it stands in. */
#define KEEP_LOOP() __asm__("" ::: "memory")

/* Four words at a time where both sides can be aligned: whole pictures go through here. */
void *memcpy(void *to, const void *from, size_t bytes) {
  unsigned char *target = to;
  const unsigned char *source = from;
  int can_align = (((size_t)target ^ (size_t)source) & 3) == 0;
  if (can_align) {
    while (bytes && (size_t)target & 3) {
      *target++ = *source++;
      bytes--;
    }
    while (bytes >= 16) {
      const Word *in = (const Word *)source;
      Word *out = (Word *)target;
      unsigned a = in[0];
      unsigned b = in[1];
      unsigned c = in[2];
      unsigned d = in[3];
      out[0] = a;
      out[1] = b;
      out[2] = c;
      out[3] = d;
      source += 16;
      target += 16;
      bytes -= 16;
    }
  }
  while (bytes--) {
    *target++ = *source++;
  }
  return to;
}

void *memmove(void *to, const void *from, size_t bytes) {
  unsigned char *target = to;
  const unsigned char *source = from;
  if (target <= source || target >= source + bytes) {
    return memcpy(to, from, bytes); /* it goes upwards, so this is safe */
  }
  while (bytes--) {
    target[bytes] = source[bytes];
  }
  return to;
}

void *memset(void *to, int value, size_t bytes) {
  unsigned char *target = to;
  while (bytes--) {
    *target++ = (unsigned char)value;
    KEEP_LOOP();
  }
  return to;
}

int memcmp(const void *a, const void *b, size_t bytes) {
  const unsigned char *x = a;
  const unsigned char *y = b;
  for (size_t i = 0; i < bytes; i++) {
    if (x[i] != y[i]) {
      return x[i] - y[i];
    }
  }
  return 0;
}

size_t strlen(const char *text) {
  size_t length = 0;
  while (text[length]) {
    length++;
    KEEP_LOOP();
  }
  return length;
}
