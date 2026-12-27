/* SPDX-License-Identifier: MIT */
#include "host/app/engine_thread.h"
#include "abi/engine_api.h"
#include "host/app/display.h"
#include "host/app/embedded.h"
#include "host/app/files.h"
#include "host/app/language.h"
#include "host/app/page_loader.h"
#include "host/app/services.h"
#include "host/host.h"
#include "host/http/cookies.h"
#include "host/http/page_cache.h"
#include "host/site_apps/site_apps.h"
#include "host/system/fault_guard.h"
#include "host/system/memory_status.h"
#include "host/system/run_log.h"
#include "host/util/queue.h"
#include "host/util/signal.h"
#include "host/util/stack.h"
#include "host/util/string_builder.h"
#include "host/util/wide_strings.h"
#include "host/version.h"
#include "host/video/video.h"

enum {
  STACK_SIZE = 1 << 20,
  STACK_TO_GROW = 900 << 10,
  LOG_INTERVAL_MS = 5000,
};

/* How long the thread sleeps, in milliseconds. */
enum {
  SHORTEST_SLEEP = 1,
  LONGEST_SLEEP = 100,
  LONGEST_SLEEP_HIDDEN = 500,
  /* Nobody looks: the animations of the page may be slow. */
  SHORTEST_SLEEP_HIDDEN = 200,
  /* While the app is hidden, it rests so many times as long as it has worked. */
  RESTS_HIDDEN = 4,
  /* The last picture has not been taken yet, so a new one cannot be shown. */
  SLEEP_UNTIL_TAKEN = 4,
};

/* When one round of work takes so long, the page is stuck, or as good as that. */
enum {
  STUCK_MS = 10000,
  /* Hidden, the page is no use to anybody then, and it holds memory that the unit may need. */
  STUCK_HIDDEN_MS = 40000,
};

/* An engine that fails so soon after its start would do so again and again. After some times in a
 * row it is only started when a person opens the tile the next time. */
enum { EARLY_FAILURE_MS = 5000, MAX_EARLY_FAILURES = 3 };

static Signal wake_up;
static Queue touches;

/* Written by the GUI thread */
static EnginePlace place;
static volatile int place_changes; /* how often `place` has been written */
static volatile int is_visible;

/* Set by the engine's thread. Only the GUI thread may talk to the unit's user interface. */
static volatile int wants_full_screen;

/* What the engine's thread is doing, for engine_thread_check. */
static const wchar_t *volatile current_work;
static volatile DWORD round_began_at;
static volatile int is_working;

/* The life of the engine's thread. The GUI thread starts it. The thread itself says that it has
 * ended, and touches nothing of the engine from then on. */
static int is_started;             /* the GUI thread's */
static int early_failures;         /* the GUI thread's */
static DWORD started_at;           /* the GUI thread's */
static volatile int has_ended;     /* set by the engine's thread, cleared by the GUI thread */
static volatile int must_end_page; /* set by the GUI thread, cleared by the engine's thread */

/* ---- The GUI thread ---- */

static DWORD run_engine(void *unused);

static void start_thread(void) {
  started_at = GetTickCount();
  is_started = host_thread_start_with_priority(run_engine, 0, STACK_SIZE, HOST_PRIORITY_IDLE);
}

void engine_thread_set_place(EnginePlace new_place) {
  place = new_place;
  is_visible = 1;
  __atomic_add_fetch(&place_changes, 1, __ATOMIC_RELEASE);
  if (is_started) {
    engine_thread_wake();
  } else if (embedded_engine_entry()) {
    early_failures = 0;
    if (!wake_up.event) {
      signal_init(&wake_up);
    }
    start_thread();
  }
}

static void start_again(void) {
  int is_early = GetTickCount() - started_at < EARLY_FAILURE_MS;
  early_failures = is_early ? early_failures + 1 : 0;
  has_ended = 0;
  is_started = 0;
  if (early_failures < MAX_EARLY_FAILURES) {
    start_thread();
  } else {
    ihu_log(L"[web] the engine fails again and again: it rests until the tile is opened");
  }
}

