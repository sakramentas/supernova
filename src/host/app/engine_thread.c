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
#include "host/util/queue.h"
#include "host/util/signal.h"
#include "host/util/stack.h"
#include "host/util/strings.h"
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
  /* The last picture has not been taken yet, so a new one cannot be shown. */
  SLEEP_UNTIL_TAKEN = 4,
};

/* Thread priorities of Windows CE. The usual one of host_thread_start is less important than the
 * unit's own work: a heavy page must not slow down its user interface. */
enum { PRIORITY_USUAL = 4, PRIORITY_BEHIND_VIDEO = 5 };

static Signal wake_up;
static Queue touches;

/* Written by the GUI thread */
static EnginePlace place;
static volatile int place_changes; /* how often `place` has been written */
static volatile int is_visible;

/* Set by the engine's thread. Only the GUI thread may talk to the unit's user interface. */
static volatile int wants_full_screen;

/* ---- The GUI thread ---- */

static DWORD run_engine(void *unused);

void engine_thread_set_place(EnginePlace new_place) {
  static int is_started;
  place = new_place;
  is_visible = 1;
  __atomic_add_fetch(&place_changes, 1, __ATOMIC_RELEASE);
  if (is_started) {
    engine_thread_wake();
    return;
  }
  if (embedded_engine_entry()) {
    is_started = 1;
    signal_init(&wake_up);
    host_thread_start_with_stack(run_engine, 0, STACK_SIZE);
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

/* A touch travels through the queue as a number: a mark, so that it is never 0, then 3 bits for the
 * kind and 14 for each coordinate. */
enum { COORDINATE_BITS = 14, LARGEST_COORDINATE = (1 << COORDINATE_BITS) - 1, KIND_MASK = 7 };

static const unsigned TOUCH_MARK = 0x80000000u;

void engine_thread_touch(int kind, int x, int y) {
  unsigned touch = TOUCH_MARK | (unsigned)kind << 2 * COORDINATE_BITS |
                   (unsigned)x << COORDINATE_BITS | (unsigned)y;
  queue_push(&touches, (void *)touch);
  engine_thread_wake();
}

static void deliver_touches(const EngineApi *engine) {
  unsigned touch;
  while ((touch = (unsigned)queue_pop(&touches))) {
    engine->touch((int)(touch >> 2 * COORDINATE_BITS & KIND_MASK),
                  (int)(touch >> COORDINATE_BITS & LARGEST_COORDINATE),
                  (int)(touch & LARGEST_COORDINATE));
  }
}

/* ---- What the engine needs from the host ---- */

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
    .release = service_release,
    .log = service_log,
    .ticks = service_ticks,
    .utc = service_utc,
    .random = service_random,
    .abort = host_abort,
    .read_file = files_read,
    .write_file = write_file,
    .fetch = page_loader_fetch,
    .navigate = page_loader_navigate,
    .request_full_screen = request_full_screen,
    .video_command = video_command,
    .video_state = video_state,
    .site_app_command = site_apps_command,
    .site_apps_json = site_apps_json,
    .cookies = cookies_of_page,
};

/* ---- The engine's thread ---- */

static const EngineApi *start_engine(void) {
  const EngineApi *(*init)(const EngineHost *);
  *(void **)&init = embedded_engine_entry();
  DWORD start = GetTickCount();
  const EngineApi *engine = init(&engine_host);
  if (!engine->start(place.width, place.height, place.banner, place.is_full_screen)) {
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
  unsigned stats[8];
  engine->stats(stats);
  ihu_log(L"[web] ms: script %u, html %u, layout %u, paint %u; %u nodes, script memory %u KB",
          stats[0], stats[1], stats[2], stats[3], stats[4], stats[5] >> 10);
}

/* The player's thread goes before the page's while a video plays. */
static void give_way_to_video(void) {
  static int gives_way;
  if (video_is_open() != gives_way) {
    gives_way = !gives_way;
    host_set_thread_priority(gives_way ? PRIORITY_BEHIND_VIDEO : PRIORITY_USUAL);
  }
}

/* engine_wait: the milliseconds until the engine has something to do. */
static int time_to_sleep(int engine_wait, int has_drawn) {
  if (page_loader_has_work()) {
    return SHORTEST_SLEEP;
  }
  int shortest = has_drawn ? SHORTEST_SLEEP : SLEEP_UNTIL_TAKEN;
  int longest = LONGEST_SLEEP;
  if (!is_visible) {
    shortest = SHORTEST_SLEEP_HIDDEN;
    longest = LONGEST_SLEEP_HIDDEN;
  }
  if (engine_wait < shortest) {
    return shortest;
  }
  return engine_wait < longest ? engine_wait : longest;
}

static DWORD run_engine(void *unused) {
  (void)unused;
  stack_grow(STACK_TO_GROW);
  int known_place_changes = place_changes;
  int was_visible = 1;
  const EngineApi *engine = start_engine();
  if (!engine) {
    return 1;
  }
  for (;;) {
    deliver_place(engine, &known_place_changes);
    deliver_visibility(engine, &was_visible);
    deliver_touches(engine);
    page_loader_work(engine);
    int engine_wait = engine->tick();
    int has_drawn = display_draw(engine);
    log_stats(engine);
    give_way_to_video();
    signal_wait(&wake_up, (DWORD)time_to_sleep(engine_wait, has_drawn));
  }
}
