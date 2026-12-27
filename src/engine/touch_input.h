/* SPDX-License-Identifier: MIT
 *
 * The finger. Each touch belongs to one part from its beginning to its end: to the toolbar or the
 * keyboard (Shell), to the controls of a video, or to the page. On the page a tap is an event for
 * the scripts and a longer way scrolls. After a quick movement the page goes on by itself and
 * slows down.
 */
#pragma once

#include "abi/engine_api.h"
#include "engine/document_updater.h"
#include "engine/page.h"
#include "engine/page_presenter.h"
#include "engine/script/script_context.h"
#include "engine/ui/shell.h"
#include "engine/video_controller.h"
#include "engine/view.h"

class TouchInput {
public:
  TouchInput(const EngineHost &host, Shell &shell, View &view, Page &page, PagePresenter &presenter,
             ScriptContext &script, DocumentUpdater &document, VideoController &video)
      : host_(host), shell_(shell), view_(view), page_(page), presenter_(presenter),
        script_(script), document_(document), video_(video) {}

  /* kind: TOUCH_DOWN... x, y: in the window */
  void touch(int kind, int x, int y);

  /* A finger is on the page or on a video. */
  bool is_down() const { return finger_.is_down; }

  /* Scrolls on after the finger has left. Returns false if the page stands still. To be called
   * with every tick. */
  int glide(unsigned now);
  bool scrolling() const;

  void stop_glide() { finger_.speed = 0; }

  /* The page under the finger is another one now. */
  void page_replaced();

private:
  enum Target { PAGE, VIDEO_CONTROL, VIDEO_TIME_LINE };

  void touch_video(int kind, int x, int y);
  void drag_on_video(int x, int y);
  void release_video(int x, int y);

  void press_page(int x, int y);
  void drag_page(int x, int y);
  void release_page(int x, int y);
  void cancel_page(int x, int y);
  bool send_event(const char *kind, int x, int y);

  /* Returns how many lines the page has moved down in the window, because the toolbar came. */
  int pull_beyond_top(float distance);

  bool is_far_from_start(int x, int y) const;

  const EngineHost &host_;
  Shell &shell_;
  View &view_;
  Page &page_;
  PagePresenter &presenter_;
  ScriptContext &script_;
  DocumentUpdater &document_;
  VideoController &video_;

  /* y counts from the top of the window on a video, and from the top of the page's part of the
   * window on the page. */
  struct Finger {
    bool is_down = false;
    Target target = PAGE;
    int start_x = 0;
    int start_y = 0;
    /* It has moved too far for a tap. */
    bool is_dragging = false;
    bool captured = false;
    int last_y = 0;
    unsigned last_moved_at = 0;
    /* Upwards, in pixels per millisecond. The page keeps it when the finger has left. */
    float speed = 0;
    unsigned glide_at = 0;
    float carry = 0;
    /* So far the page was pulled down although it was at its beginning already. */
    float pulled_beyond_top = 0;
    /* The DOM node where the touch began, or 0. */
    int node = 0;
  } finger_;
};