void engine_thread_set_visible(int now_visible) {
  is_visible = now_visible;
}

int engine_thread_is_visible(void) {
  return is_visible;
}

int engine_thread_wants_full_screen(void) {
  int wants = wants_full_screen;
  wants_full_screen = 0;
  return wants;
}

void engine_thread_wake(void) {
  signal_raise(&wake_up);
}

/* On a thread of its own, because a drive may take long. */
static DWORD note_long_work(void *work) {
  run_log_note_trouble(L"the page has been busy for 10 s: ", work);
  return 0;
}

void engine_thread_check(void) {
  static DWORD noted_round;
  if (__atomic_load_n(&has_ended, __ATOMIC_ACQUIRE)) {
    start_again();
    return;
  }
  if (!is_working) {
    return;
  }
  DWORD round = round_began_at;
  DWORD duration = GetTickCount() - round;
  if (duration > STUCK_MS && noted_round != round) {
    noted_round = round;
    host_thread_start(note_long_work, (void *)current_work);
  }
  if (duration > STUCK_HIDDEN_MS && !is_visible) {
    must_end_page = 1;
  }
}

/* A touch travels through the queue as a number: a mark, so that it is never 0, then 3 bits for the
 * kind and 14 for each coordinate. */
enum { COORDINATE_BITS = 14, LARGEST_COORDINATE = (1 << COORDINATE_BITS) - 1, KIND_MASK = 7 };

static const unsigned TOUCH_MARK = 0x80000000u;

/* The last finger that came down. waiting_finger: the engine has not heard of it yet */
static volatile unsigned last_finger;
static volatile DWORD last_finger_at;
static volatile int waiting_finger;

void engine_thread_touch(int kind, int x, int y) {
  unsigned touch = TOUCH_MARK | (unsigned)kind << 2 * COORDINATE_BITS |
                   (unsigned)x << COORDINATE_BITS | (unsigned)y;
  if (kind == TOUCH_DOWN) {
    last_finger = touch;
    last_finger_at = GetTickCount();
    __atomic_store_n(&waiting_finger, 1, __ATOMIC_RELEASE);
  }
  queue_push(&touches, (void *)touch);
  engine_thread_wake();
}

/* The engine's thread, in the middle of its work */
static int waiting_touch(int *x, int *y) {
  if (!__atomic_load_n(&waiting_finger, __ATOMIC_ACQUIRE) ||
      GetTickCount() - last_finger_at < WAITING_TOUCH_MS) {
    return 0;
  }
  *x = (int)(last_finger >> COORDINATE_BITS & LARGEST_COORDINATE);
  *y = (int)(last_finger & LARGEST_COORDINATE);
  return 1;
}

static void deliver_touches(const EngineApi *engine) {
  waiting_finger = 0;
  unsigned touch;
  while ((touch = (unsigned)queue_pop(&touches))) {
    engine->touch((int)(touch >> 2 * COORDINATE_BITS & KIND_MASK),
                  (int)(touch >> COORDINATE_BITS & LARGEST_COORDINATE),
                  (int)(touch & LARGEST_COORDINATE));
  }
}

/* ---- The end of the engine ---- */

/* Files that the engine was given and may keep for as long as it lives, such as its fonts. */
enum { MAX_LENT_FILES = 16 };

static void *lent_files[MAX_LENT_FILES];

/* Changes one entry: from a file to 0 when it comes back, and the other way round. */
static void replace_lent_file(void *old_file, void *new_file) {
  for (int i = 0; i < MAX_LENT_FILES; i++) {
    if (lent_files[i] == old_file) {
      lent_files[i] = new_file;
      return;
    }
  }
}

/* What the thread leaves behind for the next one: why it had to end. */
static struct {
  int is_there;
  EngineFailure reason;
  char details[200];
} last_failure;

/* The last act of the thread. */
static void leave_thread(void) {
  is_working = 0;
  fault_guard_leave();
  __atomic_store_n(&has_ended, 1, __ATOMIC_RELEASE);
}

/* On the engine's thread, in the middle of its work or after a fault. Nothing of the engine may be
 * called any more. What the page wanted from the host is cleared up by the next thread. */
