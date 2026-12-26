// SPDX-License-Identifier: MIT
//
// Draws the browser's own interface into the RGB565 picture of the window.
//
// The interface is painted in small patches: one key, one button, one row. Each patch is drawn on
// a small sheet with 32 bits per pixel and then copied to the window, so a key can change its
// colour under a finger in well under a millisecond, whatever the page is doing.
#pragma once
#include "engine/ui/icons.h"
#include "engine/ui/rect.h"
#include <cstdint>
#include <memory>
#include <plutovg.h>
#include <string>
#include <vector>

class Painter {
public:
  // The highest patch that begin() accepts.
  static constexpr int MAX_PATCH_HEIGHT = 96;

  // Makes the sheet as wide as the window. Call it before the first frame and when the window
  // changes.
  void resize(int width, int height);

  // Starts a frame: everything until end_frame() goes into this picture. `stride` counts pixels.
  // Only the lines clip_top..clip_bottom are touched.
  void begin_frame(unsigned short *pixels, int stride, int clip_top, int clip_bottom);
  // Returns false if nothing was painted, else the lines *from..*to that have changed.
  bool end_frame(int *from, int *to);

  // Starts a patch that is filled with `background`. All coordinates below are the window's.
  void begin(const Rect &patch, uint32_t background);
  // Puts the patch into the picture. With `hidden_lines` its upper lines are left out.
  void end(int hidden_lines = 0);

  // Fills whole lines of the window with one colour, without a patch.
  void fill_lines(int top, int bottom, uint32_t color);

  void round_rect(float x, float y, float w, float h, float radius, uint32_t color);
  // The Supernova signature gradient, purple to pink to coral, from the left edge to the right.
  // It spans `gradient_x`..`gradient_x + gradient_w`, so a part of a longer line can be painted.
  void gradient_rect(float x, float y, float w, float h, float radius, float gradient_x,
                     float gradient_w);
  // Writes on the base line `y`, cut off at `right_edge`.
  void text(float x, float y, const std::string &text, float size, uint32_t color,
            bool bold = false, int right_edge = 1 << 20);
  // The same, cut off on the left too.
  void clipped_text(float x, float y, const std::string &text, float size, uint32_t color,
                    int left_edge, int right_edge);
  void icon(Icon icon, float center_x, float center_y, uint32_t color);

private:
  struct DestroyCanvas {
    void operator()(plutovg_canvas_t *canvas) const { plutovg_canvas_destroy(canvas); }
  };

  struct DestroySurface {
    void operator()(plutovg_surface_t *surface) const { plutovg_surface_destroy(surface); }
  };

  void mark_changed(int top, int bottom);

  int width_ = 0, height_ = 0;
  std::vector<uint32_t> sheet_;
  std::unique_ptr<plutovg_surface_t, DestroySurface> surface_;
  std::unique_ptr<plutovg_canvas_t, DestroyCanvas> canvas_;

  unsigned short *pixels_ = nullptr;
  int stride_ = 0;
  int clip_top_ = 0, clip_bottom_ = 0;
  int changed_from_ = 0, changed_to_ = 0;

  Rect patch_;
  bool dither_ = false; // the patch has a gradient, which would show steps in 16 bits
};

// The width of a line of text in pixels.
float text_width(const std::string &text, float size, bool bold = false);
