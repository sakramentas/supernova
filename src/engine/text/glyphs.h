// SPDX-License-Identifier: MIT
//
// Glyphs: the drawings of characters in the font files, and the caches of them. This is the only
// module that knows stb_truetype. Only engine/text.cpp uses it.
#pragma once
#include <cstdint>

struct plutovg_path;

struct Glyph {
  int face; // the face that has it; not always the one that was asked for
  int index;
  float advance; // the way to the next character, for a font size of one pixel
};

// The coverage of every pixel, 0 to 255. `left` and `top` count from the pen's place on the
// baseline, so `top` is negative for nearly every glyph.
struct GlyphBitmap {
  short left, top, width, height;
  uint8_t *coverage; // null for an empty glyph; belongs to the cache
};

// The measures of a face for one font size, in pixels.
struct FaceMeasures {
  float ascent, descent, line_gap, x_height;
};

// `data` must stay in memory: glyphs are read from it when they are needed first.
bool load_face(int face, const void *data, unsigned size);

FaceMeasures measure_face(int face, float font_size);

// Looks the character up in `face`, and in the fallback face if it is not there. The reference
// stays valid.
const Glyph &find_glyph(int face, unsigned code_point);

// The picture of a glyph that begins `quarter` quarters of a pixel right of a whole pixel. The
// reference is valid until the next call.
const GlyphBitmap &glyph_bitmap(const Glyph &glyph, float font_size, int quarter);

void add_glyph_outline(plutovg_path *path, const Glyph &glyph, float font_size, float x,
                       float baseline);
