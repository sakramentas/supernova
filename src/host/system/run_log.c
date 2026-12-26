/* SPDX-License-Identifier: MIT
 *
 * See run_log.h. Based on host.cpp of AYastrebov's sensus-apps (MIT).
 */
#include "host/system/run_log.h"

#include "host/system/files.h"

/* The unit shows a USB stick as a folder \UH<number>. */
static const wchar_t USB_STICKS[] = L"\\UH*";

static const wchar_t THIS_RUN[] = L"view.log";
static const wchar_t LAST_RUN[] = L"before.log";
static const wchar_t HELD_RUN[] = L"held.log";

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

static void copy_to_stick(const wchar_t *stick, const wchar_t *log, const wchar_t *name_there) {
  wchar_t from[PATH_CAPACITY];
  wchar_t to[PATH_CAPACITY];
  files_data_path(from, log);
  wsprintfW(to, L"\\%s\\%s", stick, name_there);
  files_copy(from, to);
}

void run_log_copy_to_usb(void) {
  WIN32_FIND_DATAW found;
  HANDLE search = FindFirstFileW(USB_STICKS, &found);
  if (search == INVALID_HANDLE_VALUE) {
    return;
  }
  do {
    copy_to_stick(found.cFileName, THIS_RUN, L"Supernova.log");
    /* If the run before this one crashed, its last lines say why. */
    copy_to_stick(found.cFileName, LAST_RUN, L"Supernova-before.log");
    copy_to_stick(found.cFileName, HELD_RUN, L"Supernova-held.log");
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
