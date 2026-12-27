// SPDX-License-Identifier: MIT
#include "engine/touch_input.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace {

/* A finger is never quite still: a shorter way in pixels is a tap. */
constexpr int TAP_DISTANCE = 12;

/* Whoever holds the finger still for so long before lifting it wants the page to stay there. */
constexpr unsigned HOLD_MS = 80;

/* The part of the newest movement in the speed; the rest is the speed before. */
constexpr float SPEED_SMOOTHING = .6f;

/* Pulled down so far beyond its beginning, the page of a site app shows the hidden toolbar. */
constexpr float PULL_FOR_TOOLBAR = 60;

/* A map or a game keeps the finger for itself. A pull that starts so close to the upper edge shows
 * the toolbar all the same: else there would be no way out of such a page. */
constexpr int EDGE_FOR_TOOLBAR = 32;

/* Gliding: the time that one step stands for, what is left of the speed after it, and the speed in
 * pixels per millisecond at which it ends. */
constexpr float GLIDE_STEP_MS = 20;
constexpr float GLIDE_FRICTION = .93f;
constexpr float GLIDE_MIN_SPEED = .02f;

} // namespace

void TouchInput::touch(int kind, int x, int y) {
  const unsigned now = host_.ticks();
  if (!script_.is_running()) {
    shell_.touch(kind, x, y, now);
    return;
  }

  if (kind == TOUCH_DOWN) {
    stop_glide();
    if (shell_.touch(kind, x, y, now)) {
      return;
    }
    finger_ = {};
    if (shell_.video_controls_contain(x, y)) {
      finger_.is_down = true;
      finger_.target = shell_.video_controls().press(x, y) ? VIDEO_TIME_LINE : VIDEO_CONTROL;
      finger_.start_x = x;
      finger_.start_y = y;
    } else {
      press_page(x, y - shell_.page_top());
    }
    return;
  }

  if (!finger_.is_down) {
    shell_.touch(kind, x, y, now);
    return;
  }
  if (finger_.target != PAGE) {
    touch_video(kind, x, y);
    return;
  }

  const int page_y = y - shell_.page_top();
  if (kind == TOUCH_MOVE) {
    drag_page(x, page_y);
  } else if (kind == TOUCH_UP) {
    release_page(x, page_y);
  } else {
    cancel_page(x, page_y);
  }
}

bool TouchInput::is_far_from_start(int x, int y) const {
  return abs(x - finger_.start_x) >= TAP_DISTANCE || abs(y - finger_.start_y) >= TAP_DISTANCE;
}

/* ---- on a video ---- */

void TouchInput::touch_video(int kind, int x, int y) {
  if (kind == TOUCH_MOVE) {
    drag_on_video(x, y);
    return;
  }
  if (kind == TOUCH_UP) {
    release_video(x, y);
  } else {
    shell_.video_controls().cancel();
  }
  finger_ = {};
}

void TouchInput::drag_on_video(int x, int y) {
  if (finger_.target == VIDEO_TIME_LINE) {
    shell_.video_controls().move(x);
    video_.show_controls();
    return;
  }
  if (!is_far_from_start(x, y)) {
    return;
  }
  shell_.video_controls().cancel();
  if (video_.is_full_screen()) {
    finger_ = {};
    return;
  }
  /* It scrolls the page after all. */
  finger_.target = PAGE;
  finger_.is_dragging = true;
  finger_.start_y -= shell_.page_top();
  finger_.last_y = y - shell_.page_top();
  finger_.last_moved_at = host_.ticks();
}

/* A touch beside the buttons shows the controls, or hides them if they were there. */
void TouchInput::release_video(int x, int y) {
  const bool were_shown = video_.are_controls_shown(host_.ticks());
  video_.show_controls();
  const bool met_button = shell_.video_controls().release(x, y);
  if (!met_button && were_shown && video_.is_playing()) {
    video_.hide_controls();
  }
}

/* ---- on the page ---- */

void TouchInput::press_page(int x, int y) {
  page_.scroll_top_to_restore = 0; // from now on a person decides where the page stands
  finger_.is_down = true;
  finger_.start_x = x;
  finger_.start_y = y;
  finger_.last_y = y;
  finger_.last_moved_at = host_.ticks();
  /* Changes of the page that are not laid out yet do not count: the finger meets what is on the
   * screen. */
  finger_.node = view_.node_at(x, y);
  presenter_.highlight(finger_.node);
  finger_.captured = send_event("down", x, y);
}

