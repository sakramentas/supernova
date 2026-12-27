/* SPDX-License-Identifier: MIT */
#include "host/video/player.h"
#include "host/app/embedded.h"
#include "host/app/language.h"
#include "host/app/services.h"
#include "host/audio.h"
#include "host/host.h"
#include "host/system/fault_guard.h"
#include "host/system/run_log.h"
#include "host/util/queue.h"
#include "host/util/signal.h"
#include "host/util/stack.h"
#include "host/util/strings.h"
#include "host/video/first_try.h"
#include "host/video/neon_check.h"
#include "host/video/video_stream.h"

enum {
  STACK_SIZE = 512 << 10,
  STACK_TO_GROW = 400 << 10,
  LOG_INTERVAL_MS = 5000,
  /* When a video has played for so long with NEON, NEON works. */
  NEON_PROOF_MS = 3000,
};

static const wchar_t NEON_NOTE[] = L"neon.txt";

typedef struct Order {
  int command;
  int value;
  int serial;
  char *url;
  char *headers;
} Order;

static const MediaApi *volatile api; /* 0 until the player is ready, and after it has failed */
static volatile int is_started;      /* a video has been opened once */
static volatile int thread_runs;     /* the thread clears it as its last act, when it has failed */
static volatile int is_visible;
static volatile int neon_is_on_trial; /* its note says that it is being tried (first_try.h) */

static Signal wake_up;
static Queue orders;
static volatile int urgent_orders; /* those in the queue that make the present work pointless */

void player_wake(void) {
  signal_raise(&wake_up);
}

void player_sleep(DWORD ms) {
  signal_wait(&wake_up, ms);
}

int player_is_started(void) {
  return is_started;
}

/* ---- The state. The player's thread writes it to one place after the other, so that the others
 * can read the last one meanwhile. ---- */

enum { STATES = 4 };

static MediaState states[STATES];
static volatile unsigned states_written;

static const MediaState *latest_state(void) {
  return &states[states_written % STATES];
}

static void publish_state(void) {
  if (!api) {
    return;
  }
  api->state(&states[(states_written + 1) % STATES]);
  __atomic_add_fetch(&states_written, 1, __ATOMIC_RELEASE);
}

void player_state(MediaState *state) {
  for (int attempt = 0; attempt < STATES; attempt++) {
    unsigned number = __atomic_load_n(&states_written, __ATOMIC_ACQUIRE);
    memcpy(state, &states[number % STATES], sizeof *state);
    unsigned now = __atomic_load_n(&states_written, __ATOMIC_ACQUIRE);
    if (now - number < 2) {
      return; /* nobody wrote to it while it was copied */
    }
  }
}

int player_is_showing_video(void) {
  const MediaState *state = latest_state();
  return api && state->playing && state->has_video;
}

/* ---- The end of the player ----
 *
 * A video may bring the player down. Then only its thread ends, the page is told that the video
 * cannot be played, and the next video starts the player anew. */

/* What the player has open, for instance one stream for the pictures and one for the sound. */
enum { MAX_OPEN_STREAMS = 16 };

static void *open_streams[MAX_OPEN_STREAMS];

/* Changes one entry: from 0 to a stream when it is opened, and the other way round. */
static void replace_open_stream(void *old_stream, void *new_stream) {
  for (int i = 0; i < MAX_OPEN_STREAMS; i++) {
    if (open_streams[i] == old_stream) {
      open_streams[i] = new_stream;
      return;
    }
  }
}

static _Noreturn void end_thread(void) {
  api = 0; /* first, so that the GUI thread takes no more pictures */
  MediaState last = *latest_state();
  last.playing = 0;
  last.waiting = 0;
  last.error = MEDIA_ERROR_DECODE;
  states[(states_written + 1) % STATES] = last;
  __atomic_add_fetch(&states_written, 1, __ATOMIC_RELEASE);

  for (int i = 0; i < MAX_OPEN_STREAMS; i++) {
    video_stream_close(open_streams[i]);
    open_streams[i] = 0;
  }
  audio_close();
  neon_is_on_trial = 0; /* the note stays: if it was tried just now, it is not tried again */
  fault_guard_leave();
  __atomic_store_n(&thread_runs, 0, __ATOMIC_RELEASE);
  host_thread_end();
}

