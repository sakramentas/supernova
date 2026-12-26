/* SPDX-License-Identifier: MIT
 *
 * The files of the app. Some came with the program; what the browser saves lies in the app's data
 * folder, which the unit keeps when it installs a new version. Names are ASCII with '/' between
 * folders, 199 characters at most. Any thread may call these functions.
 */
#pragma once

/* The addresses of the pages that came with the app. */
#define LOCAL_PAGES "app://local/"

/* Reads a file from the data folder or, if there is none, one that came with the program. The
 * memory has a zero byte behind the file; the caller releases it with ihu_free. Returns 0 when
 * there is no such file. */
void *files_read(const char *name, unsigned *size);

/* The same for a page or its parts. The name is what follows LOCAL_PAGES. */
void *files_read_page(const char *name, unsigned *size);

/* Writes a file to the data folder. Returns 1 if all of it was written. */
int files_write(const char *name, const void *data, unsigned size);
