// SPDX-License-Identifier: MIT
#include "engine/text.h"

#include <algorithm>
#include <cmath>

#include "engine/render/pixels.h"
#include "engine/text/glyphs.h"
#include "engine/text/utf8.h"

static const unsigned NO_BREAK_SPACE = 0xa0;

bool font_load(int face, const void *data, unsigned size) {
  return load_face(face, data, size);
}

void font_measure(Font &font) {
  const FaceMeasures measures = measure_face(font.face, font.size);
  font.ascent = measures.ascent;
  font.descent = measures.descent;
  font.line_height = measures.ascent + measures.descent + measures.line_gap;
  font.x_height = measures.x_height;
  font.zero_width = find_glyph(font.face, '0').advance * font.size;
}

float text_width(const Font &font, const char *utf8) {
  float width = 0;
  while (*utf8) {
    width += find_glyph(font.face, utf8_next(utf8)).advance;
  }
  return width * font.size;
}

// Lays `color` (premultiplied) over the pixels, as strongly as the glyph covers each of them.
static void blend_glyph(uint32_t *pixels, int stride, const ClipRect &clip,
                        const GlyphBitmap &bitmap, int left, int top, uint32_t color) {
  const int x0 = std::max(left, clip.x0);
  const int x1 = std::min(left + bitmap.width, clip.x1);
  const int y0 = std::max(top, clip.y0);
  const int y1 = std::min(top + bitmap.height, clip.y1);
  for (int y = y0; y < y1; y++) {
    const uint8_t *coverage = bitmap.coverage + (y - top) * bitmap.width - left; // [x]
    uint32_t *row = pixels + y * stride;
    for (int x = x0; x < x1; x++) {
      const unsigned covered = coverage[x];
      if (!covered) {
        continue;
      }
      const uint32_t source = covered == 255 ? color : scale_channels(color, covered + 1);
      row[x] = blend_over(source, row[x]);
    }
  }
}

void text_draw(uint32_t *pixels, int stride, const ClipRect &clip, const Font &font, float x,
               float baseline, const char *utf8, uint32_t color) {
  const uint32_t premultiplied = premultiply(color);
  const int baseline_row = (int)floorf(baseline + .5f);
  while (*utf8) {
    const unsigned code_point = utf8_next(utf8);
    const Glyph &glyph = find_glyph(font.face, code_point);
    if (x > clip.x1) {
      break;
    }
    const float advance = glyph.advance * font.size;
    const bool has_picture = code_point > ' ' && code_point != NO_BREAK_SPACE;
    // Some characters reach beyond their own width, so the test for the left side is generous.
    if (has_picture && x + advance * 1.5f + 4 > clip.x0) {
      // Characters stand on quarters of a pixel, because every other place would need a bitmap of
      // its own.
      const float pen = floorf(x * 4 + .5f) / 4;
      const int column = (int)floorf(pen);
      const GlyphBitmap &bitmap = glyph_bitmap(glyph, font.size, (int)((pen - column) * 4));
      if (bitmap.coverage) {
        blend_glyph(pixels, stride, clip, bitmap, column + bitmap.left, baseline_row + bitmap.top,
                    premultiplied);
      }
    }
    x += advance;
  }
}

void text_path(plutovg_path *path, const Font &font, float x, float baseline, const char *utf8) {
  while (*utf8) {
    const Glyph &glyph = find_glyph(font.face, utf8_next(utf8));
    add_glyph_outline(path, glyph, font.size, x, baseline);
    x += glyph.advance * font.size;
  }
}
