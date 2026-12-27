/* SPDX-License-Identifier: MIT */
#include "fake_unit.h"
#include "host/host.h"
#include "host/net/net.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

enum { PATH_SIZE = 600, ERROR_FILE_NOT_FOUND = 2, ERROR_DISK_FULL = 112 };

static char drives[200];
static long long clock_ms;
static long long disk_room = -1;
static DWORD last_error;

void fake_unit_start(const char *folder) {
  snprintf(drives, sizeof drives, "%s", folder);
}

void fake_unit_set_clock(long long ms) {
  clock_ms = ms;
}

void fake_unit_advance_clock(long long ms) {
  clock_ms += ms;
}

void fake_unit_limit_disk(long long bytes) {
  disk_room = bytes;
}

/* ---- Text ---- */

size_t ihu_wcslen(const wchar_t *text) {
  size_t length = 0;
  while (text[length]) {
    length++;
  }
  return length;
}

/* The few formats that the host uses: %s, %d, %u, %x, %X, with 0 and a width. */
static int format_wide(wchar_t *to, const wchar_t *format, va_list values) {
  int length = 0;
  for (; *format; format++) {
    if (*format != '%') {
      to[length++] = *format;
      continue;
    }
    char number_format[16] = "%";
    int size = 1;
    while (*++format == '0' || (*format >= '1' && *format <= '9')) {
      number_format[size++] = (char)*format;
    }
    if (*format == 's') {
      const wchar_t *text = va_arg(values, const wchar_t *);
      while (*text) {
        to[length++] = *text++;
      }
      continue;
    }
    number_format[size] = (char)*format;
    char number[24];
    snprintf(number, sizeof number, number_format, va_arg(values, unsigned));
    for (const char *digit = number; *digit; digit++) {
      to[length++] = (unsigned char)*digit;
    }
  }
  to[length] = 0;
  return length;
}

int wsprintfW(wchar_t *to, LPCWSTR format, ...) {
  va_list values;
  va_start(values, format);
  int length = format_wide(to, format, values);
  va_end(values);
  return length;
}

/* TEST_LOG=1 shows what the host would write to its log. */
void ihu_log(LPCWSTR format, ...) {
  if (!getenv("TEST_LOG")) {
    return;
  }
  wchar_t line[1000];
  va_list values;
  va_start(values, format);
  format_wide(line, format, values);
  va_end(values);
  for (const wchar_t *c = line; *c; c++) {
    putchar(*c < 0x80 ? *c : '?');
  }
  putchar('\n');
}

/* ---- Files ---- */

/* Turns \HDD3\x into DRIVES/HDD3/x. */
static void local_path(char to[PATH_SIZE], const char *path) {
  int length = snprintf(to, PATH_SIZE, "%s", drives);
  for (; *path && length < PATH_SIZE - 1; path++) {
    to[length++] = *path == '\\' ? '/' : *path;
  }
  to[length] = 0;
}

static void local_path_wide(char to[PATH_SIZE], const wchar_t *path) {
  char narrow[PATH_SIZE];
  int length = 0;
  for (; path[length] && length < PATH_SIZE - 1; length++) {
    narrow[length] = (char)path[length];
  }
  narrow[length] = 0;
  local_path(to, narrow);
}

static char *read_local(const char *path, unsigned *size) {
  FILE *file = fopen(path, "rb");
  struct stat info;
  if (!file || fstat(fileno(file), &info) || S_ISDIR(info.st_mode)) {
    if (file) {
      fclose(file);
    }
    return 0;
  }
  char *bytes = calloc(1, (size_t)info.st_size + 2);
  *size = (unsigned)fread(bytes, 1, (size_t)info.st_size, file);
  fclose(file);
  return bytes;
}

void fake_unit_put(const char *path, const void *bytes, unsigned size) {
  char local[PATH_SIZE];
  local_path(local, path);
  for (char *at = local + strlen(drives) + 1; *at; at++) {
    if (*at == '/') {
      *at = 0;
      mkdir(local, 0777);
      *at = '/';
    }
  }
  FILE *file = fopen(local, "wb");
  fwrite(bytes, 1, size, file);
  fclose(file);
}

char *fake_unit_get(const char *path, unsigned *size) {
  char local[PATH_SIZE];
  local_path(local, path);
  return read_local(local, size);
}

int fake_unit_has(const char *path) {
  char local[PATH_SIZE];
  local_path(local, path);
  return access(local, F_OK) == 0;
}

void *ihu_read_file(LPCWSTR path, DWORD *size) {
  char local[PATH_SIZE];
  local_path_wide(local, path);
  return read_local(local, size);
}

BOOL ihu_file_exists(LPCWSTR path) {
  char local[PATH_SIZE];
  local_path_wide(local, path);
  return access(local, F_OK) == 0;
}

