// SPDX-License-Identifier: MIT
#include "engine/render/layer_stack.h"

#include <algorithm>
#include <climits>

#include "engine/render/pixels.h"

static const uint32_t WHITE = 0xffffffff;

static ClipRect empty_area(int width) {
  return {width, INT_MAX, 0, INT_MIN};
}

LayerStack::Layer LayerStack::create_layer() const {
  Layer layer;
  layer.surface.reset(plutovg_surface_create(width_, lines_));
  layer.canvas.reset(plutovg_canvas_create(layer.surface.get()));
  layer.pixels = (uint32_t *)plutovg_surface_get_data(layer.surface.get());
  layer.opacity = 1;
  layer.painted = empty_area(width_);
  return layer;
}

void LayerStack::resize(int width, int lines) {
  width_ = width;
  lines_ = lines;
  layers_.clear();
  spare_.clear();
  layers_.push_back(create_layer());
}

void LayerStack::begin_strip(int first_line, int lines) {
  first_line_ = first_line;
  Layer &page = layers_.front();
  std::fill(page.pixels, page.pixels + (size_t)lines * width_, WHITE);
  plutovg_canvas_reset_matrix(page.canvas.get());
  plutovg_canvas_translate(page.canvas.get(), 0, (float)-first_line);
}

void LayerStack::mark_painted(const ClipRect &area) {
  ClipRect &painted = layers_.back().painted;
  painted.x0 = std::min(painted.x0, area.x0);
  painted.y0 = std::min(painted.y0, area.y0);
  painted.x1 = std::max(painted.x1, area.x1);
  painted.y1 = std::max(painted.y1, area.y1);
}

void LayerStack::push(float opacity) {
  if (spare_.empty()) {
    spare_.push_back(create_layer());
  }
  plutovg_matrix_t matrix;
  plutovg_canvas_get_matrix(canvas(), &matrix);
  layers_.push_back(std::move(spare_.back()));
  spare_.pop_back();
  plutovg_canvas_set_matrix(canvas(), &matrix);
  layers_.back().opacity = opacity;
}

void LayerStack::pop() {
  Layer layer = std::move(layers_.back());
  layers_.pop_back();
  const unsigned opacity = (unsigned)(layer.opacity * 256);
  const ClipRect painted = layer.painted;
  for (int y = painted.y0; y < painted.y1; y++) {
    uint32_t *source = layer.pixels + (ptrdiff_t)(y - first_line_) * width_;
    uint32_t *target = row(y);
    for (int x = painted.x0; x < painted.x1; x++) {
      if (source[x]) {
        target[x] = blend_over(scale_channels(source[x], opacity), target[x]);
        source[x] = 0; // the layer goes back to the spare ones clean
      }
    }
  }
  if (painted.y0 < painted.y1) {
    mark_painted(painted);
  }
  layer.painted = empty_area(width_);
  spare_.push_back(std::move(layer));
}
