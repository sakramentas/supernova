/* SPDX-License-Identifier: MIT
 *
 * The browser as an app of the head unit: what host.cpp calls on the GUI thread (host.h, "the
 * app"). All of these functions return quickly. The work is done by other threads: see
 * app/engine_thread.h, http/request_queue.h and video/video.h.
 */
#include "abi/engine_api.h"
#include "host/app/display.h"
#include "host/app/embedded.h"
#include "host/app/engine_thread.h"
#include "host/app/files.h"
#include "host/app/language.h"
#include "host/host.h"
#include "host/http/request_queue.h"
#include "host/util/wide_strings.h"
#include "host/video/video.h"

enum { NAME_SIZE = 64 };

static wchar_t name[NAME_SIZE] = L"Supernova";

/* The name on the closed tile. A site app has the name of its site. */
const wchar_t *app_name(void) {
  return name;
}

void app_start(void) {
  if (!embedded_engine_entry()) {
    ihu_log(L"[web] this program was not joined with its engine");
  }
  unsigned size = 0;
  char *text = files_read("name.txt", &size);
  wchar_t own_name[NAME_SIZE];
  if (text && wide_from_utf8(own_name, text, NAME_SIZE)) {
    memcpy(name, own_name, sizeof name);
  }
  ihu_free(text);
  language_load();
}

void app_resize(int x, int y, unsigned w, unsigned h, int full, int banner) {
  (void)x;
  (void)y;
  engine_thread_set_place(
      (EnginePlace){.width = (int)w, .height = (int)h, .banner = banner, .is_full_screen = full});
}

void app_touch(int kind, int x, int y) {
  if (kind <= TOUCH_CANCEL && x >= 0 && y >= 0) {
    engine_thread_touch(kind, x, y);
  }
}

int app_frame_pending(void) {
  return display_pending();
}

void app_tick(void) {
  engine_thread_set_visible(1);
}

void app_poll(int unit_is_busy) {
  video_poll(engine_thread_is_visible());
  requests_poll(!unit_is_busy);
  engine_thread_check();
  if (engine_thread_wants_full_screen()) {
    host_request_full_screen();
  }
}

void app_hide(void) {
  engine_thread_set_visible(0);
  engine_thread_wake();
}

int app_draw(unsigned short *pixels, unsigned stride, unsigned lines, int *from, int *to) {
  int has_changed = 0;
  if (display_take(pixels, stride, lines, from, to, &has_changed)) {
    engine_thread_wake(); /* it may draw the next picture now */
  }
  return has_changed;
}

const MediaFrame *app_video_frame(int box[4]) {
  const MediaFrame *frame = video_frame();
  return display_video_place(box) ? frame : 0;
}
