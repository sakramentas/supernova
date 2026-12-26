/* SPDX-License-Identifier: MIT
 *
 * Where the app's files are on the unit. host.h has the functions that the app uses, among them
 * host_read_data and host_write_data; they are implemented here too.
 *
 * An app has a folder of its own, such as \HDD3\Qt\0x000000E3, with two folders in it:
 *   app   what the package contained. An update replaces it.
 *   data  what the app has written. An update keeps it.
 */
#pragma once

#include <ihu/ihu.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Room for any path that this program builds. */
enum { PATH_CAPACITY = 320 };

/* Finds out where the program is and makes the data folder. Call it before anything else. */
void files_init(void);

/* Writes the full path of a file in the data folder to path. */
void files_data_path(wchar_t path[PATH_CAPACITY], const wchar_t *name);

/* Copies a file and replaces the old one. Does nothing if `from` cannot be read. */
void files_copy(const wchar_t *from, const wchar_t *to);

/* The size in bytes, 0 if there is no such file. */
DWORD files_size(const wchar_t *path);

#ifdef __cplusplus
}
#endif
