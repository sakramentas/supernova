// SPDX-License-Identifier: MIT
#include "engine/site_app_icons.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <memory>

#include <plutovg.h>

#include "engine/text.h"
#include "engine/view.h"

namespace {

struct SurfaceDeleter {
  void operator()(plutovg_surface_t *surface) const { plutovg_surface_destroy(surface); }
};

struct CanvasDeleter {
  void operator()(plutovg_canvas_t *canvas) const { plutovg_canvas_destroy(canvas); }
};

using Surface = std::unique_ptr<plutovg_surface_t, SurfaceDeleter>;
using Canvas = std::unique_ptr<plutovg_canvas_t, CanvasDeleter>;

/* The menu of the head unit writes the app's name so close to the icon that a tile without a margin
 * covers it. The sizes of the tiles in the files of SITE_APP_ICON_SIZES: */
constexpr int TILE_SIZES[SITE_APP_ICONS] = {62, 60, 126};

/* The share of the tile's side for an image that does not fill it. */
constexpr float IMAGE_SHARE = .7f;

/* A tiny image is not enlarged more than this on the largest tile. It would look blurred. */
constexpr float MAX_ENLARGEMENT = 4;

/* The colour of the tile behind an image that does not fill it: nearly white. */
constexpr uint32_t LIGHT_TILE = 0xf4f6fa;

/* The premultiplied ARGB pixels of a surface. */
struct Pixels {
  uint32_t *data;
  int stride; // in pixels
  int width;
  int height;

  explicit Pixels(plutovg_surface_t *surface)
      : data((uint32_t *)plutovg_surface_get_data(surface)),
        stride(plutovg_surface_get_stride(surface) / 4), width(plutovg_surface_get_width(surface)),
        height(plutovg_surface_get_height(surface)) {}

  uint32_t at(int x, int y) const { return data[y * stride + x]; }