static void abort_player(int reason) {
  run_log_note_trouble(L"the player has ended: ",
                       reason == ABORT_NO_MEMORY ? L"out of memory" : L"it gave up");
  end_thread();
}

static void player_fault(DWORD code, DWORD at) {
  wchar_t text[60];
  wsprintfW(text, L"fault 0x%08x at 0x%08x", code, at);
  run_log_note_trouble(L"the player has ended: ", text);
  end_thread();
}

/* ---- What the player needs from the host ---- */

static void *stream_open(const char *url, const char *headers, long long from, long long end) {
  void *stream = video_stream_open(url, headers, from, end);
  if (stream) {
    replace_open_stream(0, stream);
  }
  return stream;
}

static int stream_available(void *stream, int *status, const char **headers) {
  return video_stream_available(stream, status, headers);
}

static int stream_finished(void *stream) {
  return video_stream_is_finished(stream);
}

static int stream_read(void *stream, void *to, int bytes, int wait_ms) {
  publish_state(); /* reading may take long, and the page should see that it does */
  return video_stream_read(stream, to, bytes, wait_ms);
}

static void stream_close(void *stream) {
  if (stream) {
    replace_open_stream(stream, 0);
  }
  video_stream_close(stream);
}

static int is_interrupted(void) {
  return __atomic_load_n(&urgent_orders, __ATOMIC_ACQUIRE) > 0;
}

static const MediaHost media_host = {
    .alloc = service_alloc,
    .release = service_release,
    .log = service_log,
    .ticks = service_ticks,
    .utc = service_utc,
    .random = service_random,
    .abort = abort_player,
    .stream_open = stream_open,
    .stream_available = stream_available,
    .stream_finished = stream_finished,
    .stream_read = stream_read,
    .stream_close = stream_close,
    .interrupted = is_interrupted,
    .audio_open = audio_open,
    .audio_space = audio_space,
    .audio_write = audio_write,
    .audio_run = audio_run,
    .audio_played = audio_played,
    .language = language_code,
};

/* ---- Orders ---- */

static int is_urgent(int command) {
  return command == PLAYER_OPEN || command == MEDIA_SEEK || command == MEDIA_CLOSE;
}

static void order_free(Order *order) {
  ihu_free(order->url);
  ihu_free(order->headers);
  ihu_free(order);
}

static Order *order_new(int command, int value, const char *url, const char *headers, int serial) {
  Order *order = ihu_alloc(sizeof *order);
  if (!order) {
    return 0;
  }
  order->command = command;
  order->value = value;
  order->serial = serial;
  if (command != PLAYER_OPEN) {
    return order;
  }
  order->url = str_dup(url);
  order->headers = str_dup(headers);
  if (!order->url || !order->headers) {
    order_free(order);
    return 0;
  }
  return order;
}

/* Counts the order before the thread can take it, so that the number never falls below zero. */
static void submit(Order *order) {
  int urgent = is_urgent(order->command);
  __atomic_add_fetch(&urgent_orders, urgent, __ATOMIC_ACQ_REL);
  if (!queue_push(&orders, order)) {
    __atomic_sub_fetch(&urgent_orders, urgent, __ATOMIC_ACQ_REL);
    order_free(order);
  }
  player_wake();
}

/* ---- The player's thread ---- */

/* The unit gives the car's sound to the radio or to a call, and gives it back. */
static void follow_the_car(const MediaApi *player) {
  switch (audio_news()) {
  case AUDIO_WAS_TAKEN:
    ihu_log(L"[video] somebody else gets the car's sound");
    player->command(MEDIA_SET_HELD, 1);
    audio_accept_loss(); /* only now: it would ask for the sound again if it still played */
    break;
  case AUDIO_WAS_RETURNED:
    ihu_log(L"[video] the car's sound is back");
    player->command(MEDIA_SET_HELD, 0);
    break;
  case AUDIO_NO_NEWS:
    break;
  }
}

static FirstTry try_neon(void) {
  FirstTry neon = first_try_begin(NEON_NOTE);
  if (neon != TRY_IS_FIRST) {
    return neon;
  }
  neon_is_on_trial = 1;
  if (!neon_registers_are_kept()) {
    neon_is_on_trial = 0;
    return TRY_NOT_ALLOWED; /* the note stays as it is: NEON is not tried again */
  }
  return neon;
}

