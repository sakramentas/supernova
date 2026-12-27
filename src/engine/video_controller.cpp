// SPDX-License-Identifier: MIT
#include "engine/video_controller.h"

#include <algorithm>
#include <cstring>
#include <initializer_list>

namespace {

constexpr unsigned CONTROLS_SHOWN_MS = 3500;

/* The position changes all the time, but the page hears of it at most this often. */
constexpr int MIN_REPORT_INTERVAL_MS = 250;

/* Until the next look at the player, in milliseconds. */
constexpr int CHECK_CLOSED = 1000;
constexpr int CHECK_OPENING = 20;
constexpr int CHECK_LOADING = 40;
constexpr int CHECK_PLAYING = 100;
constexpr int CHECK_PAUSED = 200;

/* Something has happened that a page wants to know at once. */
bool is_news(const MediaState &before, const MediaState &now) {
  return now.ready != before.ready || now.waiting != before.waiting || now.ended != before.ended ||
         now.error != before.error || now.seeks != before.seeks || now.held != before.held ||
         now.duration != before.duration || now.width != before.width;
}

bool has_moved(const MediaState &before, const MediaState &now) {
  return now.time != before.time || now.buffered != before.buffered;
}

} // namespace

/* ---- orders ---- */

void VideoController::open(const char *url, const char *headers, int node) {
  const bool is_full_screen = video_.is_full_screen; // the next video may follow in full screen
  video_ = {};
  video_.is_open = true;
  video_.is_full_screen = is_full_screen;
  video_.node = node;
  show_controls();
  view_.set_video(node, 0, 0);
  presenter_.request_repaint();
  host_.video_command(0, 0, url, headers, ++serial_);
}

void VideoController::command(int command, int value) {
  if (!video_.is_open) {
    return;
  }
  if (command == MEDIA_CLOSE) {
    close();
    return;
  }
  if (command == VIDEO_SET_VOLUME) {
    video_.is_muted = value == 0;
  }
  host_.video_command(command, value, "", "", serial_);
}

void VideoController::close() {
  if (video_.is_open) {
    host_.video_command(MEDIA_CLOSE, 0, "", "", 0);
  }
  if (video_.is_full_screen) {
    leave_full_screen();
  }
  video_ = {};
  view_.set_video(0, 0, 0);
  shell_.set_video({});
  presenter_.request_repaint();
}

/* ---- full screen ---- */

void VideoController::set_full_screen(bool on) {
  if (video_.is_full_screen == on) {
    return;
  }
  video_.is_full_screen = on;
  show_controls();
  if (on && shell_.has_banner()) {
    host_.request_full_screen();
  }
  input_panel_.close();
  if (on) {
    shell_.set_video_fullscreen(true);
    presenter_.request_full_repaint();
  } else {
    leave_full_screen();
  }
}

void VideoController::leave_full_screen() {
  shell_.set_video_fullscreen(false);
  presenter_.request_full_repaint();
  /* The window may have got another size in the meantime. The page was fitted into all of it then,
   * without the toolbar. */
  page_area_.update();
}

/* As large as possible, in the middle. */
Rect VideoController::full_screen_place() const {
  const int width = window_.width();
  const int height = shell_.page_height();
  /* 16:9 as long as the size is not known */
  const int video_width = video_.state.width ? video_.state.width : 16;
  const int video_height = video_.state.height ? video_.state.height : 9;
  const float scale = std::min((float)width / video_width, (float)height / video_height);

  Rect place;
  place.w = (int)(video_width * scale + .5f);
  place.h = (int)(video_height * scale + .5f);
  place.x = (width - place.w) / 2;
  place.y = shell_.page_top() + (height - place.h) / 2;
  return place;
}

void VideoController::paint_full_screen(int from, int to) {
  const Rect &place = video_.place;
  const int left = std::max(0, place.x);
  const int right = std::min(window_.width(), place.x + place.w);
  for (int y = from; y < to; y++) {
    unsigned short *line = window_.line(y);
    memset(line, 0, (size_t)window_.width() * sizeof *line);
    if (y >= place.y && y < place.y + place.h) {
      std::fill(line + left, line + right, (unsigned short)VIDEO_KEY_COLOR);
    }
  }
  window_.mark_changed(from, to);
}

/* ---- the player's state ---- */

