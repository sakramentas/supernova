// SPDX-License-Identifier: MIT
//
// PagePainter: gradients, and the fine dots that make them look smooth on the head unit's screen.
#include <algorithm>
#include <cmath>

#include "engine/render/drawing.h"
#include "engine/render/page_painter.h"
#include "engine/render/pixels.h"

using namespace litehtml;

using GradientStops = std::vector<plutovg_gradient_stop_t>;

static GradientStops to_stops(const background_layer::gradient_base &gradient) {
  GradientStops stops;
  for (const auto &point : gradient.color_points) {
    stops.push_back({point.offset, to_plutovg(point.color)});
  }
  return stops;
}

static void add_stops(ItemHash &hash, const GradientStops &stops) {
  for (const plutovg_gradient_stop_t &stop : stops) {
    hash.add_fine(stop.offset);
    hash.add_fine(stop.color.r).add_fine(stop.color.g).add_fine(stop.color.b);
    hash.add_fine(stop.color.a);
  }
}

// The place of a point; ItemHash counts it from the top of the page.
static position point_box(const pointF &point) {
  return position(point.x, point.y, 0, 0);
}

void PagePainter::draw_linear_gradient(uint_ptr, const Layer &layer,
                                       const Layer::linear_gradient &gradient,
                                       const clipping *clip) {
  const GradientStops stops = to_stops(gradient);
  if (stops.empty()) {
    return;
  }
  ItemHash hash = hash_of(ItemKind::LINEAR_GRADIENT);
  hash.add(layer).add(point_box(gradient.start)).add(point_box(gradient.end));
  add_stops(hash, stops);
  if (!begin_gradient(layer, clip, hash)) {
    return;
  }
  {
    ClippedCanvas canvas(*this, clip);
    plutovg_canvas_set_linear_gradient(canvas, gradient.start.x, gradient.start.y, gradient.end.x,
                                       gradient.end.y, PLUTOVG_SPREAD_METHOD_PAD, stops.data(),
                                       (int)stops.size(), nullptr);
    fill_layer(canvas, layer);
  }
  dither(layer, clip);
}

void PagePainter::draw_radial_gradient(uint_ptr, const Layer &layer,
                                       const Layer::radial_gradient &gradient,
                                       const clipping *clip) {
  const GradientStops stops = to_stops(gradient);
  if (stops.empty()) {
    return;
  }
  const pointF &radius = gradient.radius;
  ItemHash hash = hash_of(ItemKind::RADIAL_GRADIENT);
  hash.add(layer).add(point_box(gradient.position)).add_length(radius.x).add_length(radius.y);
  add_stops(hash, stops);
  if (!begin_gradient(layer, clip, hash)) {
    return;
  }
  {
    // plutovg knows circles only. The matrix makes the ellipse of it.
    const float y_scale = radius.x > 0 ? radius.y / radius.x : 1;
    const plutovg_matrix_t matrix = {1, 0, 0, y_scale, gradient.position.x, gradient.position.y};
    ClippedCanvas canvas(*this, clip);
    plutovg_canvas_set_radial_gradient(canvas, 0, 0, radius.x, 0, 0, 0, PLUTOVG_SPREAD_METHOD_PAD,
                                       stops.data(), (int)stops.size(), &matrix);
    fill_layer(canvas, layer);
  }
  dither(layer, clip);
}

// The color at `position`, 0 to 1, between the stops.
static plutovg_color_t color_at(const GradientStops &stops, float position) {
  size_t before = 0;
  while (before + 1 < stops.size() && stops[before + 1].offset <= position) {
    before++;
  }
  const plutovg_color_t from = stops[before].color;
  if (before + 1 == stops.size() || stops[before + 1].offset <= stops[before].offset) {
    return from;
  }
  const plutovg_color_t to = stops[before + 1].color;
  const float distance = stops[before + 1].offset - stops[before].offset;
  const float part = std::max(0.f, (position - stops[before].offset) / distance);
  return {from.r + (to.r - from.r) * part, from.g + (to.g - from.g) * part,
          from.b + (to.b - from.b) * part, from.a + (to.a - from.a) * part};
}

static float to_radians(float degrees) {
  return degrees * 3.14159265f / 180;
}