static void carry_out_orders(const MediaApi *player, int *knows_visible) {
  Order *order;
  while ((order = queue_pop(&orders))) {
    if (is_urgent(order->command)) {
      __atomic_sub_fetch(&urgent_orders, 1, __ATOMIC_ACQ_REL);
    }
    if (order->command == PLAYER_OPEN) {
      ihu_log(L"[video] number %d", order->serial);
      player->open(order->url, order->headers, order->serial);
      *knows_visible = -1;
    } else {
      player->command(order->command, order->value);
      if (order->command == MEDIA_CLOSE) {
        audio_close();
      }
    }
    order_free(order);
  }
}

/* Every few seconds, while a video is open. */
static void log_state(const MediaState *state, DWORD *logged_at) {
  if (!state->serial || GetTickCount() - *logged_at <= LOG_INTERVAL_MS) {
    return;
  }
  *logged_at = GetTickCount();
  ihu_log(L"[video] %d.%d of %d s, buffered until %d, %d x %d, playing %d waiting %d error %d, "
          L"dropped %d, skip level %d, gaps in the sound %d + %d",
          state->time / 1000, state->time / 100 % 10, state->duration / 1000,
          state->buffered / 1000, state->width, state->height, state->playing, state->waiting,
          state->error, state->dropped, state->skip_level, audio_underruns[0], audio_underruns[1]);
}

static DWORD run_player(void *unused) {
  (void)unused;
  stack_grow(STACK_TO_GROW);
  fault_guard_protect(STACK_SIZE, player_fault);
  const MediaApi *(*media_init)(const MediaHost *);
  *(void **)&media_init = embedded_player_entry();
  DWORD start = GetTickCount();
  const MediaApi *player = media_init(&media_host);
  if (!player) {
    ihu_log(L"[video] the player does not start again");
    end_thread();
  }
  FirstTry neon = try_neon();
  player->start(neon != TRY_NOT_ALLOWED);
  __atomic_store_n(&api, player, __ATOMIC_RELEASE);
  ihu_log(L"[video] the player is up after %u ms, NEON %d", GetTickCount() - start, neon);
  int knows_visible = -1; /* what the player was told last; -1: nothing yet */
  DWORD logged_at = GetTickCount();
  for (;;) {
    carry_out_orders(player, &knows_visible);
    follow_the_car(player);
    if (is_visible != knows_visible) {
      knows_visible = is_visible;
      player->command(MEDIA_SET_VISIBLE, knows_visible);
    }
    int wait = player->step();
    publish_state();
    const MediaState *state = latest_state();
    if (neon == TRY_IS_FIRST && state->time > NEON_PROOF_MS) {
      neon = TRY_IS_SAFE;
      neon_is_on_trial = 0;
      first_try_passed(NEON_NOTE);
    }
    log_state(state, &logged_at);
    if (wait > 0) {
      player_sleep((DWORD)wait);
    }
  }
}

/* ---- The other threads ---- */

void player_order(int command, int value, const char *url, const char *headers, int serial) {
  int runs = __atomic_load_n(&thread_runs, __ATOMIC_ACQUIRE);
  if (!embedded_player_entry() || (!runs && command != PLAYER_OPEN)) {
    return;
  }
  if (!runs) {
    is_started = 1;
    thread_runs = 1;
    if (!wake_up.event) {
      signal_init(&wake_up);
    }
    host_thread_start_with_stack(run_player, 0, STACK_SIZE);
  }
  Order *order = order_new(command, value, url, headers, serial);
  if (order) {
    submit(order);
  }
}

void player_set_visible(int now_visible) {
  if (now_visible != is_visible) {
    is_visible = now_visible;
    player_wake();
  }
}

const MediaFrame *player_frame(void) {
  const MediaApi *player = __atomic_load_n(&api, __ATOMIC_ACQUIRE);
  return player && is_visible ? player->frame() : 0;
}

void player_shutdown(void) {
  if (neon_is_on_trial) {
    first_try_undecided(NEON_NOTE);
  }
  audio_shutdown();
}
