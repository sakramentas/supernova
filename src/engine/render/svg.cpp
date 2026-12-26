// SPDX-License-Identifier: MIT
#include "engine/render/svg.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

#define NANOSVG_IMPLEMENTATION
#include "nanosvg/nanosvg.h"

#include "engine/render/drawing.h"

static const float DOTS_PER_INCH = 96;

// nanosvg keeps red in the lowest byte.
static plutovg_color_t to_plutovg(unsigned color, float opacity) {
  return {(color & 255) / 255.f, (color >> 8 & 255) / 255.f, (color >> 16 & 255) / 255.f,
          (color >> 24) / 255.f * opacity};
}

static bool set_gradient(plutovg_canvas_t *canvas, const NSVGpaint &paint, float opacity) {
  const NSVGgradient &gradient = *paint.gradient;
  std::vector<plutovg_gradient_stop_t> stops;
  for (int i = 0; i < gradient.nstops; i++) {
    stops.push_back({gradient.stops[i].offset, to_plutovg(gradient.stops[i].color, opacity)});
  }
  // nanosvg's matrix leads from the drawing to the gradient, plutovg wants the other way.
  const float *t = gradient.xform;
  const plutovg_matrix_t to_gradient = {t[0], t[1], t[2], t[3], t[4], t[5]};
  plutovg_matrix_t from_gradient;
  if (!plutovg_matrix_invert(&to_gradient, &from_gradient)) {
    return false;
  }
  if (paint.type == NSVG_PAINT_LINEAR_GRADIENT) {
    plutovg_canvas_set_linear_gradient(canvas, 0, 0, 0, 1, PLUTOVG_SPREAD_METHOD_PAD, stops.data(),
                                       (int)stops.size(), &from_gradient);
  } else {
    plutovg_canvas_set_radial_gradient(canvas, 0, 0, 1, gradient.fx, gradient.fy, 0,
                                       PLUTOVG_SPREAD_METHOD_PAD, stops.data(), (int)stops.size(),
                                       &from_gradient);
  }
  return true;
}

// Returns false if there is nothing to paint with.
static bool set_paint(plutovg_canvas_t *canvas, const NSVGpaint &paint, float opacity) {
  switch (paint.type) {
  case NSVG_PAINT_COLOR: {
    const plutovg_color_t color = to_plutovg(paint.color, opacity);
    plutovg_canvas_set_color(canvas, &color);
    return true;
  }
  case NSVG_PAINT_LINEAR_GRADIENT:
  case NSVG_PAINT_RADIAL_GRADIENT:
    return set_gradient(canvas, paint, opacity);
  default:
    return false;
  }
}

static plutovg_line_cap_t line_cap(const NSVGshape &shape) {
  switch (shape.strokeLineCap) {
  case NSVG_CAP_ROUND:
    return PLUTOVG_LINE_CAP_ROUND;
  case NSVG_CAP_SQUARE:
    return PLUTOVG_LINE_CAP_SQUARE;
  default:
    return PLUTOVG_LINE_CAP_BUTT;
  }
}

static plutovg_line_join_t line_join(const NSVGshape &shape) {
  switch (shape.strokeLineJoin) {
  case NSVG_JOIN_ROUND:
    return PLUTOVG_LINE_JOIN_ROUND;
  case NSVG_JOIN_BEVEL:
    return PLUTOVG_LINE_JOIN_BEVEL;
  default:
    return PLUTOVG_LINE_JOIN_MITER;
  }
}

static void add_outline(plutovg_path_t *path, const NSVGshape &shape) {
  for (const NSVGpath *part = shape.paths; part; part = part->next) {
    // A first point, then three more points for each cubic curve.
    plutovg_path_move_to(path, part->pts[0], part->pts[1]);
    for (int i = 0; i < part->npts - 1; i += 3) {
      const float *p = &part->pts[i * 2];
      plutovg_path_cubic_to(path, p[2], p[3], p[4], p[5], p[6], p[7]);
    }
    if (part->closed) {
      plutovg_path_close(path);
    }
  }
}

