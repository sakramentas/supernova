// SPDX-License-Identifier: MIT
#pragma once
#include "engine/render/paint_pass.h"
#include <litehtml.h>
#include <vector>

class PagePainter;

// A separate raster for small bars above the document. Body bands stay in page coordinates.
// Layers are in viewport coordinates and are blended over the *new* background on every move.
class ViewportLayers {
public:
  void clear();
  void consider(const litehtml::element::ptr &element);
  void layout(int width, int height, float scroll_top);
  void scroll(float top);

  void invalidate() { dirty_ = true; }

  bool prepare(PagePainter &painter, bool enabled);

  bool independent() const { return split_ && active_; }

  void composite(unsigned short *out, unsigned stride, int from, int to) const;

  const PaintPass *pass() const { return independent() ? &pass_ : nullptr; }

private:
  struct Layer {
    litehtml::element::ptr element;
    std::shared_ptr<litehtml::render_item> item;
    bool sticky = false;
    float normal_top = 0;
    float origin = 0;
    float limit = 0;
    int box_top = 0; // the element itself, in lines of the window
    int box_lines = 0;
    int y = 0; // what it paints: with its shadow, an open menu below it...
    int lines = 0;
    std::vector<uint32_t> pixels;
  };

  // The way from the place where the element is now to the one where its layer is painted
  struct Shift {
    float x;
    float y;
  };

  static Shift shift_of(const Layer &layer);
  bool measure(PagePainter &painter);

  PaintPass pass_;
  std::vector<Layer> layers_;
  int other_z_ = 0;
  int width_ = 0;
  float scroll_top_ = 0;
  bool can_split_ = true;
  bool split_ = false;
  bool dirty_ = true;
  bool active_ = false;
};