// plutovg has no gradient of this kind, so it is drawn as slices of one color each.
void PagePainter::draw_conic_gradient(uint_ptr, const Layer &layer,
                                      const Layer::conic_gradient &gradient, const clipping *clip) {
  const GradientStops stops = to_stops(gradient);
  if (stops.empty()) {
    return;
  }
  ItemHash hash = hash_of(ItemKind::CONIC_GRADIENT);
  hash.add(layer).add(point_box(gradient.position));
  hash.add_length(gradient.angle).add_length(gradient.radius);
  add_stops(hash, stops);
  if (!begin_item(layer.border_box, clip, hash)) {
    return;
  }

  const int SLICES = 120;
  const float DEGREES = 360.f / SLICES;
  const float OVERLAP = .4f; // else the background shines through between the smoothed edges
  ClippedCanvas canvas(*this, clip);
  Path box;
  add_rounded_rect(box, layer.border_box, layer.border_radius);
  plutovg_canvas_clip_path(canvas, box);
  const float center_x = gradient.position.x;
  const float center_y = gradient.position.y;
  const float radius = gradient.radius + 2;
  for (int i = 0; i < SLICES; i++) {
    // CSS counts from the top, cosine and sine from the right.
    const float from = to_radians(gradient.angle - 90 + i * DEGREES);
    const float to = from + to_radians(DEGREES + OVERLAP);
    Path slice;
    plutovg_path_move_to(slice, center_x, center_y);
    plutovg_path_line_to(slice, center_x + cosf(from) * radius, center_y + sinf(from) * radius);
    plutovg_path_line_to(slice, center_x + cosf(to) * radius, center_y + sinf(to) * radius);
    plutovg_path_close(slice);
    const plutovg_color_t color = color_at(stops, i / (float)SLICES);
    plutovg_canvas_set_color(canvas, &color);
    plutovg_canvas_fill_path(canvas, slice);
  }
}

bool PagePainter::begin_gradient(const Layer &layer, const clipping *clip, const ItemHash &hash) {
  // The background of the page fills the window, whatever the size of its element.
  return layer.is_root ? begin_item(pass_area(), nullptr, hash)
                       : begin_item(layer.border_box, clip, hash);
}

// Fills the box of a background with the paint that the canvas has.
void PagePainter::fill_layer(plutovg_canvas_t *canvas, const Layer &layer) {
  Path path;
  if (layer.is_root) {
    const position area = pass_area();
    plutovg_path_add_rect(path, area.x, area.y, area.width, area.height);
  } else if (has_rounded_corners(layer.border_radius)) {
    add_rounded_rect(path, layer.border_box, layer.border_radius);
  } else {
    const position box = layer.clip_box.intersect(layer.border_box);
    plutovg_path_add_rect(path, box.x, box.y, box.width, box.height);
  }
  plutovg_canvas_fill_path(canvas, path);
}

// The noise for one pixel: up to 7 for red and blue and up to 3 for green, which is just below one
// step of the screen's colors. `strength`: 0 to 15.
static constexpr uint32_t noise(uint32_t strength) {
  return (strength >> 1) << 16 | (strength >> 2) << 8 | strength >> 1;
}

// An ordered (Bayer) pattern: each strength once, neighbours far apart.
static const uint32_t NOISE[4][4] = {
    {noise(0), noise(8), noise(2), noise(10)},
    {noise(12), noise(4), noise(14), noise(6)},
    {noise(3), noise(11), noise(1), noise(9)},
    {noise(15), noise(7), noise(13), noise(5)},
};

// The head unit's screen knows only 32 steps of red and blue and 64 of green, so a gradient would
// show as broad stripes. to_rgb565() cuts the lower bits off; the noise that is added here first
// makes some of the pixels reach the next step, the more the closer the color is to it. From a
// distance the eye sees the color in between, as with the dots in a newspaper.
//
// The pattern belongs to the page and not to the window, so bands fit together when it scrolls.
// It is left out in a layer with an opacity, whose pixels are mixed once more, and under a
// transform, where the box is no upright rectangle.
void PagePainter::dither(const Layer &layer, const clipping *clip) {
  if (is_transformed() || !layers_.is_page()) {
    return;
  }
  ClipRect area = visible_area(clip);
  if (!layer.is_root) {
    const position box = layer.clip_box.intersect(layer.border_box);
    area.x0 = std::max(area.x0, round_to_int(box.x));
    area.y0 = std::max(area.y0, round_to_int(box.y));
    area.x1 = std::min(area.x1, round_to_int(box.right()));
    area.y1 = std::min(area.y1, round_to_int(box.bottom()));
  }
  for (int y = area.y0; y < area.y1; y++) {
    uint32_t *row = layers_.row(y);
    const uint32_t *row_noise = NOISE[(y + (int)scroll_top_) & 3];
    // Each of the four columns of the pattern by itself, so that the inner loop has nothing to look
    // up. On a page with a gradient behind everything this loop used to be the most expensive one.
    for (int x0 = area.x0; x0 < std::min(area.x0 + 4, area.x1); x0++) {
      const uint32_t column_noise = row_noise[x0 & 3];
      for (int x = x0; x < area.x1; x += 4) {
        row[x] = add_saturated(row[x], column_noise);
      }
    }
  }
}
