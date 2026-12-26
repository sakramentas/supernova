/* SPDX-License-Identifier: MIT */
#include "host/util/wide_strings.h"

/* Reads one character that begins with a byte from 0xC0 up and moves *at behind it. */
static unsigned read_long_character(const unsigned char **at) {
  unsigned first = *(*at)++;
  int more = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : 1;
  unsigned character = first & (0x3Fu >> more);
  while (more && (**at & 0xC0) == 0x80) {
    character = character << 6 | (*(*at)++ & 0x3F);
    more--;
  }
  return character;
}

unsigned wide_from_utf8(wchar_t *to, const char *utf8, unsigned capacity) {
  const unsigned char *at = (const unsigned char *)utf8;
  unsigned length = 0;
  while (*at >= ' ' && length < capacity - 1) {
    unsigned character = *at >= 0xC0 ? read_long_character(&at) : *at++;
    to[length++] = (wchar_t)(character > 0xFFFF ? '?' : character);
  }
  to[length] = 0;
  return length;
}

void wide_path(wchar_t *to, const wchar_t *folder, const char *name, unsigned capacity) {
  unsigned length = 0;
  for (; *folder && length < capacity - 1; folder++) {
    to[length++] = *folder;
  }
  for (; *name && length < capacity - 1; name++) {
    to[length++] = *name == '/' ? L'\\' : (unsigned char)*name;
  }
  to[length] = 0;
}
