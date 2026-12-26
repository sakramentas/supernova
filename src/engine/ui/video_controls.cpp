// SPDX-License-Identifier: MIT
#include "engine/ui/video_controls.h"
#include "abi/engine_api.h"
#include "engine/ui/theme.h"
#include <algorithm>
#include <cstdio>

namespace {

constexpr uint32_t BLACK = 0xff000000;
constexpr uint32_t PLATE = theme::MIDNIGHT; // behind the buttons
constexpr uint32_t TRACK = 0xff3a3548;
constexpr uint32_t HOLE = 0xff080408; // becomes VIDEO_KEY_COLOR in 16 bits
static_assert(((HOLE >> 8 & 0xf800) | (HOLE >> 5 & 0x07e0) | (HOLE >> 3 & 0x1f)) == VIDEO_KEY_COLOR,
              "the video would not be seen");

constexpr int BAR_HEIGHT = 64;
constexpr int BIG_BUTTON = 92, STEP_BUTTON = 76;
constexpr int STEP_SECONDS = 10;

// The time line's track lies between the two times.
constexpr float TRACK_LEFT = 92, TRACK_RIGHT = 88;

std::string format_time(int seconds) {
  char text[24];
  if (seconds >= 3600) {
    snprintf(text, sizeof text, "%d:%02d:%02d", seconds / 3600, seconds / 60 % 60, seconds % 60);
  } else {
    snprintf(text, sizeof text, "%d:%02d", seconds / 60, seconds % 60);
  }
  return text;
}

bool same_but_time(const VideoState &a, const VideoState &b) {
  return a.box == b.box && a.present == b.present && a.audio_only == b.audio_only &&
         a.fullscreen == b.fullscreen && a.controls == b.controls &&
         a.recently_touched == b.recently_touched && a.paused == b.paused &&
         a.waiting == b.waiting && a.muted == b.muted && a.duration == b.duration &&
         a.error == b.error && a.driving == b.driving;
}

} // namespace

/* ---- state and layout ---- */

void VideoControls::set_state(const VideoState &state, int window_width, int window_height,
                              int page_top, int page_bottom) {
  window_width_ = window_width;
  window_height_ = window_height;
  if (same_but_time(state, state_)) {
    if (state.time != state_.time && stale_ == Stale::Nothing) {
      stale_ = Stale::TimeLine;
    }
    state_ = state;
    return;
  }
  restore_page(page_top, page_bottom);
  state_ = state;
  stale_ = Stale::All;
  lay_out();
}

// The old buttons go.
void VideoControls::restore_page(int page_top, int page_bottom) {
  if (!state_.present || items_.empty() || !restore_page_lines) {
    return;
  }
  int from = page_bottom, to = page_top;
  for (const Item &item : items_) {
    from = std::min(from, item.rect.y);
    to = std::max(to, item.rect.bottom());
  }
  from = std::max(from, page_top);
  to = std::min(to, page_bottom);
  if (from < to) {
    restore_page_lines(from, to);
  }
}

bool VideoControls::asks_if_parked() const {
  return state_.driving < 0 && !state_.paused && !state_.audio_only && state_.box.h >= 120;
}

void VideoControls::lay_out() {
  items_.clear();
  pressed_ = -1;
  const VideoState &s = state_;
  if (!s.present) {
    return;
  }
  const int left = std::max(0, s.box.x), right = std::min(window_width_, s.box.right());
  const int center_x = (left + right) / 2;
  const int free_below = s.fullscreen ? window_height_ - s.box.bottom() : 0;
  const bool below = free_below >= 160; // the buttons need not cover the video
  const bool roomy = s.box.h >= 210 && right - left >= 320;

  if (s.audio_only) {
    add_bar(left, right, s.box.y + (s.box.h - BAR_HEIGHT) / 2, true);
    return;
  }
  if (s.controls && (s.recently_touched || s.paused || s.waiting || s.error)) {
    if (below) {
      add_bar(left, right, s.box.bottom() + 10, false);
      int room = free_below - 74;
      add_big_buttons(center_x, s.box.bottom() + 74 + std::min(48, room / 2));
    } else {
      bool big = roomy && !asks_if_parked();
      add_bar(left, right, s.box.bottom() - BAR_HEIGHT, !big);
      if (big) {
        add_big_buttons(center_x, s.box.y + s.box.h / 2 - 8);
      }
    }
  }
  if (s.box.h < 60) {
    return;
  }
  const std::string text = notice();
  if (!text.empty()) {
    int width = std::min(right - left, (int)text_width(text, 21) + 44);
    items_.push_back({Part::Notice,
                      {center_x - width / 2, s.box.y + std::min(14, s.box.h / 8), width, 46},
                      text,
                      false});
  }
  if (asks_if_parked()) {
    items_.push_back({Part::ConfirmParked,
                      {center_x - 150, s.box.y + s.box.h / 2 - 32, 300, 64},
                      "The car is parked",
                      false});
  }
}

