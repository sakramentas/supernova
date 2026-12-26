/* SPDX-License-Identifier: MIT */
#include "host/video/first_try.h"
#include "host/host.h"

/* What a note says. The files are on units already, so this must not change. */
static const char UNDECIDED = '0';
static const char BEGUN = '1';
static const char PASSED = '2';

static int write_note(const wchar_t *note, char state) {
  return host_write_data(note, &state, 1);
}

FirstTry first_try_begin(const wchar_t *note) {
  char state = 0;
  int size = host_read_data(note, &state, 1);
  if (size > 0 && state == PASSED) {
    return TRY_IS_SAFE;
  }
  if (size > 0 && state != UNDECIDED) {
    ihu_log(L"[video] %s: did not go well before", note);
    return TRY_NOT_ALLOWED;
  }
  return write_note(note, BEGUN) ? TRY_IS_FIRST : TRY_NOT_ALLOWED;
}

void first_try_passed(const wchar_t *note) {
  write_note(note, PASSED);
}

void first_try_undecided(const wchar_t *note) {
  write_note(note, UNDECIDED);
}
