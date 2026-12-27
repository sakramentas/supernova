/* SPDX-License-Identifier: MIT
 *
 * The program's log: ihu_log and ihu_log_to_file of the SDK, written anew. The SDK's own functions
 * wait for the drive after every line. Here nobody waits, because the thread that answers the unit
 * writes lines too: they go into a ring in memory, and the housekeeper takes them to the file.
 */
#include "host/system/log.h"

#include <ihu/ihu.h>

enum {
  LINE_CAPACITY = 500, /* characters, with the line break */
  LINES = 128,
  LARGEST_FILE = 1 << 20,
  WAIT_FOR_FLUSH_MS = 400,
  FLUSH_PAUSE_MS = 10,
};

typedef struct Line {
  volatile unsigned ready_as; /* the number of the line that is complete here, plus 1 */
  unsigned length;
  char text[LINE_CAPACITY];
} Line;

static Line lines[LINES];
static volatile unsigned begun;   /* so many lines have been begun, by any thread */
static volatile unsigned written; /* so many are in the file; the housekeeper's */
static volatile unsigned lost;    /* there was no room for these */

static HANDLE file = INVALID_HANDLE_VALUE;
static unsigned file_size;

/* ---- any thread ---- */

typedef struct Text {
  char *characters;
  unsigned length;
} Text;

static void put(Text *text, wchar_t c) {
  if (text->length < LINE_CAPACITY - 2) { /* the line break still has to fit */
    text->characters[text->length++] = c < 128 ? (char)c : '?';
  }
}

static void put_number(Text *text, unsigned value, unsigned base) {
  char digits[12];
  int count = 0;
  do {
    digits[count++] = "0123456789abcdef"[value % base];
    value /= base;
  } while (value);
  while (count) {
    put(text, (wchar_t)digits[--count]);
  }
}

/* The formats: %s with a wide string, %d, %u, %x and %%. */
static void put_formatted(Text *text, const wchar_t *format, __builtin_va_list values) {
  for (const wchar_t *c = format; *c; c++) {
    if (*c != L'%') {
      put(text, *c);
      continue;
    }
    switch (*++c) {
    case L's': {
      const wchar_t *string = __builtin_va_arg(values, const wchar_t *);
      for (string = string ? string : L"(null)"; *string; string++) {
        put(text, *string);
      }
      break;
    }
    case L'd': {
      int value = __builtin_va_arg(values, int);
      if (value < 0) {
        put(text, L'-');
      }
      put_number(text, value < 0 ? 0u - (unsigned)value : (unsigned)value, 10);
      break;
    }
    case L'u':
      put_number(text, __builtin_va_arg(values, unsigned), 10);
      break;
    case L'x':
      put_number(text, __builtin_va_arg(values, unsigned), 16);
      break;
    case 0:
      return;
    default:
      put(text, *c);
    }
  }
}

/* Returns 0 if the ring is full. The line stays the caller's until `ready_as` is set. */
static Line *begin_line(unsigned *number) {
  unsigned next = __atomic_load_n(&begun, __ATOMIC_RELAXED);
  do {
    if (next - __atomic_load_n(&written, __ATOMIC_ACQUIRE) >= LINES) {
      __atomic_add_fetch(&lost, 1, __ATOMIC_RELAXED);
      return 0;
    }
  } while (
      !__atomic_compare_exchange_n(&begun, &next, next + 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED));
  *number = next;
  return &lines[next % LINES];
}

void ihu_log(LPCWSTR format, ...) {
  unsigned number;
  Line *line = begin_line(&number);
  if (!line) {
    return;
  }
  Text text = {line->text, 0};
  __builtin_va_list values;
  __builtin_va_start(values, format);
  put_formatted(&text, format, values);
  __builtin_va_end(values);
  line->text[text.length++] = '\r';
  line->text[text.length++] = '\n';
  line->length = text.length;
  __atomic_store_n(&line->ready_as, number + 1, __ATOMIC_RELEASE);
}

void log_wait_until_written(void) {
  unsigned wanted = begun;
  for (int waited = 0; waited < WAIT_FOR_FLUSH_MS; waited += FLUSH_PAUSE_MS) {
    if (file == INVALID_HANDLE_VALUE || (int)(written - wanted) >= 0) {
      return;
    }
    Sleep(FLUSH_PAUSE_MS);
  }
}

/* ---- the start ---- */

void ihu_log_to_file(LPCWSTR path) {
  file =
      CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, 0, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
  if (file != INVALID_HANDLE_VALUE) {
    SetFilePointer(file, 0, 0, FILE_END);
    file_size = GetFileSize(file, 0);
  }
}

/* ---- the housekeeper ---- */

static void write_to_file(const char *text, unsigned length) {
  DWORD bytes = 0;
  if (file != INVALID_HANDLE_VALUE && file_size < LARGEST_FILE) {
    WriteFile(file, text, length, &bytes, 0);
    file_size += length;
  }
}

void log_write(void) {
  static unsigned reported;
  unsigned first = written;
  unsigned next = first;
  for (; __atomic_load_n(&lines[next % LINES].ready_as, __ATOMIC_ACQUIRE) == next + 1; next++) {
    write_to_file(lines[next % LINES].text, lines[next % LINES].length);
  }
  if (next == first) {
    return;
  }
  if (file != INVALID_HANDLE_VALUE) {
    FlushFileBuffers(file); /* the unit may be gone in a moment */
  }
  __atomic_store_n(&written, next, __ATOMIC_RELEASE);
  if (lost != reported) {
    reported = lost;
    ihu_log(L"[log] %u lines were lost, there were too many at once", reported);
  }
}
