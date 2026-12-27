/* SPDX-License-Identifier: MIT
 *
 * See audio.h.
 *
 * The player writes into a ring. A thread of its own hands the samples on to the loudspeaker in
 * small blocks and keeps the clock. It is more important than the thread that draws: it needs very
 * little time, but it needs it at once, or there is a gap in the sound.
 *
 * There are no locks. Each value has one writer:
 *   the player's thread   written_samples (except during a restart), is_running, the wishes
 *                         (but any thread sets the volume)
 *   the sound thread      played_samples, and everything in `thread`
 * All counts of samples start at 0 with audio_open.
 */
#include "host/audio.h"

#include "host/audio/car_sound.h"
#include "host/audio/loudspeaker.h"
#include "host/host.h"

enum {
  RING_SAMPLES = 65536,
  CLOCK_RATE = 48000, /* where there is no sound */
  FULL_VOLUME = 256,
  VOLUME_SHIFT = 8, /* the same as a division by FULL_VOLUME, but quick */
  THREAD_STACK = 64 << 10,

  WORK_PAUSE_MS = 5, /* between two looks at the loudspeaker */
  IDLE_PAUSE_MS = 15,
  RELEASE_AFTER_MS = 5000,   /* so long in pause, and other programs may have the loudspeaker */
  GIVE_BACK_AFTER_MS = 3000, /* so long without a film, and the car gets its sound back */

  RESTART_WAIT_MS = 1500, /* asking the car for its sound takes up to a second */
  SHUTDOWN_WAIT_MS = 500,
};

static short ring[RING_SAMPLES * 2];
static volatile unsigned written_samples;
static volatile unsigned played_samples;
volatile int audio_underruns[2];

/* The wishes of the player */
static volatile int rate = CLOCK_RATE;
static volatile int is_silent = 1; /* only the clock is wanted */
static volatile int is_running;
static volatile int is_closed; /* there is no film */
static volatile int volume = FULL_VOLUME;

/* The car's sound: the thread sets them, the player's side clears them. */
static volatile int was_taken;
static volatile int was_returned;

/* audio_open counts up the first, the thread follows with the second when it has started anew. */
static volatile int restarts_wanted;
static volatile int restarts_done;

static volatile enum { STAY, LEAVE, HAS_LEFT } thread_exit;

static struct {
  unsigned given;        /* samples that the loudspeaker has got */
  unsigned finished;     /* samples in blocks that are over */
  int no_loudspeaker;    /* it does not open, or it does not play */
  DWORD last_look;       /* when the clock was last moved on */
  unsigned milli_sample; /* thousandths of a sample that are left over from that */
  DWORD last_busy;
} thread;

static unsigned load_written(void) {
  return __atomic_load_n(&written_samples, __ATOMIC_ACQUIRE);
}

static void store_played(unsigned samples) {
  __atomic_store_n(&played_samples, samples, __ATOMIC_RELEASE);
}

/* ---- the sound thread ---- */

static void restart(void) {
  int wanted = restarts_wanted;
  if (loudspeaker_is_open()) {
    int is_clean = loudspeaker_discard();
    if (!is_clean || loudspeaker_rate() != rate) {
      loudspeaker_close();
    }
  }
  thread.given = 0;
  thread.finished = 0;
  thread.milli_sample = 0;
  thread.no_loudspeaker = 0;
  written_samples = 0;
  played_samples = 0;
  __atomic_store_n(&restarts_done, wanted, __ATOMIC_RELEASE);
  thread.last_look = GetTickCount();
}

static void copy_from_ring(short *to, unsigned start, unsigned count) {
  int gain = volume;
  for (unsigned i = 0; i < count; i++) {
    const short *sample = &ring[(start + i) % RING_SAMPLES * 2];
    to[2 * i] = (short)(sample[0] * gain >> VOLUME_SHIFT);
    to[2 * i + 1] = (short)(sample[1] * gain >> VOLUME_SHIFT);
  }
}

/* Gives the loudspeaker one more block. Returns 0 if there is nothing to give, or no need. */
static int feed_loudspeaker(void) {
  int queued = loudspeaker_queued_blocks();
  unsigned limit = loudspeaker_block_limit();
  unsigned samples = load_written() - thread.given;
  if (samples > limit) {
    samples = limit;
  }
  if (samples == 0 || queued >= LOUDSPEAKER_BLOCKS) {
    return 0;
  }
  if (samples < limit && queued > 1) {
    return 0; /* a short block only when silence is near */
  }
  copy_from_ring(loudspeaker_next_block(), thread.given, samples);
  if (!loudspeaker_play(samples)) {
    thread.no_loudspeaker = 1;
    return 0;
  }
  thread.given += samples;
  return 1;
}

static void play(void) {
  if (is_running) {
    if (loudspeaker_queued_blocks() == 0 && thread.given) {
      int came_too_late = load_written() != thread.given;
      audio_underruns[came_too_late]++;
    }
    while (feed_loudspeaker()) {
    }
  }
  unsigned played = thread.finished + loudspeaker_block_progress();
  if (loudspeaker_is_stuck()) {
    ihu_log(L"[sound] a block does not end: going on without sound");
    thread.no_loudspeaker = 1;
  }
  if ((int)(played - played_samples) > 0) { /* the clock never goes back */
    store_played(played);
  }
}