void TouchInput::drag_page(int x, int y) {
  if (!finger_.is_dragging) {
    if (!is_far_from_start(x, y)) {
      return;
    }
    finger_.is_dragging = true;
    presenter_.remove_highlight();
    // A script can own the gesture by cancelling touchstart or the first touchmove.
    // Otherwise native scrolling takes over and the page sees one cancellation.
    finger_.captured = send_event("move", x, y) || finger_.captured;
    if (!finger_.captured) {
      send_event("cancel", x, y);
    }
  } else if (finger_.captured) {
    send_event("move", x, y);
  }
  if (finger_.captured) {
    if (finger_.start_y < EDGE_FOR_TOOLBAR && y > finger_.last_y) {
      y -= pull_beyond_top((float)(y - finger_.last_y));
    }
    finger_.last_y = y;
    return;
  }

  const float distance = (float)(finger_.last_y - y);
  if (distance != 0 && view_.scroll_by((float)finger_.start_x, (float)finger_.start_y, distance)) {
    presenter_.request_repaint();
  } else if (distance < 0 && view_.scroll_top <= 0) {
    y -= pull_beyond_top(-distance); // y counts from the top of the page's part of the window
  }
  const unsigned now = host_.ticks();
  if (now != finger_.last_moved_at) {
    const float newest = distance / (now - finger_.last_moved_at);
    finger_.speed = finger_.speed * (1 - SPEED_SMOOTHING) + newest * SPEED_SMOOTHING;
  }
  finger_.last_y = y;
  finger_.last_moved_at = now;
}

int TouchInput::pull_beyond_top(float distance) {
  finger_.pulled_beyond_top += distance;
  if (finger_.pulled_beyond_top < PULL_FOR_TOOLBAR) {
    return 0;
  }
  finger_.pulled_beyond_top = 0;
  const int page_top_before = shell_.page_top();
  shell_.reveal_toolbar(host_.ticks());
  return shell_.page_top() - page_top_before;
}

void TouchInput::release_page(int x, int y) {
  finger_.is_down = false;
  if (finger_.is_dragging) {
    if (finger_.captured) {
      send_event("end", x, y);
      finger_.speed = 0;
      return;
    }
    finger_.glide_at = host_.ticks();
    finger_.speed = std::clamp(finger_.speed, -3.f, 3.f);
    if (finger_.glide_at - finger_.last_moved_at > HOLD_MS) {
      finger_.speed = 0;
    }
    return;
  }
  document_.update_without_delay();
  send_event("up", finger_.start_x, finger_.start_y);
  presenter_.remove_highlight();
}

void TouchInput::cancel_page(int x, int y) {
  finger_.is_down = false;
  finger_.speed = 0;
  presenter_.remove_highlight();
  send_event("cancel", x, y);
}

bool TouchInput::send_event(const char *kind, int x, int y) {
  JSContext *context = script_.context();
  const float zoom = view_.zoom();
  return script_
      .call("pointerEvent", {JS_NewString(context, kind), JS_NewInt32(context, finger_.node),
                             JS_NewFloat64(context, x / zoom), JS_NewFloat64(context, y / zoom)})
      .to_bool();
}

bool TouchInput::scrolling() const {
  return finger_.is_down ? finger_.is_dragging && !finger_.captured
                         : fabsf(finger_.speed) > GLIDE_MIN_SPEED;
}

int TouchInput::glide(unsigned now) {
  if (finger_.is_down || !scrolling()) {
    return 1000;
  }
  // Integrate the old friction curve against elapsed time. Never replay a long pause as
  // hundreds of late frames, and keep subpixel movement until it becomes a whole pixel.
  const unsigned delta = now - finger_.glide_at;
  if (delta < 16) {
    return 16 - (int)delta;
  }
  finger_.glide_at = now;
  float decay = powf(GLIDE_FRICTION, (float)std::min(delta, 50u) / GLIDE_STEP_MS);
  finger_.carry += finger_.speed * GLIDE_STEP_MS * (1 - decay) / (1 - GLIDE_FRICTION);
  finger_.speed *= decay;
  const float distance = roundf(finger_.carry);
  finger_.carry -= distance;
  if (distance && view_.scroll_by((float)finger_.start_x, (float)finger_.start_y, distance)) {
    presenter_.request_repaint();
  } else if (distance) {
    stop_glide();
  }
  return 16;
}

void TouchInput::page_replaced() {
  finger_.speed = 0;
  /* The number of a node of the old page means another one in the new page, which would get the
   * tap. */
  const bool is_tapping = finger_.is_down && finger_.target == PAGE && !finger_.is_dragging;
  if (is_tapping) {
    finger_.is_down = false;
    presenter_.remove_highlight();
  }
}
