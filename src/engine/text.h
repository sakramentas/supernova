// SPDX-License-Identifier: MIT
//
// Text: the browser's fonts, how long a string is, and drawing it. The page (engine/render) and
// the toolbar use it.
//
// Characters are placed one after the other from left to right, each with its own width. There is
// no kerning, no joining of letters as Arabic needs it, no text from right to left and no italic
// face. All functions belong to the engine thread.
#pragma once
#include <cstdint>

struct plutovg_path;

// The pixels with x0 <= x < x1 and y0 <= y < y1.
struct ClipRect {
  int x0, y0, x1, y1;
};

// The places for font files.
enum FontFace {
  FONT_REGULAR = 0,
  FONT_SEMIBOLD = 1,
  FONT_FALLBACK = 2, // characters that the other two do not have: arrows, symbols...
  FONT_FACES
};

// Set `face` and `size` and the font is ready for text_width() and text_draw().
struct Font {
  int face;   // FONT_REGULAR or FONT_SEMIBOLD
  float size; // in pixels, any fraction

  // In pixels. font_measure() fills them.
  float ascent, descent;
  float line_height; // ascent + descent + the gap that the font wants between lines
  float x_height;
  float zero_width; // of the digit 0, for the CSS unit "ch"
};

// Loads a TrueType file into a place of FontFace. `data` must stay in memory for ever: characters
// are read from it when they are needed. Without FONT_REGULAR nothing can be drawn; the other
// two may be missing.
bool font_load(int face, const void *data, unsigned size);

void font_measure(Font &font);

// The width in pixels of a zero-terminated text.
float text_width(const Font &font, const char *utf8);

// Draws text over `pixels`, premultiplied ARGB with `stride` pixels per line. Nothing outside of
// `clip` is touched. `x` and `baseline` say where the first character begins; `color` is ARGB,
// not premultiplied.
void text_draw(uint32_t *pixels, int stride, const ClipRect &clip, const Font &font, float x,
               float baseline, const char *utf8, uint32_t color);

// Adds the outlines of a text to a path: slower, but it can be turned and scaled.
void text_path(plutovg_path *path, const Font &font, float x, float baseline, const char *utf8);