/* Without a loudspeaker the time goes on all the same, so that the picture does not stand still. */
static void run_clock(DWORD elapsed_ms) {
  loudspeaker_close();
  thread.milli_sample += elapsed_ms * (unsigned)rate;
  unsigned played = played_samples + thread.milli_sample / 1000;
  thread.milli_sample %= 1000;
  unsigned written = load_written();
  if (!is_silent && (int)(played - written) > 0) {
    played = written; /* what has not been written cannot have been heard */
  }
  thread.given = played;
  thread.finished = played;
  store_played(played);
}

/* A film with its volume at 0 leaves the radio alone. */
static int wants_loudspeaker(void) {
  return is_running && !is_silent && volume > 0 && !thread.no_loudspeaker && !was_taken;
}

static int open_loudspeaker(void) {
  unsigned device = car_sound_request();
  return loudspeaker_open(rate, device) ||
         (device != CAR_SOUND_ANY_DEVICE && loudspeaker_open(rate, CAR_SOUND_ANY_DEVICE));
}

/* The radio has been switched on, for example, or a call has come. */
static void follow_the_car(DWORD now) {
  if (car_sound_was_taken()) {
    loudspeaker_close();
    was_returned = 0;
    __atomic_store_n(&was_taken, 1, __ATOMIC_RELEASE);
    car_sound_give_back();
  } else if (is_closed && now - thread.last_busy > GIVE_BACK_AFTER_MS) {
    loudspeaker_close();
    car_sound_give_back();
  }
  if (car_sound_was_returned()) {
    was_returned = 1;
  }
}

static DWORD sound_thread(void *unused) {
  (void)unused;
  thread.last_look = GetTickCount();
  thread.last_busy = thread.last_look;
  while (thread_exit == STAY) {
    if (restarts_done != restarts_wanted) {
      restart();
      continue;
    }
    DWORD now = GetTickCount();
    thread.finished += loudspeaker_collect();
    follow_the_car(now);
    if (!loudspeaker_is_open() && wants_loudspeaker()) {
      thread.no_loudspeaker = !open_loudspeaker();
      now = GetTickCount();
    }
    if (loudspeaker_is_open() && !thread.no_loudspeaker) {
      play();
    } else if (is_running) {
      run_clock(now - thread.last_look);
    }
    thread.last_look = now;

    int is_busy = is_running || loudspeaker_queued_blocks() > 0;
    if (is_busy) {
      thread.last_busy = now;
    } else if (now - thread.last_busy > RELEASE_AFTER_MS) {
      loudspeaker_close();
    }
    Sleep(is_busy ? WORK_PAUSE_MS : IDLE_PAUSE_MS);
  }
  loudspeaker_close();
  car_sound_give_back();
  thread_exit = HAS_LEFT;
  return 0;
}

/* ---- the player's side ---- */

void audio_open(int wanted_rate) {
  static int is_started;
  is_running = 0;
  is_closed = 0;
  is_silent = wanted_rate == 0;
  rate = wanted_rate ? wanted_rate : CLOCK_RATE;
  __atomic_add_fetch(&restarts_wanted, 1, __ATOMIC_RELEASE);
  if (!is_started) {
    is_started = 1;
    if (!host_thread_start_with_priority(sound_thread, 0, THREAD_STACK,
                                         HOST_PRIORITY_ABOVE_NORMAL)) {
      return;
    }
  }
  for (int ms = 0; ms < RESTART_WAIT_MS; ms += 2) {
    if (__atomic_load_n(&restarts_done, __ATOMIC_ACQUIRE) == restarts_wanted) {
      return;
    }
    Sleep(2);
  }
}

/* One full set of blocks always stays free in the ring. */
int audio_space(void) {
  int waiting = (int)(written_samples - audio_played());
  int space = RING_SAMPLES - LOUDSPEAKER_BLOCKS * LOUDSPEAKER_BLOCK_SAMPLES - waiting;
  return space > 0 ? space : 0;
}

void audio_write(const short *left_right, int samples) {
  for (int i = 0; i < samples; i++) {
    unsigned place = (written_samples + (unsigned)i) % RING_SAMPLES;
    ring[place * 2] = left_right[2 * i];
    ring[place * 2 + 1] = left_right[2 * i + 1];
  }
  __atomic_store_n(&written_samples, written_samples + (unsigned)samples, __ATOMIC_RELEASE);
}

void audio_run(int on) {
  is_running = on;
}

unsigned audio_played(void) {
  return __atomic_load_n(&played_samples, __ATOMIC_ACQUIRE);
}

void audio_set_volume(int wanted) {
  if (wanted < 0) {
    wanted = 0;
  }
  if (wanted > FULL_VOLUME) {
    wanted = FULL_VOLUME;
  }
  volume = wanted;
}

AudioNews audio_news(void) {
  if (__atomic_load_n(&was_taken, __ATOMIC_ACQUIRE)) {
    return AUDIO_WAS_TAKEN;
  }
  return __atomic_exchange_n(&was_returned, 0, __ATOMIC_ACQ_REL) ? AUDIO_WAS_RETURNED
                                                                 : AUDIO_NO_NEWS;
}

void audio_accept_loss(void) {
  __atomic_store_n(&was_taken, 0, __ATOMIC_RELEASE);
}

void audio_close(void) {
  is_running = 0;
  is_closed = 1;
}

void audio_shutdown(void) {
  if (!restarts_wanted) {
    return; /* there has never been a sound thread */
  }
  is_running = 0;
  thread_exit = LEAVE;
  for (int ms = 0; ms < SHUTDOWN_WAIT_MS && thread_exit == LEAVE; ms += 5) {
    Sleep(5);
  }
}