static void draw_shape(plutovg_canvas_t *canvas, const NSVGshape &shape) {
  Path path;
  add_outline(path, shape);
  if (set_paint(canvas, shape.fill, shape.opacity)) {
    plutovg_canvas_set_fill_rule(canvas, shape.fillRule == NSVG_FILLRULE_EVENODD
                                             ? PLUTOVG_FILL_RULE_EVEN_ODD
                                             : PLUTOVG_FILL_RULE_NON_ZERO);
    plutovg_canvas_fill_path(canvas, path);
  }
  if (shape.strokeWidth > 0 && set_paint(canvas, shape.stroke, shape.opacity)) {
    plutovg_canvas_set_line_width(canvas, shape.strokeWidth);
    plutovg_canvas_set_line_cap(canvas, line_cap(shape));
    plutovg_canvas_set_line_join(canvas, line_join(shape));
    plutovg_canvas_stroke_path(canvas, path);
  }
}

// Fits the drawing into the middle of the box.
static void draw_image(plutovg_canvas_t *canvas, const NSVGimage &image, float x, float y,
                       float width, float height) {
  if (image.width <= 0 || image.height <= 0) {
    return;
  }
  const float scale = std::min(width / image.width, height / image.height);
  plutovg_canvas_save(canvas);
  plutovg_canvas_translate(canvas, x + (width - image.width * scale) / 2,
                           y + (height - image.height * scale) / 2);
  plutovg_canvas_scale(canvas, scale, scale);
  for (const NSVGshape *shape = image.shapes; shape; shape = shape->next) {
    if (shape->flags & NSVG_FLAGS_VISIBLE) {
      draw_shape(canvas, *shape);
    }
  }
  plutovg_canvas_restore(canvas);
}

// By value, because nanosvg writes into the text that it reads.
static NSVGimage *parse(std::string code) {
  return nsvgParse(&code[0], "px", DOTS_PER_INCH);
}

plutovg_surface_t *rasterize_svg(std::string code, int *width, int *height) {
  const std::unique_ptr<NSVGimage, void (*)(NSVGimage *)> image(parse(std::move(code)), nsvgDelete);
  const float MAX_SIDE = 2000;
  if (!image || image->width <= 0 || image->height <= 0 || image->width >= MAX_SIDE ||
      image->height >= MAX_SIDE) {
    return nullptr;
  }
  // Small drawings get twice the pixels, so that they stay sharp where a page shows them larger.
  const int scale = image->width < 400 ? 2 : 1;
  plutovg_surface_t *surface =
      plutovg_surface_create((int)(image->width * scale), (int)(image->height * scale));
  const CanvasPtr canvas(plutovg_canvas_create(surface));
  draw_image(canvas.get(), *image, 0, 0, image->width * scale, image->height * scale);
  *width = (int)image->width;
  *height = (int)image->height;
  return surface;
}

SvgIcon::SvgIcon(std::string code) : code_(std::move(code)), image_(parse(code_)) {}

SvgIcon::~SvgIcon() {
  nsvgDelete(image_);
}

litehtml::size SvgIcon::size() const {
  return {image_->width, image_->height};
}

void SvgIcon::set_current_color(const litehtml::web_color &color) {
  static const std::string WORD = "currentColor";
  const uint32_t argb = to_argb(color);
  if (image_color_ == argb || code_.find(WORD) == std::string::npos) {
    return;
  }
  char hex[8];
  snprintf(hex, sizeof hex, "#%02x%02x%02x", color.red, color.green, color.blue);
  std::string colored = code_;
  for (size_t at = colored.find(WORD); at != std::string::npos; at = colored.find(WORD, at)) {
    colored.replace(at, WORD.size(), hex);
  }
  if (NSVGimage *image = parse(std::move(colored))) {
    nsvgDelete(image_);
    image_ = image;
  }
  image_color_ = argb;
}

void SvgIcon::draw(plutovg_canvas_t *canvas, const litehtml::position &box,
                   const litehtml::web_color &current_color) {
  set_current_color(current_color);
  draw_image(canvas, *image_, box.x, box.y, box.width, box.height);
}

SvgIcon &find_svg_icon(const std::string &code) {
  static std::unordered_map<std::string, std::unique_ptr<SvgIcon>> icons;
  std::unique_ptr<SvgIcon> &icon = icons[code];
  if (!icon) {
    icon = std::make_unique<SvgIcon>(code);
  }
  return *icon;
}
