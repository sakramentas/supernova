// SPDX-License-Identifier: MIT
// Render into premultiplied native surfaces. The page only exchanges RGBA on explicit
// getImageData/putImageData, and ordinary drawing never serializes pixels through the DOM.
#include "engine/render/images.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include "engine/text.h"

namespace {
constexpr int MAX_PIXELS = 2 * 1024 * 1024;

// Rectangles, text and images must not discard a path under construction.
struct SavedPath {
  plutovg_canvas_t *context;
  Path path;

  explicit SavedPath(plutovg_canvas_t *ctx) : context(ctx) {
    plutovg_path_add_path(path, plutovg_canvas_get_path(ctx), nullptr);
  }

  ~SavedPath() {
    plutovg_canvas_new_path(context);
    plutovg_canvas_add_path(context, path);
  }
};

bool copy_pixels(Image &image, bool write, const float *v, unsigned char *pixels, size_t length) {
  const int x = (int)v[0], y = (int)v[1], width = (int)v[2], height = (int)v[3];
  if (!pixels || width <= 0 || height <= 0 || width * height > MAX_PIXELS ||
      length != (size_t)width * height * 4) {
    return false;
  }

  auto *surface = image.surface.get();
  unsigned char *data = plutovg_surface_get_data(surface);
  const int stride = plutovg_surface_get_stride(surface);
  const int left = std::max(0, -x);
  const int columns = std::min(width, image.width - x) - left;
  if (columns <= 0) {
    return true;
  }
  for (int row = std::max(0, -y); row < std::min(height, image.height - y); ++row) {
    auto *rgba = pixels + (row * width + left) * 4;
    auto *argb = data + (row + y) * stride + (x + left) * 4;
    if (write) {
      plutovg_convert_rgba_to_argb(argb, rgba, columns, 1, columns * 4);
    } else {
      plutovg_convert_argb_to_rgba(rgba, argb, columns, 1, columns * 4);
    }
  }
  return true;
}

bool reset(CanvasSurface &slot, int id, int width, int height) {
  SurfacePtr pixels(plutovg_surface_create(width, height));
  if (!pixels) {
    return false;
  }
  CanvasPtr canvas(plutovg_canvas_create(pixels.get()));
  if (!canvas) {
    return false;
  }
  slot = CanvasSurface{};
  slot.id = id;
  slot.image.width = width;
  slot.image.height = height;
  slot.image.surface = std::move(pixels);
  slot.context = std::move(canvas);
  return true;
}

// "linear x0 y0 x1 y1|offset color|..." or "radial x0 y0 r0 x1 y1 r1|offset color|...", see
// CanvasGradient in dom/canvas.js. Everything else is a plain color.
bool set_paint(plutovg_canvas_t *context, const char *paint) {
  const bool is_linear = !strncmp(paint, "linear ", 7);
  if (!is_linear && strncmp(paint, "radial ", 7) != 0) {
    plutovg_color_t color;
    if (plutovg_color_parse(&color, paint, -1) <= 0) {
      return false;
    }
    plutovg_canvas_set_color(context, &color);
    return true;
  }
  constexpr int MAX_STOPS = 16;
  float v[6] = {};
  char *rest = const_cast<char *>(paint) + 7;
  for (int i = 0; i < (is_linear ? 4 : 6); ++i) {
    v[i] = strtof(rest, &rest);
  }
  plutovg_gradient_stop_t stops[MAX_STOPS];
  int count = 0;
  while (*rest == '|' && count < MAX_STOPS) {
    plutovg_gradient_stop_t &stop = stops[count++];
    stop.offset = strtof(rest + 1, &rest);
    rest += *rest == ' ';
    const char *end = strchr(rest, '|');
    const int length = (int)(end ? end - rest : strlen(rest));
    if (plutovg_color_parse(&stop.color, rest, length) <= 0) {
      return false;
    }
    rest += length;
  }
  if (!count) {
    return false;
  }
  if (is_linear) {
    plutovg_canvas_set_linear_gradient(context, v[0], v[1], v[2], v[3], PLUTOVG_SPREAD_METHOD_PAD,
                                       stops, count, nullptr);
  } else {
    plutovg_canvas_set_radial_gradient(context, v[3], v[4], v[5], v[0], v[1], v[2],
                                       PLUTOVG_SPREAD_METHOD_PAD, stops, count, nullptr);
  }
  return true;
}

// The arc that joins two lines: from the current point to (x1, y1), and from there to (x2, y2).
void arc_between(plutovg_canvas_t *context, float x1, float y1, float x2, float y2, float radius) {
  float x0, y0;
  plutovg_canvas_get_current_point(context, &x0, &y0);
  const float in_x = x0 - x1, in_y = y0 - y1, out_x = x2 - x1, out_y = y2 - y1;
  const float in = hypotf(in_x, in_y), out = hypotf(out_x, out_y);
  const float cross = in_x * out_y - in_y * out_x;
  if (in * out == 0 || radius <= 0 || fabsf(cross) < 1e-4f * in * out) {
    plutovg_canvas_line_to(context, x1, y1); // the lines have no corner
    return;
  }
  const float cosine = std::clamp((in_x * out_x + in_y * out_y) / (in * out), -1.f, 1.f);
  const float reach = radius / tanf(acosf(cosine) / 2);
  plutovg_canvas_line_to(context, x1 + in_x / in * reach, y1 + in_y / in * reach);
  plutovg_canvas_arc_to(context, radius, radius, 0, false, cross < 0, x1 + out_x / out * reach,
                        y1 + out_y / out * reach);
}

bool valid(const plutovg_matrix_t &m) {
  return fabsf(m.a) <= 64 && fabsf(m.b) <= 64 && fabsf(m.c) <= 64 && fabsf(m.d) <= 64 &&
         fabsf(m.e) <= 16384 && fabsf(m.f) <= 16384;
}
} // namespace

