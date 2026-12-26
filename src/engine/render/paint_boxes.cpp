// SPDX-License-Identifier: MIT
//
// PagePainter: plain backgrounds, borders and shadows of boxes.
#include <algorithm>
#include <cmath>

#include "engine/render/drawing.h"
#include "engine/render/page_painter.h"

using namespace litehtml;

void PagePainter::draw_solid_fill(uint_ptr, const Layer &layer, const web_color &color,
                                  const clipping *clip) {
  if (!color.alpha) {
    return;
  }
  if (layer.is_root) {
    // The background of the page fills the window, whatever the size of its element.
    if (begin_item(pass_area(), nullptr, hash_of(ItemKind::PAGE_BACKGROUND).add(color))) {
      fill_rect(pass_area(), to_argb(color), nullptr);
    }
    return;
  }
  if (!has_rounded_corners(layer.border_radius)) {
    draw_rect(layer.clip_box.intersect(layer.border_box), to_argb(color), clip);
    return;
  }
  if (!begin_item(layer.border_box, clip,
                  hash_of(ItemKind::ROUNDED_RECTANGLE).add(layer).add(color))) {
    return;
  }
  ClippedCanvas canvas(*this, clip);
  Path box;
  add_rounded_rect(box, layer.border_box, layer.border_radius);
  const plutovg_color_t canvas_color = to_plutovg(color);
  plutovg_canvas_set_color(canvas, &canvas_color);
  plutovg_canvas_fill_path(canvas, box);
}

// ---- borders ----

static bool is_visible(const border &side) {
  return (float)side.width > 0 && side.style > border_style_hidden && side.color.alpha;
}

// Every visible style is drawn as a solid line.
void PagePainter::draw_borders(uint_ptr, const borders &borders, const position &box, bool,
                               const clipping *clip) {
  const border *const sides[] = {&borders.left, &borders.top, &borders.right, &borders.bottom};
  if (std::none_of(std::begin(sides), std::end(sides),
                   [](const border *side) { return is_visible(*side); })) {
    return;
  }
  ItemHash hash = hash_of(ItemKind::BORDERS);
  hash.add(box).add(borders.radius);
  for (const border *side : sides) {
    hash.add_length(side->width).add((uint64_t)side->style).add(side->color);
  }
  if (!begin_item(box, clip, hash)) {
    return;
  }
  if (has_rounded_corners(borders.radius)) {
    draw_rounded_borders(borders, box, clip);
  } else {
    draw_straight_borders(borders, box, clip);
  }
}

void PagePainter::draw_straight_borders(const borders &borders, const position &box,
                                        const clipping *clip) {
  const border &top = borders.top;
  const border &bottom = borders.bottom;
  pixel_t sides_top = box.y;
  pixel_t sides_bottom = box.bottom();
  if (is_visible(top)) {
    fill_rect(position(box.x, box.y, box.width, top.width), to_argb(top.color), clip);
    sides_top += top.width;
  }
  if (is_visible(bottom)) {
    fill_rect(position(box.x, box.bottom() - bottom.width, box.width, bottom.width),
              to_argb(bottom.color), clip);
    sides_bottom -= bottom.width;
  }
  // The left and right side fill what is between the others, so translucent colors do not add up
  // in the corners.
  const pixel_t height = sides_bottom - sides_top;
  const border &left = borders.left;
  const border &right = borders.right;
  if (is_visible(left)) {
    fill_rect(position(box.x, sides_top, left.width, height), to_argb(left.color), clip);
  }
  if (is_visible(right)) {
    fill_rect(position(box.right() - right.width, sides_top, right.width, height),
              to_argb(right.color), clip);
  }
}

// The part of a box that belongs to one side of it: a wedge from its edge to the middle.
struct SideWedge {
  const border *side;

  struct {
    float x, y;
  } corners[4];
};