static _Noreturn void end_thread(EngineFailure reason, const char *cause) {
  StringBuilder text = string_builder(last_failure.details, sizeof last_failure.details);
  append(&text, SUPERNOVA_VERSION " | ");
  append(&text, cause);
  append(&text, " | ");
  for (const wchar_t *c = current_work; c && *c; c++) {
    append_char(&text, (char)*c); /* our own texts are ASCII */
  }
  last_failure.reason = reason;
  last_failure.is_there = 1;

  wchar_t note[sizeof last_failure.details];
  wide_from_utf8(note, text.text, sizeof last_failure.details);
  run_log_note_trouble(L"the page engine has to start anew: ", note);
  leave_thread();
  host_thread_end();
}

static void abort_engine(int reason) {
  if (reason == ABORT_NO_MEMORY) {
    end_thread(ENGINE_NO_MEMORY, "out of memory");
  }
  end_thread(ENGINE_ERROR, "gave up");
}

static void engine_fault(DWORD code, DWORD at) {
  char cause[60];
  StringBuilder text = string_builder(cause, sizeof cause);
  append(&text, "fault ");
  append_hex(&text, code);
  append(&text, " at ");
  append_hex(&text, at);
  end_thread(ENGINE_ERROR, cause);
}

/* ---- What the engine needs from the host ---- */

/* The engine looks at the clock again and again while it works: that is where it can be stopped. */
static unsigned ticks(void) {
  if (must_end_page) {
    end_thread(ENGINE_NO_END, "hidden and busy");
  }
  return service_ticks();
}

static void *read_file(const char *name, unsigned *size) {
  void *file = files_read(name, size);
  if (file) {
    replace_lent_file(0, file);
  }
  return file;
}

static void release(void *memory) {
  if (memory) {
    replace_lent_file(memory, 0);
  }
  service_release(memory);
}

static void request_full_screen(void) {
  wants_full_screen = 1;
}

/* Scripts see and set cookies only for the page in which they run. */
static char *cookies_of_page(const char *url, const char *set_cookie) {
  if (!url) {
    cookies_clear();
    return 0;
  }
  if (set_cookie) {
    cookies_store(url, url, set_cookie, 1);
    return 0;
  }
  return cookies_header(url, url, 1);
}

/* The settings page writes the language. Pages in the old one are not shown again. */
static int write_file(const char *name, const void *data, unsigned size) {
  int is_written = files_write(name, data, size);
  if (str_eq(name, LANGUAGE_FILE)) {
    language_load();
    page_cache_clear();
  }
  return is_written;
}

static const EngineHost engine_host = {
    .alloc = service_alloc,
    .release = release,
    .log = service_log,
    .ticks = ticks,
    .utc = service_utc,
    .random = service_random,
    .abort = abort_engine,
    .read_file = read_file,
    .write_file = write_file,
    .fetch = page_loader_fetch,
    .navigate = page_loader_navigate,
    .request_full_screen = request_full_screen,
    .video_command = video_command,
    .video_state = video_state,
    .site_app_command = site_apps_command,
    .site_apps_json = site_apps_json,
    .cookies = cookies_of_page,
    .waiting_touch = waiting_touch,
};

/* ---- The engine's thread ---- */

/* After a failure: what the last thread has left behind. */
static void clear_up(void) {
  if (!last_failure.is_there) {
    return;
  }
  last_failure.is_there = 0;
  page_loader_engine_failed(last_failure.reason, last_failure.details);
  video_command(MEDIA_CLOSE, 0, 0, 0, 0);
  waiting_finger = 0;
  while (queue_pop(&touches)) {
  }
  for (int i = 0; i < MAX_LENT_FILES; i++) {
    ihu_free(lent_files[i]);
    lent_files[i] = 0;
  }
}

static const EngineApi *start_engine(void) {
  const EngineApi *(*init)(const EngineHost *);
  *(void **)&init = embedded_engine_entry();
  DWORD start = GetTickCount();
  const EngineApi *engine = init(&engine_host);
  if (!engine || !engine->start(place.width, place.height, place.banner, place.is_full_screen)) {
    ihu_log(L"[web] the engine does not start");
    return 0;
  }
  ihu_log(L"[web] the engine is up after %u ms", GetTickCount() - start);
  return engine;
}

