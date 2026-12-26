// SPDX-License-Identifier: MIT
//
// The buttons over a <video> and the whole of an <audio> element.
//
// The host shows the video wherever the window has the colour VIDEO_KEY_COLOR (abi/engine_api.h).
// The page leaves such a hole; the buttons are painted over it, and where they leave that colour
// the video stays visible.
#pragma once
#include "engine/ui/painter.h"
#include "engine/ui/rect.h"
#include <functional>
#include <string>
#include <vector>

struct VideoState {
  Rect box; // in the window
  bool present = false;
  bool audio_only = false;       // an <audio> element
  bool fullscreen = false;       // nothing but the video is in the window
  bool controls = false;         // the page wants our buttons
  bool recently_touched = false; // the buttons of a playing video are shown only for a while
  bool paused = true, waiting = false, muted = false;
  int time = 0;     // seconds
  int duration = 0; // seconds; -1: live, 0: not known
  int error = 0;    // MEDIA_ERROR_...
  int driving = 0;  // as in EngineHost.video_state: -1 means that a person has to confirm
};

class VideoControls {
public:
  // One of "play", "seek" (value: seconds), "step" (value: seconds forward), "mute", "solo" (the
  // full window) and "allow" (the person confirms that the car is parked).
  std::function<void(const char *command, float value)> on_command;
  // Paints the page's lines from..to again, where buttons have been.
  std::function<void(int from, int to)> restore_page_lines;

  // The buttons are painted only between the lines page_top and page_bottom of the window.
  void set_state(const VideoState &state, int window_width, int window_height, int page_top,
                 int page_bottom);

  bool is_present() const { return state_.present; }

  // A finger there is for the video and not for the page.
  bool contains(int x, int y) const;
  // Returns true if the finger holds the time line, so that it must not scroll the page.
  bool press(int x, int y);
  void move(int x);
  // Returns false if the finger was on no button.
  bool release(int x, int y);
  void cancel();

  void invalidate() { stale_ = Stale::All; }

  void paint(Painter &painter);

private:
  enum class Part {
    PlayPause,
    BigPlayPause,
    Rewind,
    Forward,
    Mute,
    FullScreen,
    TimeLine,
    Notice,
    ConfirmParked
  };
  enum class Stale { Nothing, TimeLine, All };

  struct Item {
    Part part;
    Rect rect;
    std::string text;
    bool stale;
  };

  void lay_out();
  void add_bar(int left, int right, int y, bool with_play);
  void add_big_buttons(int center_x, int center_y);
  std::string notice() const;
  bool asks_if_parked() const;
  void restore_page(int page_top, int page_bottom);
  int time_at(int x) const;
  uint32_t background_of(const Item &item) const;

  void paint_item(Painter &painter, const Item &item, bool pressed) const;
  void paint_bar_item(Painter &painter, const Item &item, bool pressed) const;
  void paint_time_line(Painter &painter, const Rect &rect) const;

  VideoState state_;
  int window_width_ = 0, window_height_ = 0;
  std::vector<Item> items_;
  Stale stale_ = Stale::Nothing;
  int pressed_ = -1;    // index in items_
  int scrub_time_ = -1; // seconds, while a finger holds the time line
};