void VideoControls::add_bar(int left, int right, int y, bool with_play) {
  if (with_play) {
    items_.push_back({Part::PlayPause, {left, y, 68, BAR_HEIGHT}, "", false});
    left += 68;
  }
  if (!state_.audio_only) {
    right -= 64;
    items_.push_back({Part::FullScreen, {right, y, 64, BAR_HEIGHT}, "", false});
  }
  if (right - left > 260) {
    right -= 60;
    items_.push_back({Part::Mute, {right, y, 60, BAR_HEIGHT}, "", false});
  }
  items_.push_back({Part::TimeLine, {left, y, right - left, BAR_HEIGHT}, "", false});
}

void VideoControls::add_big_buttons(int center_x, int center_y) {
  auto add = [&](Part part, int x, int size) {
    items_.push_back({part, {x - size / 2, center_y - size / 2, size, size}, "", false});
  };
  add(Part::BigPlayPause, center_x, BIG_BUTTON);
  if (state_.duration > 0) {
    constexpr int DISTANCE = 112;
    add(Part::Rewind, center_x - DISTANCE, STEP_BUTTON);
    add(Part::Forward, center_x + DISTANCE, STEP_BUTTON);
  }
}

std::string VideoControls::notice() const {
  if (state_.driving > 0) {
    return "While the car moves, only the sound plays";
  }
  if (asks_if_parked()) {
    return "The picture is only for a parked car";
  }
  switch (state_.error) {
  case MEDIA_ERROR_NETWORK:
    return "The video did not arrive. Tap to try again";
  case MEDIA_ERROR_DECODE:
    return "The video is damaged";
  case MEDIA_ERROR_UNSUPPORTED:
    return "This kind of video does not play here";
  }
  return state_.waiting ? "Loading…" : "";
}

/* ---- touch ---- */

bool VideoControls::contains(int x, int y) const {
  if (!state_.present) {
    return false;
  }
  if (state_.fullscreen || (state_.controls && state_.box.contains(x, y))) {
    return true;
  }
  return std::any_of(items_.begin(), items_.end(), [&](const Item &item) {
    return item.part != Part::Notice && item.rect.contains(x, y);
  });
}

bool VideoControls::press(int x, int y) {
  pressed_ = -1;
  for (size_t i = 0; i < items_.size(); i++) {
    if (items_[i].part != Part::Notice && items_[i].rect.contains(x, y)) {
      pressed_ = (int)i;
    }
  }
  if (pressed_ < 0) {
    return false;
  }
  Item &item = items_[(size_t)pressed_];
  item.stale = true;
  if (item.part != Part::TimeLine || state_.duration <= 0) {
    return false;
  }
  scrub_time_ = time_at(x);
  return true;
}

void VideoControls::move(int x) {
  if (scrub_time_ < 0) {
    return;
  }
  scrub_time_ = time_at(x);
  if (stale_ == Stale::Nothing) {
    stale_ = Stale::TimeLine;
  }
}

void VideoControls::cancel() {
  if (pressed_ >= 0) {
    items_[(size_t)pressed_].stale = true;
  }
  pressed_ = scrub_time_ = -1;
}

bool VideoControls::release(int x, int y) {
  if (pressed_ < 0) {
    return false;
  }
  const Item item = items_[(size_t)pressed_]; // a copy: the command may change the layout
  const int wanted_time = scrub_time_;
  cancel();
  if (wanted_time >= 0) {
    state_.time = wanted_time;
    on_command("seek", (float)wanted_time);
    return true;
  }
  if (!item.rect.contains(x, y)) {
    return true; // the finger has left the button: it was not meant
  }
  switch (item.part) {
  case Part::PlayPause:
  case Part::BigPlayPause:
    on_command("play", 0);
    break;
  case Part::Rewind:
    on_command("step", -STEP_SECONDS);
    break;
  case Part::Forward:
    on_command("step", STEP_SECONDS);
    break;
  case Part::Mute:
    on_command("mute", 0);
    break;
  case Part::FullScreen:
    on_command("solo", 0);
    break;
  case Part::ConfirmParked:
    on_command("allow", 0);
    break;
  case Part::TimeLine:
  case Part::Notice:
    break;
  }
  return true;
}

int VideoControls::time_at(int x) const {
  for (const Item &item : items_) {
    if (item.part == Part::TimeLine) {
      float left = item.rect.x + TRACK_LEFT, right = item.rect.right() - TRACK_RIGHT;
      float share = (x - left) / std::max(1.f, right - left);
      return (int)(std::max(0.f, std::min(1.f, share)) * std::max(0, state_.duration));
    }
  }
  return 0;
}

/* ---- painting ---- */

void VideoControls::paint(Painter &painter) {
  for (size_t i = 0; i < items_.size(); i++) {
    Item &item = items_[i];
    bool time_has_changed = stale_ == Stale::TimeLine && item.part == Part::TimeLine;
    if (stale_ == Stale::All || item.stale || time_has_changed) {
      paint_item(painter, item, pressed_ == (int)i);
    }
    item.stale = false;
  }
  stale_ = Stale::Nothing;
}

