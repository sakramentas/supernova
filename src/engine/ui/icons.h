// SPDX-License-Identifier: MIT
//
// The interface's icons, drawn with lines so that they are sharp without picture files.
#pragma once
#include <cstdint>
#include <plutovg.h>

enum class Icon {
  Back,
  Home,
  Reload,
  Close,
  ChevronDown,
  ChevronUp,
  Pin,
  EnterFullScreen,
  LeaveFullScreen,
  Star,
  StarFilled,
  Media,
  Settings,
  Menu,
  Search,
  Zoom,
  Screen,
  Backspace,
  Shift,
  ShiftLocked,
  Play,
  Pause,
  Sound,
  Muted,
};

// Draws the icon with its middle at x, y. Icons are about 28 pixels wide.
void draw_icon(plutovg_canvas_t *canvas, Icon icon, float x, float y, uint32_t argb);
