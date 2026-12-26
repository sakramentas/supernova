/* SPDX-License-Identifier: MIT
 *
 * The video or sound of the page. The player itself belongs to the host (src/media, in a thread of
 * its own) and there is only one, so one element of the page at a time has it. This class passes
 * orders on to the player, tells the runtime how it stands, and decides where the picture and its
 * controls are in the window.
 *
 * The engine never sees the pictures. The View paints the place of the video in VIDEO_KEY_COLOR,
 * and the host shows the video through that colour.
 */
#pragma once

#include "abi/engine_api.h"
#include "engine/input_panel.h"
#include "engine/page_area.h"
#include "engine/page_presenter.h"
#include "engine/script/script_context.h"
#include "engine/ui/shell.h"
#include "engine/view.h"
#include "engine/window.h"

class VideoController {
public:
  VideoController(const EngineHost &host, Window &window, Shell &shell, View &view,
                  PagePresenter &presenter, PageArea &page_area, ScriptContext &script,
                  InputPanel &input_panel)
      : host_(host), window_(window), shell_(shell), view_(view), presenter_(presenter),
        page_area_(page_area), script_(script), input_panel_(input_panel) {}

  /* ---- orders of the page ---- */

  /* Gives the player to an element of the page. node: its number; headers: for the requests */
  void open(const char *url, const char *headers, int node);

  /* MEDIA_PLAY..., VIDEO_SET_VOLUME... Without an open video nothing happens. */
  void command(int command, int value);

  void close();

  bool is_open() const { return video_.is_open; }

  /* ---- full screen: nothing but the video and its controls, the toolbar is gone too ---- */

  void set_full_screen(bool on);

  bool is_full_screen() const { return video_.is_full_screen; }

  /* Draws the window's lines from..to-1: black, with a place for the video. */
  void paint_full_screen(int from, int to);

  /* ---- regularly ---- */

  /* Tells the runtime what is new. Returns the milliseconds until the next look. */
  int update(unsigned now);

  /* Tells the Shell where the controls are now and what they show. */
  void update_controls(unsigned now);

  /* ---- where ---- */

  /* For EngineApi.video_rect: x, y, width, height in the window. Returns 0 if there is no picture
   * to be seen. */
  int picture_rect(int rect[4]) const;

  /* The video or its controls lie on some of the window's lines from..to-1. */
  bool overlaps_lines(int from, int to) const;

  /* ---- the controls: they appear with a touch and leave after some seconds ---- */

  void show_controls();
  void hide_controls();
  bool are_controls_shown(unsigned now) const;

  bool is_playing() const { return video_.state.playing; }

private:
  void leave_full_screen();
  void report_state(const MediaState &state);
  bool find_place(VideoState *controls);
  Rect full_screen_place() const;

  const EngineHost &host_;
  Window &window_;
  Shell &shell_;
  View &view_;
  PagePresenter &presenter_;
  PageArea &page_area_;
  ScriptContext &script_;
  InputPanel &input_panel_;

  /* The number of the last video that was opened. The player's state carries it too: it may still
   * be about the video before. */
  int serial_ = 0;

  /* The open video. */
  struct Video {
    bool is_open = false;
    bool is_full_screen = false;
    bool is_muted = false;
    int node = 0;
    /* What the player said last, as far as the page has heard of it. */
    MediaState state = {};
    /* From EngineHost.video_state. */
    int driving = 0;

    unsigned reported_at = 0;
    int report_cost_ms = 0;

    bool controls_wanted = false;
    unsigned controls_wanted_at = 0;

    /* In the window. A sound has a place too, but only for its controls. */
    Rect place = {};
    bool has_picture_place = false;
  } video_;
};
