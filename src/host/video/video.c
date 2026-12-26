/* SPDX-License-Identifier: MIT */
#include "host/video/video.h"
#include "abi/engine_api.h"
#include "host/audio.h"
#include "host/car/car.h"
#include "host/video/first_try.h"
#include "host/video/player.h"

/* car_driving_state, and the second result of video_state */
enum { DRIVING_UNKNOWN = -1, DRIVING_NO = 0, DRIVING_YES = 1 };

/* When the car's messages have been heard for so long without a crash, they are safe. */
enum { CAR_PROOF_MS = 5000 };

static const wchar_t CAR_NOTE[] = L"drive.txt";

static volatile int driving = DRIVING_UNKNOWN; /* as the engine sees it */
static volatile int parked_is_confirmed;       /* a person says so */
static int car_is_on_trial;                    /* its note says that it is being tried */

/* ---- The engine's thread ---- */

void video_command(int command, int value, const char *url, const char *headers, int serial) {
  switch (command) {
  case VIDEO_SET_VOLUME:
    audio_set_volume(value);
    return;
  case VIDEO_CONFIRM_PARKED:
    ihu_log(L"[video] a person says that the car is parked");
    parked_is_confirmed = 1;
    return;
  default:
    player_order(command, value, url, headers, serial);
  }
}

void video_state(MediaState *state, int *driving_now) {
  player_state(state);
  *driving_now = driving;
}

/* ---- The GUI thread ---- */

/* Begins to listen to the car when the first video is opened. */
static void listen_to_car(void) {
  static int has_begun;
  static DWORD begun_at;
  if (!has_begun) {
    has_begun = 1;
    begun_at = GetTickCount();
    FirstTry car = first_try_begin(CAR_NOTE);
    if (car != TRY_NOT_ALLOWED) {
      car_watch_start();
    }
    car_is_on_trial = car == TRY_IS_FIRST;
  }
  if (car_is_on_trial && GetTickCount() - begun_at > CAR_PROOF_MS) {
    car_is_on_trial = 0;
    first_try_passed(CAR_NOTE);
  }
}

static int ask_car(void) {
  static int logged = -2; /* no state has this number */
  int level = 0;
  int state = car_driving_state(&level);
  if (state != logged) {
    ihu_log(L"[video] the car says: %d, level %d", state, level);
    logged = state;
  }
  return state;
}

void video_poll(int is_shown) {
  if (!player_is_started()) {
    return;
  }
  listen_to_car();
  int state = ask_car();
  if (!is_shown || state == DRIVING_YES) {
    parked_is_confirmed = 0; /* the next time somebody has to look again */
  }
  if (state == DRIVING_UNKNOWN && parked_is_confirmed) {
    state = DRIVING_NO;
  }
  driving = state;
  player_set_visible(is_shown && state == DRIVING_NO);
}

const MediaFrame *video_frame(void) {
  return player_frame();
}

int video_is_open(void) {
  return player_is_showing_video();
}

void video_shutdown(void) {
  if (!player_is_started()) {
    return;
  }
  if (car_is_on_trial) {
    first_try_undecided(CAR_NOTE);
  }
  player_shutdown();
  car_watch_stop();
}
