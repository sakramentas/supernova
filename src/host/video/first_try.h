/* SPDX-License-Identifier: MIT
 *
 * Care with things that nobody has seen working in a car yet.
 *
 * Before such a thing is tried for the first time, a note in the app's data folder says so. If the
 * program crashes with it, the note is still there at the next start, and the thing is not tried
 * again. The note is a file with one character.
 */
#pragma once

#include <ihu/ihu.h>

typedef enum FirstTry {
  TRY_NOT_ALLOWED = 0, /* it went wrong before, or the note cannot be written */
  TRY_IS_FIRST = 1,    /* the note has been written: call first_try_passed or first_try_undecided */
  TRY_IS_SAFE = 2,     /* it has gone well before */
} FirstTry;

/* Any thread. `note` is the name of the file. */
FirstTry first_try_begin(const wchar_t *note);

/* It has gone well. From now on it is safe. */
void first_try_passed(const wchar_t *note);

/* The program is closed too early to know. The next try is a first one again. */
void first_try_undecided(const wchar_t *note);