  uint32_t at_or_transparent(int x, int y) const {
    return x >= 0 && y >= 0 && x < width && y < height ? at(x, y) : 0;
  }
};

int longer_side(plutovg_surface_t *image) {
  return std::max(plutovg_surface_get_width(image), plutovg_surface_get_height(image));
}

/* The mean colour of the pixels x0..x1-1, y0..y1-1. What lies outside the image counts as
 * transparent. */
uint32_t mean_color(const Pixels &image, int x0, int y0, int x1, int y1) {
  const unsigned count = (unsigned)((x1 - x0) * (y1 - y0));
  unsigned sums[4] = {0};
  for (int y = std::max(y0, 0); y < std::min(y1, image.height); y++) {
    for (int x = std::max(x0, 0); x < std::min(x1, image.width); x++) {
      const uint32_t pixel = image.at(x, y);
      for (int channel = 0; channel < 4; channel++) {
        sums[channel] += pixel >> (8 * channel) & 255;
      }
    }
  }
  uint32_t mean = 0;
  for (int channel = 0; channel < 4; channel++) {
    mean |= (sums[channel] + count / 2) / count << (8 * channel);
  }
  return mean;
}

/* The colour at a place between pixels, mixed from the four around it. */
uint32_t mixed_color(const Pixels &image, float x, float y) {
  const int left = (int)floorf(x);
  const int top = (int)floorf(y);
  const float right_share = x - (float)left;
  const float lower_share = y - (float)top;
  float sums[4] = {.5f, .5f, .5f, .5f};
  for (int row = 0; row < 2; row++) {
    for (int column = 0; column < 2; column++) {
      const float share =
          (row ? lower_share : 1 - lower_share) * (column ? right_share : 1 - right_share);
      const uint32_t pixel = image.at_or_transparent(left + column, top + row);
      for (int channel = 0; channel < 4; channel++) {
        sums[channel] += share * (float)(pixel >> (8 * channel) & 255);
      }
    }
  }
  uint32_t color = 0;
  for (int channel = 0; channel < 4; channel++) {
    color |= (uint32_t)std::min(sums[channel], 255.f) << (8 * channel);
  }
  return color;
}

/* The image centred in a square of size x size pixels. When it gets smaller, every new pixel is the
 * mean of those that it stands for; when it gets larger, a mixture of its neighbours. plutovg
 * itself would take only one pixel, which looks ragged. */
Surface resized_to_square(plutovg_surface_t *image, int size) {
  Surface square(plutovg_surface_create(size, size));
  if (!square) {
    return nullptr;
  }
  const Pixels from(image);
  const Pixels to(square.get());
  const int side = longer_side(image);
  const int margin_left = (side - from.width) / 2;
  const int margin_top = (side - from.height) / 2;
  if (size > side) {
    const float scale = (float)side / (float)size;
    for (int y = 0; y < size; y++) {
      for (int x = 0; x < size; x++) {
        to.data[y * to.stride + x] =
            mixed_color(from, ((float)x + .5f) * scale - .5f - (float)margin_left,
                        ((float)y + .5f) * scale - .5f - (float)margin_top);
      }
    }
    return square;
  }
  for (int y = 0; y < size; y++) {
    const int y0 = y * side / size;
    const int y1 = std::max(y0 + 1, (y + 1) * side / size);
    for (int x = 0; x < size; x++) {
      const int x0 = x * side / size;
      const int x1 = std::max(x0 + 1, (x + 1) * side / size);
      to.data[y * to.stride + x] =
          mean_color(from, x0 - margin_left, y0 - margin_top, x1 - margin_left, y1 - margin_top);
    }
  }
  return square;
}

/* True if the image was made to fill a tile: a square without holes near its corners. */
bool fills_tile(plutovg_surface_t *image) {
  const Pixels pixels(image);
  const int width = pixels.width;
  const int height = pixels.height;
  const int near_x = width / 12;
  const int near_y = height / 12;
  for (int x : {near_x, width - 1 - near_x}) {
    for (int y : {near_y, height - 1 - near_y}) {
      const uint32_t alpha = pixels.at(x, y) >> 24;
      if (alpha < 250) {
        return false;
      }
    }
  }
  return width >= 60 && abs(width - height) * 10 < width;
}

/* Fills the present path of the canvas, which has size x size pixels, with the image in its
 * middle. */
void fill_with_image(plutovg_canvas_t *canvas, plutovg_surface_t *image, int size, int image_size) {
  const Surface resized = resized_to_square(image, image_size);
  if (!resized) {
    return;
  }
  const float margin = (float)((size - image_size) / 2);
  const plutovg_matrix_t move = {1, 0, 0, 1, margin, margin};
  plutovg_canvas_set_texture(canvas, resized.get(), PLUTOVG_TEXTURE_TYPE_PLAIN, 1, &move);
  plutovg_canvas_fill(canvas);
}

void draw_letter(plutovg_surface_t *tile, const char *letter, int tile_size) {
  const Pixels pixels(tile);
  const int size = pixels.width;
  const float middle = size / 2.f;
  Font font{};
  font.face = 1; // semibold
  font.size = (float)(tile_size / 2 - 1) * 1.1f;
  const float x = middle - text_width(font, letter) / 2;
  const float baseline = middle + font.size * .36f;
  text_draw(pixels.data, pixels.stride, {0, 0, size, size}, font, x, baseline, letter, 0xffffffff);
}

std::string png_file(plutovg_surface_t *surface) {
  std::string file;
  plutovg_surface_write_to_png_stream(
      surface,
      [](void *to, void *data, int size) {
        ((std::string *)to)->append((const char *)data, (size_t)size);
      },
      &file);
  return file;
}

/* How large an image is drawn that does not fill the tile. */
int size_on_tile(plutovg_surface_t *image, int tile_size) {
  const float largest_tile = TILE_SIZES[SITE_APP_ICONS - 1];
  const float limit = (float)longer_side(image) * MAX_ENLARGEMENT / largest_tile;
  return (int)((float)tile_size * std::min(IMAGE_SHARE, limit));
}

/* A tile in the middle of a transparent picture. image: nullptr if there is none */
std::string draw_icon(int size, int tile_size, plutovg_surface_t *image, const char *letter,
                      uint32_t color) {
  const Surface tile(plutovg_surface_create(size, size));
  const Canvas canvas(plutovg_canvas_create(tile.get()));

  const bool image_fills_tile = image && fills_tile(image);
  const uint32_t tile_color = image && !image_fills_tile ? LIGHT_TILE : color;
  const float margin = (float)(size - tile_size) / 2;
  const float side = (float)tile_size - 2; // one pixel free on each side, for smooth edges
  plutovg_canvas_round_rect(canvas.get(), margin + 1, margin + 1, side, side, side / 4, side / 4);
  plutovg_canvas_set_rgb(canvas.get(), (tile_color >> 16 & 255) / 255.f,
                         (tile_color >> 8 & 255) / 255.f, (tile_color & 255) / 255.f);
  plutovg_canvas_fill_preserve(canvas.get());

  if (image) {
    fill_with_image(canvas.get(), image, size,
                    image_fills_tile ? tile_size : size_on_tile(image, tile_size));
  } else {
    draw_letter(tile.get(), letter, tile_size);
  }
  return png_file(tile.get());
}

} // namespace

SiteAppIcons draw_site_app_icons(const SiteAppIconSource &source, bool only_preview) {
  static const int SIZES[] = SITE_APP_ICON_SIZES;
  const Surface image(decode_image(source.image, source.image_size));
  SiteAppIcons icons;
  icons.image_side = image ? longer_side(image.get()) : 0;
  for (int i = 0; i < SITE_APP_ICONS; i++) {
    if (!only_preview || i == SITE_APP_PREVIEW_ICON) {
      const int tile_size = only_preview ? SIZES[i] : TILE_SIZES[i];
      icons.png[i] = draw_icon(SIZES[i], tile_size, image.get(), source.letter, source.color);
    }
  }
  return icons;
}
