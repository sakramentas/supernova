/* SPDX-License-Identifier: MIT
 *
 * See crash_guard.h. From guard.h of AYastrebov's sensus-apps (MIT).
 */
#include "host/system/crash_guard.h"

#include "host/system/files.h"
#include "host/system/run_log.h"

enum {
  UNIT_START_MS = 5 * 60 * 1000, /* starts within this time of the unit's own are counted */
  SETTLED_MS = 30 * 1000,        /* an app that has run for so long did not fail */
};

/* Windows CE may begin its clock up to three minutes before zero. */
enum { CLOCK_LEAD_MS = 3 * 60 * 1000 };

/* FILE_FLAG_WRITE_THROUGH, which the SDK does not have */
#define WRITE_THROUGH 0x80000000

/* What the file data\starts contains. An empty file is a count that a full disk did not take: it
 * holds the app back as well. */
typedef struct StartCount {
  char tries;      /* '1' to '3' */
  BYTE program[4]; /* program_hash(): the count belongs to one build, so an update gets its own
                      tries */
} StartCount;

_Static_assert(sizeof(StartCount) == 5, "the layout of the file");

static const wchar_t COUNT_FILE[] = L"starts";

static DWORD started_at;
static volatile int count_exists;

static DWORD unit_uptime(void) {
  DWORD now = GetTickCount();
  return now >= (DWORD)-CLOCK_LEAD_MS ? 0 : now;
}

/* Tells one build of the program from another: the time stamp of its header, which the linker
 * fills with a hash of the program (/Brepro), mixed with the size of the file. */
static DWORD program_hash(void) {
  enum { PE_OFFSET_AT = 0x3c, TIME_STAMP_AT = 8 };

  static BYTE head[1024];
  wchar_t path[PATH_CAPACITY];
  DWORD bytes = 0;
  DWORD hash = 0;
  if (!GetModuleFileNameW(0, path, PATH_CAPACITY)) {
    return 0;
  }
  HANDLE file =
      CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
  if (file == INVALID_HANDLE_VALUE) {
    return 0;
  }
  if (ReadFile(file, head, sizeof head, &bytes, 0) && bytes == sizeof head) {
    int pe_offset;
    memcpy(&pe_offset, head + PE_OFFSET_AT, 4);
    if (pe_offset > 0 && pe_offset < (int)sizeof head - TIME_STAMP_AT - 4) {
      memcpy(&hash, head + pe_offset + TIME_STAMP_AT, 4);
    }
  }
  hash ^= GetFileSize(file, 0);
  CloseHandle(file);
  return hash;
}

/* How many starts of this build have failed. */
static int read_failed_starts(const wchar_t *path, DWORD program) {
  StartCount count = {0};
  DWORD bytes = 0;
  HANDLE file = CreateFileW(path, GENERIC_READ, 0, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
  if (file == INVALID_HANDLE_VALUE) {
    return 0;
  }
  int readable = ReadFile(file, &count, sizeof count, &bytes, 0);
  CloseHandle(file);
  count_exists = 1;
  if (readable && bytes == 0) {
    return CRASH_GUARD_TRIES;
  }
  if (!readable || bytes != sizeof count || memcmp(count.program, &program, 4)) {
    return 0;
  }
  int tries = count.tries - '0';
  return tries > 0 && tries <= CRASH_GUARD_TRIES ? tries : 0;
}

static void write_failed_starts(const wchar_t *path, DWORD program, int tries) {
  StartCount count;
  DWORD bytes = 0;
  int written = 0;
  count.tries = (char)('0' + tries);
  memcpy(count.program, &program, 4);
  /* An existing file is written in place, which needs no room on a full disk. */
  HANDLE file =
      CreateFileW(path, GENERIC_WRITE, 0, 0, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL | WRITE_THROUGH, 0);
  if (file != INVALID_HANDLE_VALUE) {
    written = WriteFile(file, &count, sizeof count, &bytes, 0) && bytes == sizeof count;
    FlushFileBuffers(file); /* the unit may be gone in a moment */
    CloseHandle(file);
    count_exists = 1;
  }
  if (!written) {
    file = CreateFileW(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    if (file != INVALID_HANDLE_VALUE) {
      CloseHandle(file); /* the empty file counts too */
    }
  }
}

int crash_guard_holds(void) {
  wchar_t path[PATH_CAPACITY];
  DWORD program = program_hash();
  files_data_path(path, COUNT_FILE);
  int tries = read_failed_starts(path, program);
  started_at = GetTickCount();
  if (unit_uptime() >= UNIT_START_MS) {
    return 0;
  }
  if (tries >= CRASH_GUARD_TRIES) {
    return 1;
  }
  write_failed_starts(path, program, tries + 1);
  return 0;
}

void crash_guard_clear(void) {
  if (!__atomic_exchange_n(&count_exists, 0, __ATOMIC_ACQ_REL)) {
    return;
  }
  wchar_t path[PATH_CAPACITY];
  files_data_path(path, COUNT_FILE);
  if (DeleteFileW(path)) {
    ihu_log(L"[guard] this start went well");
  }
  run_log_remove_held();
}

void crash_guard_poll(void) {
  if (GetTickCount() - started_at >= SETTLED_MS) {
    crash_guard_clear();
  }
}

void crash_guard_wait(void) {
  while (unit_uptime() < UNIT_START_MS) {
    Sleep(1000);
  }
}
