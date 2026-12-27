// SPDX-License-Identifier: MIT
//
// The surfaces that a strip of the page is painted on: the page itself and, on top of it, one
// layer for every element with an opacity that is being painted now.
//
// All places are lines of the window. The surfaces hold only the few lines of one strip.
#pragma once
#include <cstddef>
#include <vector>

#include "engine/render/drawing.h"
#include "engine/text.h"

class LayerStack {
public:
  // Makes new surfaces for strips of up to `lines` lines.
  void resize(int width, int lines);

  // Begins a strip: `lines` lines from the window's line `first_line` on, white.
  void begin_strip(int first_line, int lines, uint32_t clear = 0xffffffff);

  // The strip's finished pixels, ARGB, line after line without gaps.
  const uint32_t *strip_pixels() const { return layers_.front().pixels; }

  // The canvas of the topmost layer. Its coordinates are those of the window.
  plutovg_canvas_t *canvas() const { return layers_.back().canvas.get(); }

  // The pixels of one of the window's lines in the topmost layer.
  uint32_t *row(int y) const {
    return layers_.back().pixels + (ptrdiff_t)(y - first_line_) * width_;
  }

  // True while no opacity is at work.
  bool is_page() const { return layers_.size() == 1; }

  // Everybody who paints says where. Only this part of a layer is laid over the one below it.
  void mark_painted(const ClipRect &area);

  // Everything between push and pop is painted together and then laid over the rest, so what
  // overlaps within an element does not shine through.
  void push(float opacity);
  void pop();

private:
  struct Layer {
    SurfacePtr surface;
    CanvasPtr canvas;
    uint32_t *pixels;
    float opacity;
    ClipRect painted; // x0 > x1 as long as it is empty
  };

  Layer create_layer() const;

  int width_ = 0;
  int lines_ = 0;
  int first_line_ = 0;
  std::vector<Layer> layers_; // the first one is the page
  std::vector<Layer> spare_;  // fully transparent, for the next push()
};