void ImageStore::clear_canvases() {
  for (auto &slot : canvases_) {
    bytes_ -= slot.image.bytes;
    slot = CanvasSurface{};
  }
}

CanvasResult ImageStore::canvas(int id, const char *op, const float *v, const char *color,
                                float opacity, float line_width, unsigned char *pixels,
                                size_t length, const char *source) {
  using R = CanvasResult;
  const auto is = [op](const char *value) { return !strcmp(op, value); };
  CanvasSurface *slot = nullptr, *free_slot = nullptr;
  int remaining = MAX_PIXELS;
  for (auto &candidate : canvases_) {
    if (candidate.id == id) {
      slot = &candidate;
    } else if (!candidate.id) {
      free_slot = &candidate;
    } else {
      remaining -= candidate.image.width * candidate.image.height;
    }
  }
  if (is("reset")) {
    const int w = (int)v[0], h = (int)v[1];
    if (!slot) {
      slot = free_slot;
    }
    if (!slot || w <= 0 || h <= 0 || w > 4096 || h > 4096 || w * h > remaining) {
      return R::Error;
    }
    const size_t wanted = (size_t)w * h * 4;
    const size_t old = slot->image.bytes;
    if (wanted > old) {
      make_room(wanted - old);
    }
    if (bytes_ - old > ROOM - wanted || !reset(*slot, id, w, h)) {
      return R::Error;
    }
    bytes_ = bytes_ - old + wanted;
    slot->image.bytes = wanted;
    return R::Changed;
  }
  if (!slot) {
    return R::Error;
  }
  if (is("release")) {
    bytes_ -= slot->image.bytes;
    *slot = CanvasSurface{};
    return R::Done;
  }

  auto *ctx = slot->context.get();
  auto &image = slot->image;
  const auto fill_rule = v[0] == 1 ? PLUTOVG_FILL_RULE_EVEN_ODD : PLUTOVG_FILL_RULE_NON_ZERO;
  if (is("copy")) {
    // A network image may be displayed, but never exposes pixels without CORS verification.
    const Image *input = nullptr;
    bool readable = false;
    if (!strncmp(source, "canvas:", 7)) {
      const int other = atoi(source + 7);
      for (const auto &from : canvases_) {
        if (from.id == other && other > 0) {
          input = &from.image;
          readable = from.readable;
        }
      }
    } else {
      input = completed(source);
      readable = !strncmp(source, "data:", 5);
    }
    if (!input || !input->surface || input == &image || v[2] <= 0 || v[3] <= 0 || v[6] <= 0 ||
        v[7] <= 0) {
      return R::Error;
    }
    auto *texture = input->surface.get();
    const float sx = v[6] / v[2], sy = v[7] / v[3];
    const plutovg_matrix_t matrix = {sx * input->width / plutovg_surface_get_width(texture),
                                     0,
                                     0,
                                     sy * input->height / plutovg_surface_get_height(texture),
                                     v[4] - v[0] * sx,
                                     v[5] - v[1] * sy};
    if (!valid(matrix)) {
      return R::Error;
    }
    SavedPath kept(ctx);
    slot->readable &= readable;
    plutovg_canvas_save(ctx);
    plutovg_canvas_set_opacity(ctx, opacity);
    plutovg_canvas_set_texture(ctx, texture, PLUTOVG_TEXTURE_TYPE_PLAIN, 1, &matrix);
    plutovg_canvas_fill_rect(ctx, v[4], v[5], v[6], v[7]);
    plutovg_canvas_restore(ctx);
  } else if (is("read") || is("write")) {
    if (is("read") && !slot->readable) {
      return R::Error;
    }
    if (!copy_pixels(image, is("write"), v, pixels, length)) {
      return R::Error;
    }
    if (is("read")) {
      return R::Done;
    }
  } else if (is("begin")) {
    plutovg_canvas_new_path(ctx);
    slot->segments = 0;
    return R::Done;
  } else if (is("save") || is("restore")) {
    if (is("save") && slot->depth < 16) {
      ++slot->depth;
      plutovg_canvas_save(ctx);
    } else if (is("restore") && slot->depth) {
      --slot->depth;
      plutovg_canvas_restore(ctx);
    } else {
      return R::Error;
    }
    return R::Done;
  } else if (is("transform") || is("set")) {
    plutovg_matrix_t m = {v[0], v[1], v[2], v[3], v[4], v[5]};
    if (!is("set")) {
      plutovg_matrix_t current;
      plutovg_canvas_get_matrix(ctx, &current);
      plutovg_matrix_multiply(&m, &m, &current);
    }
    if (!valid(m)) {
      return R::Error;
    }
    plutovg_canvas_set_matrix(ctx, &m);
    return R::Done;
  } else if (is("clip")) {
    plutovg_canvas_set_fill_rule(ctx, fill_rule);
    plutovg_canvas_clip_preserve(ctx);
    return R::Done;
  } else if (is("dash")) {
    plutovg_canvas_set_dash(ctx, v[0], v + 2, std::clamp((int)v[1], 0, 6));
    return R::Done;
  } else if (is("ends")) {
    plutovg_canvas_set_line_cap(ctx, (plutovg_line_cap_t)std::clamp((int)v[0], 0, 2));
    plutovg_canvas_set_line_join(ctx, (plutovg_line_join_t)std::clamp((int)v[1], 0, 2));
    plutovg_canvas_set_miter_limit(ctx, v[2]);
    return R::Done;
  } else if (is("fill") || is("stroke") || is("fillRect") || is("strokeRect") || is("clear") ||
             is("fillText") || is("strokeText")) {
    const bool clear = is("clear");
    if (!set_paint(ctx, clear ? "transparent" : color)) {
      return R::Error;
    }
    plutovg_canvas_set_opacity(ctx, clear ? 1 : opacity);
    plutovg_canvas_set_line_width(ctx, line_width);
    if (clear) {
      plutovg_canvas_set_operator(ctx, PLUTOVG_OPERATOR_SRC);
    }
    plutovg_canvas_set_fill_rule(ctx, is("fill") ? fill_rule : PLUTOVG_FILL_RULE_NON_ZERO);
    if (is("fill")) {
      plutovg_canvas_fill_preserve(ctx);
    } else if (is("stroke")) {
      plutovg_canvas_stroke_preserve(ctx);
    } else {
      SavedPath kept(ctx);
      if (is("fillText") || is("strokeText")) {
        if (!(v[2] > 0 && v[2] <= 256) || strlen(source) > 4096) {
          return R::Error;
        }
        Font font = {};
        font.face = v[3] ? FONT_SEMIBOLD : FONT_REGULAR;
        font.size = v[2];
        font_measure(font);
        Path letters;
        text_path(letters, font, v[0], v[1], source);
        if (is("fillText")) {
          plutovg_canvas_fill_path(ctx, letters);
        } else {
          plutovg_canvas_stroke_path(ctx, letters);
        }
      } else if (is("strokeRect")) {
        plutovg_canvas_stroke_rect(ctx, v[0], v[1], v[2], v[3]);
      } else {
        plutovg_canvas_fill_rect(ctx, v[0], v[1], v[2], v[3]);
      }
    }
    if (clear) {
      plutovg_canvas_set_operator(ctx, PLUTOVG_OPERATOR_SRC_OVER);
    }
  } else {
    if (slot->segments >= 4096) {
      return R::Error;
    }
    const bool is_first = slot->segments++ == 0;
    if (is_first && (is("line") || is("quad") || is("cubic") || is("corner"))) {
      plutovg_canvas_move_to(ctx, v[0], v[1]); // else it would begin in the corner of the canvas
    }
    if (is("move")) {
      plutovg_canvas_move_to(ctx, v[0], v[1]);
    } else if (is("line")) {
      plutovg_canvas_line_to(ctx, v[0], v[1]);
    } else if (is("close")) {
      plutovg_canvas_close_path(ctx);
    } else if (is("rect")) {
      plutovg_canvas_rect(ctx, v[0], v[1], v[2], v[3]);
    } else if (is("arc") && v[2] >= 0) {
      plutovg_canvas_arc(ctx, v[0], v[1], v[2], v[3], v[4], v[5] != 0);
    } else if (is("corner")) {
      arc_between(ctx, v[0], v[1], v[2], v[3], v[4]);
    } else if (is("quad")) {
      plutovg_canvas_quad_to(ctx, v[0], v[1], v[2], v[3]);
    } else if (is("cubic")) {
      plutovg_canvas_cubic_to(ctx, v[0], v[1], v[2], v[3], v[4], v[5]);
    } else {
      return R::Error;
    }
    return R::Done;
  }
  ++image.revision;
  return R::Changed;
}