HANDLE CreateFileW(LPCWSTR path, DWORD access_, DWORD share, void *security, DWORD creation,
                   DWORD attributes, HANDLE template_file) {
  (void)access_;
  (void)share;
  (void)security;
  (void)attributes;
  (void)template_file;
  char local[PATH_SIZE];
  local_path_wide(local, path);
  const char *mode = creation == CREATE_ALWAYS ? "w+b" : creation == OPEN_ALWAYS ? "a+b" : "rb";
  FILE *file = fopen(local, mode);
  last_error = file ? 0 : ERROR_FILE_NOT_FOUND;
  return file ? file : INVALID_HANDLE_VALUE;
}

BOOL ReadFile(HANDLE file, void *bytes, DWORD size, LPDWORD read, void *overlapped) {
  (void)overlapped;
  *read = (DWORD)fread(bytes, 1, size, file);
  return 1;
}

BOOL WriteFile(HANDLE file, const void *bytes, DWORD size, LPDWORD written, void *overlapped) {
  (void)overlapped;
  if (disk_room >= 0 && disk_room < size) {
    last_error = ERROR_DISK_FULL;
    *written = 0;
    return 0;
  }
  if (disk_room >= 0) {
    disk_room -= size;
  }
  *written = (DWORD)fwrite(bytes, 1, size, file);
  return 1;
}

DWORD SetFilePointer(HANDLE file, LONG distance, LONG *high, DWORD method) {
  (void)high;
  fseek(file, distance, method == FILE_END ? SEEK_END : SEEK_SET);
  return (DWORD)ftell(file);
}

DWORD GetFileSize(HANDLE file, LPDWORD high) {
  (void)high;
  struct stat info;
  fstat(fileno(file), &info);
  return (DWORD)info.st_size;
}

BOOL FlushFileBuffers(HANDLE file) {
  return fflush(file) == 0;
}

BOOL CloseHandle(HANDLE file) {
  return fclose(file) == 0;
}

BOOL DeleteFileW(LPCWSTR path) {
  char local[PATH_SIZE];
  local_path_wide(local, path);
  return unlink(local) == 0;
}

BOOL CreateDirectoryW(LPCWSTR path, void *security) {
  (void)security;
  char local[PATH_SIZE];
  local_path_wide(local, path);
  return mkdir(local, 0777) == 0;
}

static BOOL remove_directory(const wchar_t *path) {
  char local[PATH_SIZE];
  local_path_wide(local, path);
  return rmdir(local) == 0;
}

/* ---- Everything else ---- */

DWORD GetLastError(void) {
  return last_error;
}

void Sleep(DWORD ms) {
  clock_ms += ms;
}

DWORD GetTickCount(void) {
  return (DWORD)clock_ms;
}

int net_utc_clock(unsigned short *to) {
  time_t seconds = (time_t)(clock_ms / 1000);
  struct tm now;
  gmtime_r(&seconds, &now);
  to[0] = (unsigned short)(now.tm_year + 1900);
  to[1] = (unsigned short)(now.tm_mon + 1);
  to[2] = (unsigned short)now.tm_wday;
  to[3] = (unsigned short)now.tm_mday;
  to[4] = (unsigned short)now.tm_hour;
  to[5] = (unsigned short)now.tm_min;
  to[6] = (unsigned short)now.tm_sec;
  to[7] = (unsigned short)(clock_ms % 1000);
  return 1;
}

HANDLE LoadLibraryW(LPCWSTR name) {
  (void)name;
  return drives;
}

/* The one function that the tested code looks up at run time. */
void *GetProcAddressW(HANDLE library, LPCWSTR name) {
  static const wchar_t known[] = L"RemoveDirectoryW";
  (void)library;
  return memcmp(name, known, sizeof known) ? 0 : (void *)remove_directory;
}

#define APP_FOLDER L"\\HDD3\\Qt\\0x000000E3\\"

DWORD GetModuleFileNameW(HANDLE module, wchar_t *path, DWORD capacity) {
  (void)module;
  (void)capacity;
  return (DWORD)wsprintfW(path, APP_FOLDER L"app\\web.exe");
}

const wchar_t *host_program_dir(void) {
  return APP_FOLDER L"app\\";
}

unsigned host_package_id(void) {
  return 0xE3;
}

static void data_path(wchar_t to[PATH_SIZE], const wchar_t *name) {
  wsprintfW(to, APP_FOLDER L"data\\%s", name);
}

int host_read_data(const wchar_t *name, void *bytes, unsigned capacity) {
  wchar_t path[PATH_SIZE];
  unsigned size = 0;
  data_path(path, name);
  char *file = ihu_read_file(path, &size);
  if (!file) {
    return -1;
  }
  if (capacity) {
    memcpy(bytes, file, size < capacity ? size : capacity);
  }
  free(file);
  return (int)size;
}

int host_write_data(const wchar_t *name, const void *bytes, unsigned size) {
  wchar_t path[PATH_SIZE];
  DWORD written = 0;
  data_path(path, name);
  HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
  if (file == INVALID_HANDLE_VALUE) {
    return 0;
  }
  WriteFile(file, bytes, size, &written, 0);
  CloseHandle(file);
  return written == size;
}
