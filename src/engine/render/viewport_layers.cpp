// SPDX-License-Identifier: MIT
#include "engine/render/viewport_layers.h"

#include <algorithm>
#include <cmath>
#include <litehtml/render_item.h>

#include "engine/render/page_painter.h"
#include "engine/render/pixels.h"

using namespace litehtml;

// The pixels of all layers together. More would cost more memory than a layer is worth.
static constexpr int MAX_LINES = 320;
static constexpr int MAX_LAYER_LINES = BandCache::BAND_LINES * BandCache::STRIP_BANDS;

void ViewportLayers::clear() {
  *this = ViewportLayers{};
}

void ViewportLayers::consider(const element::ptr &element) {
  const auto &style = element->css();
  const auto type = style.get_position();
  if (type != element_position_fixed && type != element_position_sticky) {
    other_z_ = std::max(other_z_, style.get_z_index());
    return;
  }
  if (layers_.size() == PaintPass::MAX_LAYERS) {
    can_split_ = false;
    return;
  }
  Layer layer;
  layer.element = element;
  layers_.push_back(std::move(layer));
}

// Only self-contained stacking contexts above the rest of the page may move to a separate
// surface. Transformed or clipped ancestors, sidebars and overlapping stacks keep normal paint.
void ViewportLayers::layout(int width, int height, float scroll_top) {
  width_ = width;
  dirty_ = true;
  pass_ = {};
  split_ = can_split_ && !layers_.empty();
  std::stable_sort(layers_.begin(), layers_.end(), [](const Layer &a, const Layer &b) {
    return a.element->css().get_z_index() < b.element->css().get_z_index();
  });
  for (Layer &layer : layers_) {
    layer.sticky = false;
    const auto item = layer.item = layer.element->get_render_item();
    position box;
    if (!item || !item->is_visible() || !get_border_box(layer.element, box)) {
      split_ = false;
      continue;
    }
    const auto &style = layer.element->css();
    bool simple = true;
    for (auto p = item->parent(); p && !p->is_root(); p = p->parent()) {
      if (p->creates_stacking_context() || p->clips_overflow_y() || p->clips_overflow_x()) {
        simple = false;
        break;
      }
    }
    if (style.get_position() == element_position_sticky && simple && item->parent() &&
        !style.get_offsets().top.is_predefined() && style.get_offsets().top.val() == 0) {
      layer.sticky = true;
      layer.origin = item->pos().y;
      layer.normal_top = box.y;
      layer.limit =
          std::max(0.f, (float)item->parent()->get_placement().bottom() - (float)box.bottom());
    }
    if (!simple || !item->creates_stacking_context() || item->has_paint_transform() ||
        (!layer.sticky && !item->is_viewport_fixed()) || style.get_z_index() <= other_z_) {
      split_ = false;
    }
    const float screen_y = (float)box.y - (layer.sticky ? 0.f : scroll_top);
    if (screen_y < -height || screen_y > height || (float)box.height <= 0 ||
        (float)box.height > height) {
      split_ = false;
      continue;
    }
    layer.box_top = (int)floorf(screen_y);
    layer.box_lines = (int)ceilf((float)box.height) + 1;
    pass_.roots[pass_.count++] = item.get();
  }
  scroll(scroll_top);
}

void ViewportLayers::scroll(float top) {
  scroll_top_ = top;
  for (Layer &layer : layers_) {
    if (layer.sticky) {
      // Move the existing render item so hit testing and getBoundingClientRect agree with paint.
      layer.item->pos().y = layer.origin + std::clamp(top - layer.normal_top, 0.f, layer.limit);
      layer.item->calc_bounds();
    }
  }
}

ViewportLayers::Shift ViewportLayers::shift_of(const Layer &layer) {
  const position place = layer.item->get_placement();
  const position &pos = layer.item->pos();
  const float x = (float)place.x - (float)pos.x;
  // A sticky bar may have been moved on already; its layer is painted where it was at first.
  const float y = layer.sticky ? layer.origin - (float)pos.y + (float)place.y - (float)pos.y : 0.f;
  return {x, y};
}

// How far up and down each layer has to reach. An open menu or a shadow goes beyond its element.
// False if that is more than the layers may have.
bool ViewportLayers::measure(PagePainter &painter) {
  int total_lines = 0;
  for (Layer &layer : layers_) {
    const Shift shift = shift_of(layer);
    const int box_bottom = layer.box_top + layer.box_lines;
    const ClipRect painted = painter.measure_layer(
        layer.item, shift.x, shift.y, layer.box_top - MAX_LINES, layer.box_lines + 2 * MAX_LINES);
    layer.y = std::min(layer.box_top, painted.y0);
    layer.lines = std::max(box_bottom, painted.y1) - layer.y;
    total_lines += layer.lines;
    if (total_lines > MAX_LINES || layer.lines > MAX_LAYER_LINES) {
      return false;
    }
  }
  return true;
}

bool ViewportLayers::prepare(PagePainter &painter, bool enabled) {
  const bool previous = independent();
  active_ = enabled;
  if (independent() && (dirty_ || !previous)) {
    split_ = measure(painter);
    if (!split_) {
      return previous;
    }
    for (Layer &layer : layers_) {
      const Shift shift = shift_of(layer);
      const auto *pixels = painter.draw_layer(layer.item, shift.x, shift.y, layer.y, layer.lines);
      layer.pixels.assign(pixels, pixels + (size_t)width_ * layer.lines);
    }
    dirty_ = false;
    return true;
  }
  return previous != independent();
}

void ViewportLayers::composite(unsigned short *out, unsigned stride, int from, int to) const {
  if (!independent()) {
    return;
  }
  for (const Layer &layer : layers_) {
    position box;
    if (!get_border_box(layer.element, box)) {
      continue;
    }
    const int box_top = layer.sticky ? (int)floorf((float)box.y - scroll_top_) : layer.box_top;
    const int start = box_top - (layer.box_top - layer.y);
    const int end = std::min(to, start + layer.lines);
    for (int y = std::max(from, start); y < end; ++y) {
      const uint32_t *src = layer.pixels.data() + (y - start) * width_;
      auto *dst = out + (size_t)y * stride;
      for (int x = 0; x < width_; ++x) {
        const unsigned alpha = src[x] >> 24;
        if (alpha == 255) {
          dst[x] = to_rgb565(src[x]);
        } else if (alpha) {
          dst[x] = to_rgb565(blend_over(src[x], from_rgb565(dst[x])));
        }
      }
    }
  }
}