static void deliver_place(const EngineApi *engine, int *known_changes) {
  if (place_changes != *known_changes) {
    *known_changes = place_changes;
    engine->resize(place.width, place.height, place.banner, place.is_full_screen);
  }
}

static void deliver_visibility(const EngineApi *engine, int *was_visible) {
  int now_visible = is_visible;
  int is_leaving = *was_visible && !now_visible;
  if (is_leaving) {
    engine->hide();
  }
  *was_visible = now_visible;
  cookies_save(is_leaving); /* the unit may close the app at any time once it is hidden */
}

static void log_stats(const EngineApi *engine) {
  static DWORD logged_at;
  if (GetTickCount() - logged_at <= LOG_INTERVAL_MS) {
    return;
  }
  logged_at = GetTickCount();
  static unsigned known[8];
  unsigned stats[8];
  engine->stats(stats);
  if (!memcmp(stats, known, sizeof stats)) {
    return; /* nothing has happened */
  }
  memcpy(known, stats, sizeof stats);
  MemoryStatus unit = memory_status();
  ihu_log(L"[web] ms: script %u, html %u, layout %u, paint %u; %u nodes, script memory %u KB; the "
          L"unit has %u of %u MB left",
          stats[0], stats[1], stats[2], stats[3], stats[4], stats[5] >> 10, unit.free, unit.total);
}

/* engine_wait: the milliseconds until the engine has something to do; worked: how long this round
 * was. */
static int time_to_sleep(int engine_wait, int has_drawn, int worked) {
  int shortest = has_drawn ? SHORTEST_SLEEP : SLEEP_UNTIL_TAKEN;
  int longest = LONGEST_SLEEP;
  if (!is_visible) {
    int rest = worked * RESTS_HIDDEN;
    shortest = rest > SHORTEST_SLEEP_HIDDEN ? rest : SHORTEST_SLEEP_HIDDEN;
    longest = rest > LONGEST_SLEEP_HIDDEN ? rest : LONGEST_SLEEP_HIDDEN;
  } else if (page_loader_has_work()) {
    return SHORTEST_SLEEP;
  }
  if (engine_wait < shortest) {
    return shortest;
  }
  return engine_wait < longest ? engine_wait : longest;
}

static DWORD run_engine(void *unused) {
  (void)unused;
  stack_grow(STACK_TO_GROW);
  fault_guard_protect(STACK_SIZE, engine_fault);
  current_work = L"the start";
  clear_up();
  int known_place_changes = place_changes;
  int was_visible = 1;
  const EngineApi *engine = start_engine();
  if (!engine) {
    leave_thread();
    return 1;
  }
  DWORD last_tick = GetTickCount();
  for (;;) {
    DWORD began_at = GetTickCount();
    // A single committed frame belongs to Qt until app_draw takes it. Park the producer
    // instead of rendering unseen frames. A touch down or resize can still preempt the wait.
    if (is_visible && display_pending() && began_at - last_tick < 34 &&
        known_place_changes == place_changes &&
        !__atomic_load_n(&waiting_finger, __ATOMIC_ACQUIRE)) {
      signal_wait(&wake_up, SLEEP_UNTIL_TAKEN);
      continue;
    }
    last_tick = began_at;
    round_began_at = began_at;
    must_end_page = 0;
    current_work = L"a new place on the screen";
    is_working = 1;
    deliver_place(engine, &known_place_changes);
    deliver_visibility(engine, &was_visible);
    current_work = L"a touch";
    deliver_touches(engine);
    current_work = L"a page or an answer from the net";
    page_loader_work(engine);
    current_work = L"timers, layout and painting";
    int engine_wait = engine->tick();
    int has_drawn = display_draw(engine);
    log_stats(engine);
    is_working = 0;
    int worked = (int)(GetTickCount() - began_at);
    signal_wait(&wake_up, (DWORD)time_to_sleep(engine_wait, has_drawn, worked));
  }
}