// What the corners of a round button show.
uint32_t VideoControls::background_of(const Item &item) const {
  if (state_.audio_only) {
    return PLATE;
  }
  int x = item.rect.x + item.rect.w / 2, y = item.rect.y + item.rect.h / 2;
  return state_.box.contains(x, y) ? HOLE : BLACK;
}

void VideoControls::paint_item(Painter &painter, const Item &item, bool pressed) const {
  const Rect &r = item.rect;
  auto round_button = [&] {
    painter.round_rect(r.x + 2.f, r.y + 2.f, r.w - 4.f, r.h - 4.f, r.h / 2.f - 2,
                       pressed ? theme::PRESSED : PLATE);
  };
  auto centered_text = [&](const std::string &text, float size) {
    painter.text(r.center_x() - text_width(text, size, true) / 2, r.center_y() + 8, text, size,
                 theme::TEXT, true);
  };

  switch (item.part) {
  case Part::BigPlayPause:
    painter.begin(r, background_of(item));
    round_button();
    painter.icon(state_.paused ? Icon::Play : Icon::Pause, r.center_x() + (state_.paused ? 2 : 0),
                 r.center_y(), theme::TEXT);
    painter.end();
    break;
  case Part::Rewind:
  case Part::Forward:
    painter.begin(r, background_of(item));
    round_button();
    centered_text(item.part == Part::Rewind ? "−10" : "+10", 23);
    painter.end();
    break;
  case Part::Notice:
    painter.begin(r, background_of(item));
    painter.round_rect((float)r.x, (float)r.y, (float)r.w, (float)r.h, 12, PLATE);
    painter.text(r.x + 22.f, r.center_y() + 8, item.text, 21, theme::TEXT, false, r.right() - 8);
    painter.end();
    break;
  case Part::ConfirmParked:
    painter.begin(r, background_of(item));
    if (pressed) {
      painter.round_rect((float)r.x, (float)r.y, (float)r.w, (float)r.h, 14, theme::PRESSED);
    } else {
      painter.gradient_rect((float)r.x, (float)r.y, (float)r.w, (float)r.h, 14, (float)r.x,
                            (float)r.w);
    }
    centered_text(item.text, 23);
    painter.end();
    break;
  case Part::PlayPause:
  case Part::Mute:
  case Part::FullScreen:
  case Part::TimeLine:
    paint_bar_item(painter, item, pressed);
    break;
  }
}

void VideoControls::paint_bar_item(Painter &painter, const Item &item, bool pressed) const {
  const Rect &r = item.rect;
  bool on_black = state_.fullscreen && background_of(item) == BLACK;
  painter.begin(r, on_black ? BLACK : PLATE);
  if (item.part == Part::TimeLine) {
    paint_time_line(painter, r);
    painter.end();
    return;
  }
  if (pressed) {
    painter.round_rect(r.x + 5.f, r.y + 5.f, r.w - 10.f, r.h - 10.f, 12, theme::PRESSED);
  }
  Icon icon = state_.paused ? Icon::Play : Icon::Pause;
  if (item.part == Part::Mute) {
    icon = state_.muted ? Icon::Muted : Icon::Sound;
  } else if (item.part == Part::FullScreen) {
    icon = state_.fullscreen ? Icon::LeaveFullScreen : Icon::EnterFullScreen;
  }
  painter.icon(icon, r.center_x(), r.center_y(), theme::TEXT);
  painter.end();
}

void VideoControls::paint_time_line(Painter &painter, const Rect &r) const {
  constexpr float TEXT_SIZE = 20;
  const float middle = r.center_y(), base = middle + 7;
  const bool scrubbing = scrub_time_ >= 0;
  const int time = scrubbing ? scrub_time_ : state_.time;
  const std::string time_text = format_time(time);
  painter.text(r.x + 72 - text_width(time_text, TEXT_SIZE), base, time_text, TEXT_SIZE,
               theme::TEXT);

  const float left = r.x + TRACK_LEFT, right = r.right() - TRACK_RIGHT;
  if (state_.duration < 0) {
    painter.round_rect(left, middle - 6, 12, 12, 6, theme::LIVE);
    painter.text(left + 20, base, "live", TEXT_SIZE, theme::TEXT_MUTED, false, r.right());
    return;
  }
  if (right > left + 20) {
    float share = state_.duration > 0 ? std::min(1.f, (float)time / state_.duration) : 0;
    float position = left + (right - left) * share, knob = scrubbing ? 13.f : 9.f;
    painter.round_rect(left, middle - 3, right - left, 6, 3, TRACK);
    painter.gradient_rect(left, middle - 3, std::max(6.f, position - left), 6, 3, left,
                          right - left);
    painter.round_rect(position - knob, middle - knob, 2 * knob, 2 * knob, knob, theme::TEXT);
  }
  if (state_.duration > 0) {
    painter.text(right + 12, base, format_time(state_.duration), TEXT_SIZE, theme::TEXT_MUTED,
                 false, r.right());
  }
}
