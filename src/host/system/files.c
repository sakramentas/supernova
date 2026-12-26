/* SPDX-License-Identifier: MIT
 *
 * See files.h. Based on host.cpp of AYastrebov's sensus-apps (MIT).
 */
#include "host/system/files.h"

#include "host/host.h"

enum { FOLDER_CAPACITY = 260 };

static wchar_t program_folder[FOLDER_CAPACITY]; /* \HDD3\Qt\0x000000E3\app\ */
static wchar_t base_folder[FOLDER_CAPACITY];    /* \HDD3\Qt\0x000000E3\ */

/* The length of what is left of a path when all behind its last \ is cut off. */
static int folder_length(const wchar_t *path, int length) {
  while (length > 0 && path[length - 1] != L'\\') {
    length--;
  }
  return length;
}

void files_init(void) {
  wchar_t path[PATH_CAPACITY];
  int length = (int)GetModuleFileNameW(0, program_folder, FOLDER_CAPACITY);
  length = folder_length(program_folder, length);
  program_folder[length] = 0;
  int base_length = folder_length(program_folder, length - 1);
  for (int i = 0; i < base_length; i++) {
    base_folder[i] = program_folder[i];
  }
  wsprintfW(path, L"%sdata", base_folder);
  CreateDirectoryW(path, 0);
}

void files_data_path(wchar_t path[PATH_CAPACITY], const wchar_t *name) {
  wsprintfW(path, L"%sdata\\%s", base_folder, name);
}

void files_copy(const wchar_t *from, const wchar_t *to) {
  /* On the stack, because host_abort copies the log and may be called on any thread. */
  BYTE buffer[2048];
  DWORD bytes = 0;
  DWORD written = 0;
  HANDLE source = CreateFileW(from, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
  if (source == INVALID_HANDLE_VALUE) {
    return;
  }
  HANDLE target = CreateFileW(to, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
  if (target != INVALID_HANDLE_VALUE) {
    while (ReadFile(source, buffer, sizeof buffer, &bytes, 0) && bytes) {
      WriteFile(target, buffer, bytes, &written, 0);
    }
    CloseHandle(target);
  }
  CloseHandle(source);
}

DWORD files_size(const wchar_t *path) {
  HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
  if (file == INVALID_HANDLE_VALUE) {
    return 0;
  }
  DWORD size = GetFileSize(file, 0);
  CloseHandle(file);
  return size;
}

const wchar_t *host_program_dir(void) {
  return program_folder;
}

static unsigned hex_digit(wchar_t c) {
  return c <= L'9' ? c - L'0' : (c | 0x20) - L'a' + 10;
}

unsigned host_package_id(void) {
  for (const wchar_t *c = program_folder; *c; c++) {
    if (c[0] != L'\\' || c[1] != L'0' || c[2] != L'x') {
      continue;
    }
    unsigned id = 0;
    for (c += 3; *c && *c != L'\\'; c++) {
      id = id * 16 + hex_digit(*c);
    }
    return id;
  }
  return 0;
}

static HANDLE open_data_file(const wchar_t *name, DWORD access, DWORD disposition) {
  wchar_t path[PATH_CAPACITY];
  files_data_path(path, name);
  return CreateFileW(path, access, 0, 0, disposition, FILE_ATTRIBUTE_NORMAL, 0);
}

int host_write_data(const wchar_t *name, const void *bytes, unsigned size) {
  DWORD written = 0;
  HANDLE file = open_data_file(name, GENERIC_WRITE, CREATE_ALWAYS);
  if (file == INVALID_HANDLE_VALUE) {
    ihu_log(L"[host] %s not written: error %u", name, GetLastError());
    return 0;
  }
  int complete = WriteFile(file, bytes, size, &written, 0) && written == size;
  int flushed = FlushFileBuffers(file);
  CloseHandle(file);
  return complete && flushed;
}

int host_read_data(const wchar_t *name, void *bytes, unsigned size) {
  DWORD read = 0;
  HANDLE file = open_data_file(name, GENERIC_READ, OPEN_EXISTING);
  if (file == INVALID_HANDLE_VALUE) {
    return -1;
  }
  int file_size = (int)GetFileSize(file, 0);
  if (size && !ReadFile(file, bytes, size, &read, 0)) {
    file_size = -1;
  }
  CloseHandle(file);
  return file_size;
}
