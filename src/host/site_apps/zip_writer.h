/* SPDX-License-Identifier: MIT
 *
 * Writes a ZIP archive whose files are not compressed. The unit's installer has been seen to take
 * this kind, and packing costs no time.
 */
#pragma once

#include <ihu/ihu.h>

enum { ZIP_LIST_SIZE = 8192 };

typedef struct ZipWriter {
  HANDLE file;
  unsigned size; /* of the archive so far, without the present file */
  int files;
  unsigned short date; /* of all files, as ZIP and MS-DOS write it */
  int has_failed;      /* something could not be written; everything after that is ignored */
  DWORD error;         /* GetLastError() of that moment */

  /* The present file. */
  const char *name;
  unsigned file_size;
  unsigned checksum;

  /* The list of all files, which comes at the end of the archive. */
  unsigned list_size;
  BYTE list[ZIP_LIST_SIZE];
} ZipWriter;

unsigned short zip_date(int year, int month, int day);

/* Creates the archive. `zip` is for the caller to provide; it is large, so not on the stack.
 * Returns 0 if that is not possible. */
int zip_open(ZipWriter *zip, const wchar_t *path, unsigned short date);

/* Adds a file: zip_begin_file once, zip_write as often as needed, zip_end_file once. The name must
 * stay valid until then; folders in it are separated by '/'. */
void zip_begin_file(ZipWriter *zip, const char *name);
void zip_write(ZipWriter *zip, const void *bytes, unsigned size);
void zip_end_file(ZipWriter *zip);

/* Writes the list, makes sure that everything is on the disk, and closes the archive. Returns 1 if
 * the archive is complete. */
int zip_close(ZipWriter *zip);
