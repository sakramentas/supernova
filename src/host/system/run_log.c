/* SPDX-License-Identifier: MIT
 *
 * See run_log.h. Based on host.cpp of AYastrebov's sensus-apps (MIT).
 */
#include "host/system/run_log.h"

#include "host/host.h"
#include "host/net/net.h"
#include "host/system/files.h"

/* The unit shows a USB stick as a folder \UH<number>. */
static const wchar_t USB_STICKS[] = L"\\UH*";

static const wchar_t THIS_RUN[] = L"view.log";
static const wchar_t LAST_RUN[] = L"before.log";
static const wchar_t HELD_RUN[] = L"held.log";
static const wchar_t TROUBLE[] = L"trouble.log";

enum { LARGEST_TROUBLE_LOG = 32 << 10 };

/* The number of the browser itself, see tools/build/package.py */
enum { BROWSER_ID = 0xE3 };

void run_log_start(void) {
  wchar_t log[PATH_CAPACITY];
  wchar_t before[PATH_CAPACITY];
  files_data_path(log, THIS_RUN);
  files_data_path(before, LAST_RUN);
  files_copy(log, before);
  DeleteFileW(log);
  ihu_log_to_file(log);
}

void run_log_start_held(void) {
  wchar_t log[PATH_CAPACITY];
  files_data_path(log, HELD_RUN);
  DeleteFileW(log);
  ihu_log_to_file(log);
}

void run_log_remove_held(void) {
  wchar_t log[PATH_CAPACITY];
  files_data_path(log, HELD_RUN);
  DeleteFileW(log);
}

void run_log_note_trouble(const wchar_t *what, const wchar_t *detail) {
  enum { TEXT_SIZE = 300 };

  wchar_t path[PATH_CAPACITY];
  wchar_t text[TEXT_SIZE + 100];
  char line[TEXT_SIZE + 100];
  unsigned short utc[8] = {0}; /* year, month, weekday, day, hour, minute, second, millisecond */
  DWORD bytes = 0;
  ihu_log(L"[trouble] %s%s", what, detail);
  net_utc_clock(utc);
  wsprintfW(text, L"%04u-%02u-%02u %02u:%02u:%02u UTC, unit up for %u s: ", utc[0], utc[1], utc[3],
            utc[4], utc[5], utc[6], GetTickCount() / 1000);
  unsigned length = 0;
  const wchar_t *const parts[] = {text, what, detail, L"\r\n"};
  for (int i = 0; i < (int)(sizeof parts / sizeof *parts); i++) {
    for (const wchar_t *c = parts[i]; *c && length < sizeof line; c++) {
      line[length++] = *c < 128 ? (char)*c : '?';
    }
  }
  files_data_path(path, TROUBLE);
  if (files_size(path) > LARGEST_TROUBLE_LOG) {
    DeleteFileW(path);
  }
  HANDLE file =
      CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, 0, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
  if (file != INVALID_HANDLE_VALUE) {
    SetFilePointer(file, 0, 0, FILE_END);
    WriteFile(file, line, length, &bytes, 0);
    FlushFileBuffers(file);
    CloseHandle(file);
  }
}

/* The apps of sites are this same program, and each has logs of its own. So that they do not write
 * over each other on the stick, their number is in the name: Supernova-F0-before.log. */
static void copy_to_stick(const wchar_t *stick, const wchar_t *log, const wchar_t *kind) {
  wchar_t from[PATH_CAPACITY];
  wchar_t to[PATH_CAPACITY];
  wchar_t number[12] = L"";
  unsigned id = host_package_id();
  if (id && id != BROWSER_ID) {
    wsprintfW(number, L"-%02X", id);
  }
  files_data_path(from, log);
  wsprintfW(to, L"\\%s\\Supernova%s%s.log", stick, number, kind);
  files_copy(from, to);
}

void run_log_copy_to_usb(void) {
  WIN32_FIND_DATAW found;
  HANDLE search = FindFirstFileW(USB_STICKS, &found);
  if (search == INVALID_HANDLE_VALUE) {
    return;
  }
  do {
    copy_to_stick(found.cFileName, THIS_RUN, L"");
    /* If the run before this one crashed, its last lines say why. */
    copy_to_stick(found.cFileName, LAST_RUN, L"-before");
    copy_to_stick(found.cFileName, HELD_RUN, L"-held");
    copy_to_stick(found.cFileName, TROUBLE, L"-trouble");
  } while (FindNextFileW(search, &found));
  FindClose(search);
}

/* A number that changes when a stick comes or goes, 0 when there is none. */
static DWORD usb_sticks_hash(void) {
  WIN32_FIND_DATAW found;
  DWORD hash = 0;
  HANDLE search = FindFirstFileW(USB_STICKS, &found);
  if (search == INVALID_HANDLE_VALUE) {
    return 0;
  }
  do {
    for (const wchar_t *c = found.cFileName; *c; c++) {
      hash = hash * 31 + *c;
    }
  } while (FindNextFileW(search, &found));
  FindClose(search);
  return hash;
}

void run_log_poll_usb(void) {
  static DWORD copied_size;
  static DWORD copied_sticks;
  DWORD sticks = usb_sticks_hash();
  DWORD size = 0;
  if (sticks) {
    wchar_t log[PATH_CAPACITY];
    files_data_path(log, THIS_RUN);
    size = files_size(log);
    if (sticks != copied_sticks || size != copied_size) {
      run_log_copy_to_usb();
    }
  }
  copied_sticks = sticks;
  copied_size = size;
}
