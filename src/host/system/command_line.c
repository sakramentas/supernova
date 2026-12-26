/* SPDX-License-Identifier: MIT
 *
 * See command_line.h. Based on host.cpp of AYastrebov's sensus-apps (MIT).
 *
 * QtArbiter, the unit's program that starts apps, passes the ID of this run and the package ID.
 * Qt reads them to register the process with the unit, so they must reach it. Windows CE leaves
 * the program's own name out of the command line; it is put back in front.
 */
#include "host/system/command_line.h"

#include <ihu/ihu.h>

static const char PROGRAM_NAME[] = "web.exe";

enum { TEXT_CAPACITY = 1200, TEXT_MAX = TEXT_CAPACITY - 10 };

static int is_space(wchar_t c) {
  return c == L' ' || c == L'\t';
}

int command_line_split(char ***argv) {
  static char *arguments[ARGUMENTS_MAX + 1];
  static char text[TEXT_CAPACITY];
  int count = 0;
  int used = sizeof PROGRAM_NAME;
  int quoted = 0;
  memcpy(text, PROGRAM_NAME, sizeof PROGRAM_NAME);
  arguments[count++] = text;

  const wchar_t *c = ihu_cmdline;
  while (c && *c && count < ARGUMENTS_MAX && used < TEXT_MAX) {
    if (is_space(*c)) {
      c++;
      continue;
    }
    arguments[count++] = text + used;
    while (*c && used < TEXT_MAX && (quoted || !is_space(*c))) {
      if (*c == L'"') {
        quoted = !quoted;
      } else {
        text[used++] = *c < 128 ? (char)*c : '?';
      }
      c++;
    }
    text[used++] = 0;
  }
  arguments[count] = 0;
  *argv = arguments;
  return count;
}
