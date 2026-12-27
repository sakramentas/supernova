/* SPDX-License-Identifier: MIT */
#include "host/app/display.h"
#include "host/host.h"

typedef struct VideoPlace {
  int box[4]; /* x, y, w, h */
  int is_there;
} VideoPlace;

static unsigned short picture[SCREEN_W * SCREEN_H];
static int first_line; /* the lines that are new */
static int end_line;
static VideoPlace video; /* belongs to the picture */

/* 1: the picture is the GUI thread's; 0: it is the engine's */
static volatile int is_ready;

static VideoPlace taken_video; /* the GUI thread's own */

int display_pending(void) {
  return __atomic_load_n(&is_ready, __ATOMIC_ACQUIRE);
}

int display_draw(const EngineApi *engine) {
  if (display_pending()) {
    return 0;
  }
  int from = 0;
  int to = 0;
  VideoPlace place = {{0}, 0};
  int has_changed = engine->draw(picture, SCREEN_W, &from, &to);
  place.is_there = engine->video_rect(place.box);
  int video_has_moved = memcmp(&place, &video, sizeof place) != 0;
  if (!has_changed && !video_has_moved) {
    return 1;
  }
  video = place;
  first_line = has_changed ? from : 0;
  end_line = has_changed ? to : 0;
  __atomic_store_n(&is_ready, 1, __ATOMIC_RELEASE);
  return 1;
}

int display_take(unsigned short *pixels, unsigned stride, unsigned lines, int *from, int *to,
                 int *has_changed) {
  if (!__atomic_load_n(&is_ready, __ATOMIC_ACQUIRE)) {
    return 0;
  }
  *from = first_line;
  *to = end_line < (int)lines ? end_line : (int)lines;
  int has_lines = *from < *to;
  if (stride == SCREEN_W && has_lines) {
    size_t start = (size_t)*from * SCREEN_W;
    size_t count = (size_t)(*to - *from) * SCREEN_W;
    memcpy(pixels + start, picture + start, count * sizeof *pixels);
  }
  int video_has_moved = memcmp(&taken_video, &video, sizeof video) != 0;
  taken_video = video;
  *has_changed = has_lines || video_has_moved;
  __atomic_store_n(&is_ready, 0, __ATOMIC_RELEASE);
  return 1;
}

int display_video_place(int place[4]) {
  memcpy(place, taken_video.box, sizeof taken_video.box);
  return taken_video.is_there;
}
