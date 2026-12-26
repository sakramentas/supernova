// SPDX-License-Identifier: MIT
//
// The colours and measures of the browser's own interface. docs/brand.md explains the palette;
// the built-in pages have the same values in src/pages/shared/supernova.css.
#pragma once
#include <cstdint>

namespace theme {

// The palette, as 0xAARRGGBB.
constexpr uint32_t VOID_BLACK = 0xff0a0a0e;    // behind everything
constexpr uint32_t MIDNIGHT = 0xff131119;      // toolbar, keyboard, navigation bar
constexpr uint32_t DARK_NEBULA = 0xff181420;   // cards
constexpr uint32_t COSMIC_PURPLE = 0xff7738ed; // identity, chosen things
constexpr uint32_t NOVA_PINK = 0xffdf459d;     // highlights
constexpr uint32_t SOLAR_CORAL = 0xffff9c76;   // details
constexpr uint32_t STARLIGHT = 0xfffff4e6;     // the star

// Made from the palette.
constexpr uint32_t FIELD = 0xff211f2c;        // where one can type, secondary buttons
constexpr uint32_t KEY = 0xff2b2838;          // letters on the keyboard
constexpr uint32_t KEY_FUNCTION = 0xff1d1b27; // the keys around them
constexpr uint32_t PRESSED = 0xff4a3f6b;      // under a finger
constexpr uint32_t ACTIVE_PILL = 0xff2a2039;  // behind the chosen tab
constexpr uint32_t OUTLINE = 0xff292631;
constexpr uint32_t LILAC = 0xffc2a0ff; // icons and words that can be tapped
constexpr uint32_t TEXT = 0xffffffff;
constexpr uint32_t TEXT_MUTED = 0xffa5a1af;
constexpr uint32_t TEXT_DISABLED = 0xff4a4756;
constexpr uint32_t LIVE = 0xffff5b5b;

// Heights in pixels. A finger in a car needs about 60 of them.
constexpr int TOOLBAR_HEIGHT = 64;
constexpr int PROGRESS_HEIGHT = 4; // the gradient line, the last lines of the toolbar
constexpr int NAVIGATION_HEIGHT = 76;
constexpr int KEY_HEIGHT = 62;
constexpr int INPUT_LINE_HEIGHT = 62;
constexpr int LIST_ROW_HEIGHT = 64;

} // namespace theme
