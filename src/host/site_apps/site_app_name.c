/* SPDX-License-Identifier: MIT */
#include "host/site_apps/site_app_name.h"

enum { LONGEST_NAME = 40 };

/* Whether this byte goes on with a character that began before it. */
static int continues_character(char c) {
  return ((unsigned char)c & 0xC0) == 0x80;
}

int site_app_clean_name(char to[SITE_APP_NAME_SIZE], const char *name) {
  int length = 0;
  while (name && name[length] && length < LONGEST_NAME) {
    char c = name[length];
    int is_allowed = (unsigned char)c >= ' ' && c != '"';
    to[length++] = is_allowed ? c : ' ';
  }
  int is_cut_in_character = length && continues_character(name[length]);
  if (is_cut_in_character) {
    while (length && continues_character(to[length - 1])) {
      length--;
    }
    if (length) {
      length--; /* the byte with which the character began */
    }
  }
  to[length] = 0;
  return length;
}
