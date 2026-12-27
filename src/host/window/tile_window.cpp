// SPDX-License-Identifier: MIT
//
// See tile_window.h. Based on host.cpp of AYastrebov's sensus-apps (MIT); what the HMI expects was
// learnt from the projects named in hmi.cpp.
#include "host/window/tile_window.h"

#include "host/host.h"
#include "host/screen/screen.h"
#include "host/system/watchdog.h"
#include "host/window/hmi.h"

// The classes with virtual destructors need these. Our Qt objects live as long as the process, so
// nothing is ever deleted.
void operator delete(void *) noexcept {}

void operator delete(void *, unsigned int) noexcept {}

namespace {

// Housekeeping still runs every 20 ms. Frames can also be consumed on a Qt swap or on
// the intervening tick, so presentation is independent of the housekeeping clock.
constexpr int TICK_MS = 10;
constexpr int BEATS_PER_SECOND = 50;

// The unit may settle the place of the tile a little after its signal. So for six seconds the
// place is asked for again, about four times a second.
constexpr int SETTLING_BEATS = 6 * BEATS_PER_SECOND;
constexpr int LAYOUT_CHECK_BEATS = 12;

// Shown for two seconds and nothing drawn: the window is hidden and shown again.
constexpr int BLANK_BEATS = 2 * BEATS_PER_SECOND;
constexpr int BLANK_BEATS_MAX = 10 * BEATS_PER_SECOND; // after that it settles no more

// So long we wait for Qt to show a picture before we make the next one anyway
constexpr int WAITING_BEATS_MAX = BEATS_PER_SECOND;

// At most one line about the frames in this time
constexpr unsigned FRAME_LOG_PAUSE_MS = 10000;

bool is_visible_state(unsigned state) {
  return state == TILE_OPEN || state == TILE_FULL_SCREEN;
}

// Over the top of the open tile the unit takes the touches: there is room for a title, but not for
// anything to press. Returns the number of these lines.
int banner_height(const Layout &layout) {
  bool has_banner =
      layout.state == TILE_OPEN && layout.free_y > layout.y && layout.free_y < layout.y + layout.h;
  return has_banner ? layout.free_y - layout.y : 0;
}

void log_failed_connection(const char *signal) {
  wchar_t text[64];
  int length = 0;
  while (signal[length] && length < 63) {
    text[length] = signal[length];
    length++;
  }
  text[length] = 0;
  ihu_log(L"[host] NOT connected: %s", text);
}

// The digits in front of the names are what Qt's macros SIGNAL ("2") and SLOT ("1") add.
void connect_slot(void *sender, const char *signal, TileWindow *receiver, const char *slot,
                  Qt::ConnectionType type = Qt::AutoConnection) {
  QMetaObject::Connection connection =
      QObject::connect(static_cast<QObject *>(sender), signal, receiver, slot, type);
  if (!connection.d) {
    log_failed_connection(signal);
  }
}

} // namespace

TileWindow::TileWindow(QQuickView *view) : QObject(nullptr), view_(view) {
  init_meta_object();
}

void TileWindow::connect_signals(bool draws) {
  if (draws) {
    // Direct: it has to run while Qt's OpenGL context is current.
    connect_slot(view_, "2afterRendering()", this, "1after_rendering()", Qt::DirectConnection);
  }
  connect_slot(view_, "2frameSwapped()", this, "1frame_swapped()");
  if (hmi_is_available()) {
    connect_slot(hmi_signal_source(), "2notifyWillSetWidgetState()", this, "1will_change_state()");
    connect_slot(hmi_signal_source(), "2notifyDidSetWidgetState()", this, "1did_change_state()");
  }
}

void TileWindow::connect_touches() {
  connect_slot(view_->rootObject(), "2touched(int,int,int)", this, "1touched(int,int,int)");
}

void TileWindow::begin() {
  if (hmi_is_available()) {
    follow_layout();
  } else {
    apply_layout({0, 0, SCREEN_W, SCREEN_H, 0, 0, TILE_FULL_SCREEN});
  }
  settling_beats_ = SETTLING_BEATS;
  startTimer(TICK_MS, Qt::CoarseTimer);
  watchdog_start();
}

// ---- the signals ----

// A change of place begins, or it is only a swipe. We agree, and stay visible until it is known how
// it ends.
void TileWindow::will_change_state() {
  state_is_changing_ = true;
  description_ = Description::UNKNOWN;
  settling_beats_ = SETTLING_BEATS;
  watchdog_set_on_screen(true);
  hmi_accept_change();
}

// The answer goes out at once: if we waited for a new frame first, the unit's spinner would stay
// on the screen.
void TileWindow::did_change_state() {
  state_is_changing_ = false;
  follow_layout();
  hmi_finish_change();
  watchdog_set_on_screen(visible_);
  settling_beats_ = SETTLING_BEATS;
}

void TileWindow::after_rendering() {
  WatchedStep step(L"drawing");
  waiting_beats_ = 0;
  screen_draw();
}