void PagePainter::draw_rounded_borders(const borders &borders, const position &box,
                                       const clipping *clip) {
  const border &left = borders.left;
  const border &top = borders.top;
  const border &right = borders.right;
  const border &bottom = borders.bottom;

  // The ring between the outer and the inner edge, through the even-odd rule.
  Path ring;
  add_rounded_rect(ring, box, borders.radius);
  margins widths;
  widths.left = left.width;
  widths.right = right.width;
  widths.top = top.width;
  widths.bottom = bottom.width;
  position inner_box = box;
  inner_box -= widths;
  border_radiuses inner_radii = borders.radius;
  inner_radii -= widths;
  if ((float)inner_box.width > 0 && (float)inner_box.height > 0) {
    add_rounded_rect(ring, inner_box, inner_radii);
  }

  ClippedCanvas canvas(*this, clip);
  plutovg_canvas_set_fill_rule(canvas, PLUTOVG_FILL_RULE_EVEN_ODD);
  const bool is_one_color = is_visible(left) && is_visible(top) && is_visible(right) &&
                            is_visible(bottom) && left.color == top.color &&
                            top.color == right.color && right.color == bottom.color;
  if (is_one_color) {
    const plutovg_color_t color = to_plutovg(top.color);
    plutovg_canvas_set_color(canvas, &color);
    plutovg_canvas_fill_path(canvas, ring);
    return;
  }

  // Each side draws the part of the ring that lies in its wedge.
  const float x0 = box.x;
  const float y0 = box.y;
  const float x1 = box.right();
  const float y1 = box.bottom();
  const float mid = std::min((float)box.width, (float)box.height) / 2;
  const SideWedge wedges[] = {
      {&top, {{x0, y0}, {x1, y0}, {x1 - mid, y0 + mid}, {x0 + mid, y0 + mid}}},
      {&right, {{x1, y0}, {x1, y1}, {x1 - mid, y1 - mid}, {x1 - mid, y0 + mid}}},
      {&bottom, {{x1, y1}, {x0, y1}, {x0 + mid, y1 - mid}, {x1 - mid, y1 - mid}}},
      {&left, {{x0, y1}, {x0, y0}, {x0 + mid, y0 + mid}, {x0 + mid, y1 - mid}}},
  };
  for (const SideWedge &wedge : wedges) {
    if (!is_visible(*wedge.side)) {
      continue;
    }
    Path outline;
    plutovg_path_move_to(outline, wedge.corners[0].x, wedge.corners[0].y);
    for (int i = 1; i < 4; i++) {
      plutovg_path_line_to(outline, wedge.corners[i].x, wedge.corners[i].y);
    }
    plutovg_path_close(outline);
    plutovg_canvas_save(canvas);
    plutovg_canvas_set_fill_rule(canvas, PLUTOVG_FILL_RULE_NON_ZERO);
    plutovg_canvas_clip_path(canvas, outline);
    plutovg_canvas_set_fill_rule(canvas, PLUTOVG_FILL_RULE_EVEN_ODD);
    const plutovg_color_t color = to_plutovg(wedge.side->color);
    plutovg_canvas_set_color(canvas, &color);
    plutovg_canvas_fill_path(canvas, ring);
    plutovg_canvas_restore(canvas);
  }
}

// ---- shadows ----

// Limits painting to what is outside of the box: a translucent box does not show its own shadow.
static void clip_out(plutovg_canvas_t *canvas, const position &box, const border_radiuses &radii) {
  const float FAR = 500; // further than any shadow reaches
  Path outside;
  plutovg_path_add_rect(outside, (float)box.x - FAR, (float)box.y - FAR, (float)box.width + 2 * FAR,
                        (float)box.height + 2 * FAR);
  add_rounded_rect(outside, box, radii);
  plutovg_canvas_set_fill_rule(canvas, PLUTOVG_FILL_RULE_EVEN_ODD);
  plutovg_canvas_clip_path(canvas, outside);
  plutovg_canvas_set_fill_rule(canvas, PLUTOVG_FILL_RULE_NON_ZERO);
}

// A real blur costs too much on the head unit. A few translucent boxes of growing size on top of
// each other look much the same. Shadows within a box (inset) are not drawn.
void PagePainter::draw_box_shadow(uint_ptr, const position &box, const border_radiuses &radii,
                                  const shadow_paint &shadow, const clipping *clip) {
  if (shadow.inset || !shadow.color.alpha) {
    return;
  }
  const float blur = shadow.blur;
  const float spread = shadow.spread;
  const float reach = std::max(0.f, spread + blur);
  const float left = (float)box.x + (float)shadow.x;
  const float top = (float)box.y + (float)shadow.y;
  const position bounds(left - reach, top - reach, (float)box.width + 2 * reach,
                        (float)box.height + 2 * reach);
  ItemHash hash = hash_of(ItemKind::SHADOW);
  hash.add(box).add(radii).add_length(blur).add_length(spread);
  hash.add_length(shadow.x).add_length(shadow.y).add(shadow.color);
  if (!begin_item(bounds, clip, hash)) {
    return;
  }

  const int rings = blur <= 1 ? 1 : std::min(8, 2 + (int)(blur / 4));
  // So strong that all of them together have the color's alpha.
  const float alpha = std::min(shadow.color.alpha / 255.f, .99f);
  const float ring_alpha = 1 - powf(1 - alpha, 1.f / rings);
  ClippedCanvas canvas(*this, clip);
  clip_out(canvas, box, radii);
  plutovg_canvas_set_rgba(canvas, shadow.color.red / 255.f, shadow.color.green / 255.f,
                          shadow.color.blue / 255.f, ring_alpha);
  for (int i = 0; i < rings; i++) {
    // From about half of the blur outside of the box's edge to as much inside.
    const float distance = rings == 1 ? 0 : blur * .8f * (1 - 2.f * i / (rings - 1)) * .6f;
    const float growth = spread + distance;
    const position ring(left - growth, top - growth, (float)box.width + 2 * growth,
                        (float)box.height + 2 * growth);
    if ((float)ring.width <= 0 || (float)ring.height <= 0) {
      continue;
    }
    border_radiuses ring_radii = radii;
    margins outwards;
    outwards.left = outwards.right = outwards.top = outwards.bottom = std::max(0.f, growth);
    ring_radii += outwards;
    ring_radii.fix_values(ring.width, ring.height);
    Path path;
    add_rounded_rect(path, ring, ring_radii);
    plutovg_canvas_fill_path(canvas, path);
  }
}
