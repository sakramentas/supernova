/* SPDX-License-Identifier: MIT
 *
 * A head unit for the tests: its drives are folders on this computer, and its clock and its disk
 * do what a test wants.
 */
#pragma once

/* The folder in which the drives are. It must be empty. */
void fake_unit_start(const char *folder);

/* Sets the clock, in ms since 1970. */
void fake_unit_set_clock(long long ms);
void fake_unit_advance_clock(long long ms);

/* Writes to files fail after this many bytes. -1: never. */
void fake_unit_limit_disk(long long bytes);

/* Writes a file with everything in its path. The path is one of the unit, such as
 * "\\HDD3\\Qt\\0x000000E3\\app\\name.txt". */
void fake_unit_put(const char *path, const void *bytes, unsigned size);

/* Reads a file with a zero byte behind it, or returns 0. The caller frees it. */
char *fake_unit_get(const char *path, unsigned *size);

int fake_unit_has(const char *path);
