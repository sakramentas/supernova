// SPDX-License-Identifier: MIT
#include "engine/text/glyphs.h"

#include <cstdlib>
#include <unordered_map>

#include <plutovg.h>
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "plutovg-stb-truetype.h"

#include "engine/text.h"

namespace {

struct Face {
  bool loaded;
  stbtt_fontinfo info;
  int ascent, descent, line_gap; // in the units of the font file
};

Face faces[FONT_FACES];

std::unordered_map<uint32_t, Glyph> glyphs;
std::unordered_map<uint64_t, GlyphBitmap> bitmaps;

// When the bitmaps have grown beyond this, all of them are thrown away; the page draws the ones
// that it still needs again.
constexpr size_t MAX_BITMAP_BYTES = 3u << 20;
size_t bitmap_bytes;

const int NO_BREAK_SPACE = 0xa0;

const Face &face_or_regular(int face) {
  return faces[faces[face].loaded ? face : FONT_REGULAR];
}

// Characters that only say how to treat their neighbours.
bool is_invisible(unsigned code_point) {
  const unsigned SOFT_HYPHEN = 0xad; // a hyphen only at the end of a line, where we break no words
  const unsigned BYTE_ORDER_MARK = 0xfeff;
  return code_point < ' ' || code_point == SOFT_HYPHEN || code_point == BYTE_ORDER_MARK ||
         (code_point >= 0x200b && code_point <= 0x200f) || // width 0, joiners, directions
         (code_point >= 0x202a && code_point <= 0x202e) || // directions
         (code_point >= 0x2060 && code_point <= 0x206f) || // joiners and directions
         (code_point >= 0xfe00 && code_point <= 0xfe0f);   // variants, such as "as an emoji"
}

// Characters without a meaning of their own. Sites use them for the icons in their own fonts, which
// we do not load.
bool is_private(unsigned code_point) {
  return (code_point >= 0xe000 && code_point <= 0xf8ff) || code_point >= 0xf0000;
}

Glyph look_up_glyph(int face, unsigned code_point) {
  if (is_invisible(code_point)) {
    return {face, stbtt_FindGlyphIndex(&faces[face].info, ' '), 0};
  }
  Glyph glyph = {face, stbtt_FindGlyphIndex(&faces[face].info, (int)code_point), 0};
  if (!glyph.index && faces[FONT_FALLBACK].loaded && code_point > ' ') {
    const int index = stbtt_FindGlyphIndex(&faces[FONT_FALLBACK].info, (int)code_point);
    if (index) {
      glyph.face = FONT_FALLBACK;
      glyph.index = index;
    }
  }
  if (!glyph.index && is_private(code_point)) {
    return {face, stbtt_FindGlyphIndex(&faces[face].info, ' '), 0};
  }
  if (code_point == NO_BREAK_SPACE) {
    glyph.index = stbtt_FindGlyphIndex(&faces[face].info, ' ');
  }
  const stbtt_fontinfo &info = faces[glyph.face].info;
  int advance, left_side_bearing;
  stbtt_GetGlyphHMetrics(&info, glyph.index, &advance, &left_side_bearing);
  glyph.advance = advance * stbtt_ScaleForMappingEmToPixels(&info, 1);
  return glyph;
}

GlyphBitmap draw_bitmap(const Glyph &glyph, float font_size, int quarter) {
  const stbtt_fontinfo &info = faces[glyph.face].info;
  const float scale = stbtt_ScaleForMappingEmToPixels(&info, font_size);
  const float shift = quarter * .25f;
  int x0, y0, x1, y1;
  stbtt_GetGlyphBitmapBoxSubpixel(&info, glyph.index, scale, scale, shift, 0, &x0, &y0, &x1, &y1);
  GlyphBitmap bitmap = {(short)x0, (short)y0, (short)(x1 - x0), (short)(y1 - y0), nullptr};
  if (bitmap.width <= 0 || bitmap.height <= 0) {
    return bitmap;
  }
  const size_t bytes = (size_t)bitmap.width * bitmap.height;
  bitmap.coverage = (uint8_t *)malloc(bytes);
  if (bitmap.coverage) {
    stbtt_MakeGlyphBitmapSubpixel(&info, bitmap.coverage, bitmap.width, bitmap.height, bitmap.width,
                                  scale, scale, shift, 0, glyph.index);
    bitmap_bytes += bytes;
  }
  return bitmap;
}

void forget_bitmaps() {
  for (auto &entry : bitmaps) {
    free(entry.second.coverage);
  }
  bitmaps.clear();
  bitmap_bytes = 0;
}

} // namespace