int VideoController::update(unsigned now) {
  if (!video_.is_open) {
    return CHECK_CLOSED;
  }
  MediaState state = {};
  host_.video_state(&state, &video_.driving);
  if (state.serial != serial_) {
    return CHECK_OPENING; // the player has not begun with this one yet
  }

  /* A slow page hears of the position less often, so that it spends at most a sixth of its time
   * with that. */
  const int report_interval = std::max(MIN_REPORT_INTERVAL_MS, 6 * video_.report_cost_ms);
  const bool may_report_position = now - video_.reported_at >= (unsigned)report_interval;
  if (is_news(video_.state, state) || (has_moved(video_.state, state) && may_report_position)) {
    video_.reported_at = now;
    report_state(state);
  }

  if (state.ready < MEDIA_READY_PLAYABLE || state.waiting) {
    return CHECK_LOADING;
  }
  return state.playing ? CHECK_PLAYING : CHECK_PAUSED;
}

void VideoController::report_state(const MediaState &state) {
  video_.state = state;
  if (state.has_video && state.ready) {
    view_.set_video(video_.node, state.width, state.height);
  }
  /* Now that the size of the picture is known, the page may have to be laid out again. */
  const int layout_key = video_.node + state.width;
  if (view_.laid_out_video != layout_key) {
    view_.laid_out_video = layout_key;
    view_.layout();
    presenter_.request_repaint();
  }

  const unsigned started_at = host_.ticks();
  JSContext *context = script_.context();
  JSValue values = JS_NewArray(context);
  uint32_t count = 0;
  for (int value : {state.ready, state.playing, state.waiting, state.ended, state.error,
                    state.width, state.height, state.duration, state.time, state.buffered,
                    state.has_audio, state.has_video, state.seeks, state.held}) {
    JS_SetPropertyUint32(context, values, count++, JS_NewInt32(context, value));
  }
  script_.call("videoStateChanged", {values});
  video_.report_cost_ms = (int)(host_.ticks() - started_at);
}

/* ---- the controls ---- */

void VideoController::show_controls() {
  video_.controls_wanted = true;
  video_.controls_wanted_at = host_.ticks();
}

void VideoController::hide_controls() {
  video_.controls_wanted = false;
}

bool VideoController::are_controls_shown(unsigned now) const {
  return video_.controls_wanted && now - video_.controls_wanted_at < CONTROLS_SHOWN_MS;
}

/* Finds out where the video is now. Returns false if the page does not show it. */
bool VideoController::find_place(VideoState *controls) {
  if (video_.is_full_screen) {
    video_.place = full_screen_place();
    controls->controls = true;
    return true;
  }
  int box[4] = {}; // x, y, width, height in the page's part of the window
  if (!video_.node || !view_.video_rect(box, &controls->controls, &controls->audio_only)) {
    return false;
  }
  video_.place = {box[0], shell_.page_top() + box[1], box[2], box[3]};
  return true;
}

void VideoController::update_controls(unsigned now) {
  VideoState controls;
  video_.has_picture_place = false;
  if (video_.is_open && find_place(&controls)) {
    const MediaState &state = video_.state;
    const Rect &place = video_.place;
    const int page_top = shell_.page_top();
    const int page_bottom = page_top + shell_.visible_page_lines();
    const bool is_live = state.duration < 0 && state.ready;

    video_.has_picture_place = !controls.audio_only;
    controls.box = place;
    controls.present = place.y < page_bottom && place.y + place.h > page_top;
    controls.fullscreen = video_.is_full_screen;
    controls.recently_touched = are_controls_shown(now);
    controls.paused = !state.playing || state.error;
    controls.waiting = state.waiting && !state.error;
    controls.muted = video_.is_muted;
    controls.time = state.time / 1000;
    controls.duration = is_live ? -1 : state.duration / 1000;
    controls.error = state.error;
    controls.driving = state.has_video ? video_.driving : 0;
  }
  shell_.set_video(controls);
}

/* ---- where ---- */

int VideoController::picture_rect(int rect[4]) const {
  if (!video_.has_picture_place || !video_.state.has_video) {
    return 0;
  }
  rect[0] = video_.place.x;
  rect[1] = video_.place.y;
  rect[2] = video_.place.w;
  rect[3] = video_.place.h;
  return 1;
}

bool VideoController::overlaps_lines(int from, int to) const {
  return to > video_.place.y && from < video_.place.y + video_.place.h;
}
