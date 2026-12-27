/* SPDX-License-Identifier: MIT
 *
 * As much of the OpenIHU SDK as the tested parts of the host need, for this computer. The names,
 * types and numbers are those of the SDK. wchar_t has 16 bits as on the unit (-fshort-wchar), so
 * nothing here may use the C library's functions for wide text. fake_unit.c has the functions.
 */
#pragma once

#include <stdlib.h>
#include <string.h>

typedef unsigned DWORD;
typedef DWORD *LPDWORD;
typedef int BOOL;
typedef int LONG;
typedef unsigned char BYTE;
typedef void *HANDLE;
typedef const wchar_t *LPCWSTR;

#define INVALID_HANDLE_VALUE ((HANDLE) - 1)

#define GENERIC_READ 0x80000000u
#define GENERIC_WRITE 0x40000000u
#define FILE_SHARE_READ 1
#define CREATE_ALWAYS 2
#define OPEN_EXISTING 3
#define OPEN_ALWAYS 4
#define FILE_ATTRIBUTE_NORMAL 0x80
#define FILE_BEGIN 0
#define FILE_END 2

static inline void *ihu_alloc(size_t size) {
  return calloc(1, size);
}

static inline void ihu_free(void *memory) {
  free(memory);
}

size_t ihu_wcslen(const wchar_t *text);
void ihu_log(LPCWSTR format, ...);
void *ihu_read_file(LPCWSTR path, DWORD *size);
BOOL ihu_file_exists(LPCWSTR path);

int wsprintfW(wchar_t *to, LPCWSTR format, ...);
DWORD GetTickCount(void);
void Sleep(DWORD ms);
DWORD GetLastError(void);
DWORD GetModuleFileNameW(HANDLE module, wchar_t *path, DWORD capacity);
HANDLE LoadLibraryW(LPCWSTR name);
void *GetProcAddressW(HANDLE library, LPCWSTR name);

HANDLE CreateFileW(LPCWSTR path, DWORD access, DWORD share, void *security, DWORD creation,
                   DWORD attributes, HANDLE template_file);
BOOL ReadFile(HANDLE file, void *bytes, DWORD size, LPDWORD read, void *overlapped);
BOOL WriteFile(HANDLE file, const void *bytes, DWORD size, LPDWORD written, void *overlapped);
DWORD SetFilePointer(HANDLE file, LONG distance, LONG *high, DWORD method);
DWORD GetFileSize(HANDLE file, LPDWORD high);
BOOL FlushFileBuffers(HANDLE file);
BOOL CloseHandle(HANDLE file);
BOOL DeleteFileW(LPCWSTR path);
BOOL CreateDirectoryW(LPCWSTR path, void *security);