bool load_face(int face, const void *data, unsigned size) {
  Face &target = faces[face];
  if (!data || size < 100 || !stbtt_InitFont(&target.info, (const uint8_t *)data, 0)) {
    return false;
  }
  stbtt_GetFontVMetrics(&target.info, &target.ascent, &target.descent, &target.line_gap);
  target.loaded = true;
  return true;
}

FaceMeasures measure_face(int face, float font_size) {
  const Face &source = face_or_regular(face);
  const float scale = stbtt_ScaleForMappingEmToPixels(&source.info, font_size);
  FaceMeasures measures;
  measures.ascent = source.ascent * scale;
  measures.descent = -source.descent * scale;
  measures.line_gap = source.line_gap * scale;
  int x0, y0, x1, y1;
  const bool has_x = stbtt_GetCodepointBox(&source.info, 'x', &x0, &y0, &x1, &y1);
  measures.x_height = has_x ? y1 * scale : font_size / 2;
  return measures;
}

const Glyph &find_glyph(int face, unsigned code_point) {
  if (!faces[face].loaded) {
    face = FONT_REGULAR;
  }
  const uint32_t key = code_point << 2 | face;
  const auto known = glyphs.find(key);
  if (known != glyphs.end()) {
    return known->second;
  }
  return glyphs[key] = look_up_glyph(face, code_point);
}

const GlyphBitmap &glyph_bitmap(const Glyph &glyph, float font_size, int quarter) {
  const uint64_t eighths_of_size = (uint64_t)(font_size * 8 + .5f);
  const uint64_t key =
      (uint64_t)glyph.index << 24 | eighths_of_size << 4 | glyph.face << 2 | quarter;
  const auto known = bitmaps.find(key);
  if (known != bitmaps.end()) {
    return known->second;
  }
  if (bitmap_bytes > MAX_BITMAP_BYTES) {
    forget_bitmaps();
  }
  return bitmaps[key] = draw_bitmap(glyph, font_size, quarter);
}

void add_glyph_outline(plutovg_path *path, const Glyph &glyph, float font_size, float x,
                       float baseline) {
  const stbtt_fontinfo &info = faces[glyph.face].info;
  const float scale = stbtt_ScaleForMappingEmToPixels(&info, font_size);
  const auto to_x = [&](int font_x) { return x + font_x * scale; };
  const auto to_y = [&](int font_y) { return baseline - font_y * scale; };
  stbtt_vertex *vertices = nullptr;
  const int count = stbtt_GetGlyphShape(&info, glyph.index, &vertices);
  for (int i = 0; i < count; i++) {
    const stbtt_vertex &v = vertices[i];
    switch (v.type) {
    case STBTT_vmove:
      plutovg_path_move_to(path, to_x(v.x), to_y(v.y));
      break;
    case STBTT_vline:
      plutovg_path_line_to(path, to_x(v.x), to_y(v.y));
      break;
    case STBTT_vcurve:
      plutovg_path_quad_to(path, to_x(v.cx), to_y(v.cy), to_x(v.x), to_y(v.y));
      break;
    case STBTT_vcubic:
      plutovg_path_cubic_to(path, to_x(v.cx), to_y(v.cy), to_x(v.cx1), to_y(v.cy1), to_x(v.x),
                            to_y(v.y));
      break;
    }
  }
  stbtt_FreeShape(&info, vertices);
}
