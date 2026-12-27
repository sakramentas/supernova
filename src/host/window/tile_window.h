// SPDX-License-Identifier: MIT
//
// The window of the app: it follows the place that the HMI gives the tile, passes touches on to
// the app and keeps the picture on the screen up to date.
//
// The window itself is a see-through Qt window that always covers the whole screen. What the user
// sees is drawn over it by screen/screen.c, in the place of the tile only.
//
// GUI thread only.
#pragma once

#include "host/qt51.h"

class TileWindow : public QObject {
public:
  // The view belongs to the caller and must stay.
  explicit TileWindow(QQuickView *view);

  // Connects the signals of the view and, where there is one, of the HMI.
  // draws: OpenGL is there, so the window is to be painted.
  void connect_signals(bool draws);

  // Connects the touches. Call it when the view has loaded its QML file.
  void connect_touches();

  // Takes the place that the HMI gives, or the full screen without an HMI, and starts the timer.
  void begin();

  // Slots. Qt finds them by the tables in tile_window_meta.cpp, which list them in this order.
  void will_change_state();
  void did_change_state();
  void after_rendering();
  void frame_swapped();
  void touched(int kind, int x, int y);

  // What Qt's Q_OBJECT macro would declare; also in tile_window_meta.cpp
  const QMetaObject *metaObject() const override;
  int qt_metacall(QMetaObject::Call call, int id, void **arguments) override;

protected:
  void timerEvent(QTimerEvent *event) override;

private:
  // What the closed tile has been told to show.
  enum class Description { UNKNOWN, GIVEN, CLEARED };

  static void init_meta_object();

  void follow_layout();
  void apply_layout(const Layout &layout);
  void set_place(const Layout &layout);
  void set_visible(bool visible);
  void update_touch_area();

  void present_if_ready();
  void show_next_picture();
  void request_update();
  void check_settling_unit();
  void show_again_if_blank();
  bool unit_is_busy() const;

  QQuickView *view_;
  Layout last_layout_ = {};
  Layout place_ = {}; // the last visible one, cut to the size of the screen
  bool visible_ = false;
  bool state_is_changing_ = false; // between the HMI's two signals
  Description description_ = Description::UNKNOWN;

  // The timer. A beat is every second tick.
  bool is_half_beat_ = false;
  int settling_beats_ = 0; // so long the place is asked for again and again
  int blank_beats_ = 0;    // the window is shown, but nothing has been drawn yet
  int waiting_beats_ = 0;  // since a new picture was handed to Qt that is not on the screen yet
  unsigned frames_ = 0;
  unsigned swapped_at_ = 0;
  unsigned sample_start_ = 0;
  unsigned sample_frames_ = 0;
  unsigned worst_gap_ = 0;
  unsigned frames_logged_at_ = 0;
};
