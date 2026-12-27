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
    plutovg_canvas_clip_preserve(ctx);
    return R::Done;
  } else if (is("fill") || is("stroke") || is("fillRect") || is("strokeRect") || is("clear") ||
             is("fillText") || is("strokeText")) {
    plutovg_color_t paint = {};
    const bool clear = is("clear");
    if (!clear && plutovg_color_parse(&paint, color, -1) <= 0) {
      return R::Error;
    }
    plutovg_canvas_set_color(ctx, &paint);
    plutovg_canvas_set_opacity(ctx, clear ? 1 : opacity);
    plutovg_canvas_set_line_width(ctx, line_width);
    if (clear) {
      plutovg_canvas_set_operator(ctx, PLUTOVG_OPERATOR_SRC);
    }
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
    ++slot->segments;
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