void TileWindow::frame_swapped() {
  if (frames_ == 0) {
    ihu_log(L"[host] first frame");
  }
  frames_++;
  const unsigned now = GetTickCount();
  const unsigned gap = now - swapped_at_;
  swapped_at_ = now;
  if (!sample_frames_ || gap > 250) {
    sample_frames_ = 1;
    sample_start_ = now;
    worst_gap_ = 0;
  } else {
    sample_frames_++;
    if (gap > worst_gap_) {
      worst_gap_ = gap;
    }
    if (now - sample_start_ >= 1000) {
      // Not every second: the log has room for a limited number of lines, and a film is long.
      if (now - frames_logged_at_ >= FRAME_LOG_PAUSE_MS) {
        ihu_log(L"[frames] %u swap intervals in %u ms, longest %u ms", sample_frames_ - 1,
                now - sample_start_, worst_gap_);
        frames_logged_at_ = now;
      }
      sample_frames_ = 0;
    }
  }
  if (app_frame_pending()) {
    present_if_ready();
  }
}

void TileWindow::touched(int kind, int x, int y) {
  app_touch(kind, x - place_.x, y - place_.y);
}

// ---- the timer ----

void TileWindow::timerEvent(QTimerEvent *) {
  watchdog_beat();
  is_half_beat_ = !is_half_beat_;
  if (is_half_beat_) {
    present_if_ready();
    return;
  }
  check_settling_unit();
  app_poll(unit_is_busy());
  if (visible_) {
    show_next_picture();
  }
}

void TileWindow::present_if_ready() {
  if (visible_ && !waiting_beats_ && (app_frame_pending() || video_is_open()) && screen_refresh()) {
    request_update();
  }
}

// The next picture is made only when Qt has shown the last one. Otherwise an app that needs longer
// than a beat for a picture would keep this thread to itself, and nothing would ever be shown.
void TileWindow::show_next_picture() {
  if (waiting_beats_ > 0 && waiting_beats_ < WAITING_BEATS_MAX) {
    waiting_beats_++;
    return;
  }
  waiting_beats_ = 0;
  app_tick();
  if (screen_refresh()) {
    request_update();
  }
}

void TileWindow::request_update() {
  waiting_beats_ = 1;
  view_->as<QQuickWindow>()->update();
}

void TileWindow::check_settling_unit() {
  if (settling_beats_ == 0) {
    return;
  }
  settling_beats_--;
  if (settling_beats_ % LAYOUT_CHECK_BEATS == 0 && hmi_is_available()) {
    follow_layout();
  }
  if (visible_ && frames_ == 0) {
    show_again_if_blank();
  }
}

void TileWindow::show_again_if_blank() {
  blank_beats_++;
  if (blank_beats_ % BLANK_BEATS != 0) {
    return;
  }
  ihu_log(L"[host] nothing drawn yet, showing the window again");
  view_->as<QWindow>()->hide();
  view_->as<QWindow>()->show();
  if (blank_beats_ < BLANK_BEATS_MAX) {
    settling_beats_ = SETTLING_BEATS;
  }
}

// The HMI is moving our tile, or it has just taken it away and now builds up its home screen.
bool TileWindow::unit_is_busy() const {
  return settling_beats_ > 0 && (state_is_changing_ || !visible_);
}

// ---- the place ----

void TileWindow::follow_layout() {
  Layout layout = hmi_layout();
  bool closed = layout.state == TILE_CLOSED;
  Description wanted = closed ? Description::GIVEN : Description::CLEARED;
  if (description_ != wanted) {
    description_ = wanted;
    hmi_describe_tile(closed);
  }
  if (state_is_changing_ && !is_visible_state(layout.state)) {
    return; // it may still come back
  }
  apply_layout(layout);
}

void TileWindow::apply_layout(const Layout &layout) {
  bool visible = is_visible_state(layout.state) && layout.w > 0 && layout.h > 0;
  if (memcmp(&layout, &last_layout_, sizeof layout)) {
    last_layout_ = layout;
    ihu_log(L"[host] place %d,%d %d x %d, free from %d,%d, state %u", layout.x, layout.y, layout.w,
            layout.h, layout.free_x, layout.free_y, layout.state);
    if (visible) {
      set_place(layout);
    }
  }
  if (visible != visible_) {
    set_visible(visible);
  }
}

void TileWindow::set_place(const Layout &layout) {
  place_ = layout;
  if (place_.w > SCREEN_W) {
    place_.w = SCREEN_W;
  }
  if (place_.h > SCREEN_H) {
    place_.h = SCREEN_H;
  }
  app_resize(place_.x, place_.y, place_.w, place_.h, layout.state == TILE_FULL_SCREEN,
             banner_height(layout));
  screen_place(place_.x, place_.y, place_.w, place_.h);
  update_touch_area();
}

void TileWindow::set_visible(bool visible) {
  visible_ = visible;
  waiting_beats_ = 0;
  ihu_log(visible ? L"[host] shown" : L"[host] hidden");
  WatchedStep step(visible ? L"showing the window" : L"hiding the window");
  if (!visible) {
    view_->as<QWindow>()->hide();
    app_hide();
    return;
  }
  app_tick();
  screen_refresh();
  view_->as<QWindow>()->show();
  view_->as<QWindow>()->requestActivate();
}

// Only the place of the tile takes touches, see main.qml.
void TileWindow::update_touch_area() {
  QObject *root = reinterpret_cast<QObject *>(view_->rootObject());
  if (!root) {
    return;
  }
  root->setProperty("placeX", QVariant(place_.x));
  root->setProperty("placeY", QVariant(place_.y));
  root->setProperty("placeWidth", QVariant(place_.w));
  root->setProperty("placeHeight", QVariant(place_.h));
}
