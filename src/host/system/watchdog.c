/* SPDX-License-Identifier: MIT */
#include "host/system/watchdog.h"

#include "host/host.h"
#include "host/system/run_log.h"

/* The silence is counted in rounds and not by the clock: if the unit lets the whole program sleep,
 * the clock goes on, but no round passes either. */
enum {
  ROUND_MS = 500,
  ROUNDS_UNTIL_NOTE = 4,  /* 2 seconds */
  ROUNDS_UNTIL_END = 120, /* a minute */
};

enum { STACK_SIZE = 64 << 10 };

static volatile unsigned beats;
static volatile int is_on_screen = 1;
static const wchar_t *volatile current_step;

void watchdog_beat(void) {
  __atomic_add_fetch(&beats, 1, __ATOMIC_RELEASE);
}

void watchdog_set_on_screen(int now_on_screen) {
  is_on_screen = now_on_screen;
}

const wchar_t *watchdog_step(const wchar_t *step) {
  const wchar_t *before = current_step;
  current_step = step;
  return before;
}

/* On a thread of its own, because the drive may be what does not answer. */
static DWORD write_note(void *step) {
  run_log_note_trouble(L"the GUI thread has been silent for 2 s: ", step);
  return 0;
}

static DWORD watch(void *unused) {
  (void)unused;
  unsigned seen = beats;
  int silent_rounds = 0;
  for (;;) {
    Sleep(ROUND_MS);
    unsigned now = __atomic_load_n(&beats, __ATOMIC_ACQUIRE);
    if (now != seen) {
      if (silent_rounds >= ROUNDS_UNTIL_NOTE) {
        ihu_log(L"[host] the GUI thread is back after %d s", silent_rounds * ROUND_MS / 1000);
      }
      seen = now;
      silent_rounds = 0;
      continue;
    }
    silent_rounds++;
    if (silent_rounds == ROUNDS_UNTIL_NOTE) {
      const wchar_t *step = current_step;
      host_thread_start(write_note, (void *)(step ? step : L"in Qt or in our own code"));
    }
    if (silent_rounds >= ROUNDS_UNTIL_END && !is_on_screen) {
      host_end_now(); /* without the log and the USB stick, which may be stuck as well */
    }
  }
}

void watchdog_start(void) {
  host_thread_start_with_priority(watch, 0, STACK_SIZE, HOST_PRIORITY_ABOVE_NORMAL);
}
