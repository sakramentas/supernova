/* SPDX-License-Identifier: MIT */
#include "host/app/files.h"
#include "host/host.h"
#include "host/util/string_builder.h"
#include "host/util/wide_strings.h"

enum { NAME_SIZE = 200, PATH_SIZE = 500 };

static void *read_data_file(const char *name, unsigned *size) {
  wchar_t file[NAME_SIZE];
  wide_path(file, L"", name, NAME_SIZE);
  int length = host_read_data(file, 0, 0);
  if (length < 0) {
    return 0;
  }
  char *bytes = ihu_alloc((DWORD)length + 1);
  if (!bytes || host_read_data(file, bytes, (unsigned)length) != length) {
    ihu_free(bytes);
    return 0;
  }
  *size = (unsigned)length;
  return bytes;
}

static void *read_program_file(const char *name, unsigned *size) {
  wchar_t path[PATH_SIZE];
  DWORD length = 0;
  wide_path(path, host_program_dir(), name, PATH_SIZE);
  void *bytes = ihu_read_file(path, &length);
  *size = length;
  return bytes;
}

void *files_read(const char *name, unsigned *size) {
  void *bytes = read_data_file(name, size);
  return bytes ? bytes : read_program_file(name, size);
}

void *files_read_page(const char *name, unsigned *size) {
  char path[NAME_SIZE];
  StringBuilder text = string_builder(path, sizeof path);
  append(&text, "web/");
  append(&text, name);
  return files_read(path, size);
}

int files_write(const char *name, const void *data, unsigned size) {
  wchar_t file[NAME_SIZE];
  wide_path(file, L"", name, NAME_SIZE);
  return host_write_data(file, data, size);
}
