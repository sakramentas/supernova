// SPDX-License-Identifier: MIT
#include "desktop/screenshot.h"

#include <algorithm>
#include <cstring>
#include <plutovg.h>

#include "abi/engine_api.h"

static uint32_t opaque(unsigned red, unsigned green, unsigned blue) {
  return 0xff000000 | red << 16 | green << 8 | blue;
}

Image image_of_page(const unsigned short *pixels, int width, int height) {
  Image image = {width, height, std::vector<uint32_t>((size_t)width * height)};
  for (size_t i = 0; i < image.pixels.size(); i++) {
    unsigned pixel = pixels[i];
    unsigned red = (pixel >> 11) * 255 / 31;
    unsigned green = (pixel >> 5 & 63) * 255 / 63;
    unsigned blue = (pixel & 31) * 255 / 31;
    image.pixels[i] = opaque(red, green, blue);
  }
  return image;
}

static unsigned clip8(float value) {
  return (unsigned)std::min(std::max(value, 0.f), 255.f);
}

// The colour of one pixel. The numbers are those of the standards BT.601 and BT.709.
static uint32_t color_at(const MediaFrame &frame, int x, int y) {
  float luma = frame.plane[0][y * frame.stride[0] + x];
  int chroma_at = y / 2 * frame.stride[1] + x / 2;
  float u = frame.plane[1][chroma_at] - 128.f;
  float v = frame.plane[2][chroma_at] - 128.f;
  if (!frame.full_range) {
    luma = (luma - 16) * 1.164f;
    u *= 1.138f;
    v *= 1.138f;
  }
  if (frame.bt709) {
    return opaque(clip8(luma + 1.5748f * v), clip8(luma - .1873f * u - .4681f * v),
                  clip8(luma + 1.8556f * u));
  }
  return opaque(clip8(luma + 1.402f * v), clip8(luma - .3441f * u - .7141f * v),
                clip8(luma + 1.772f * u));
}

Image image_of_video(const MediaFrame &frame, int width, int height) {
  Image image = {width, height, std::vector<uint32_t>((size_t)width * height)};
  for (int y = 0; y < height; y++) {
    for (int x = 0; x < width; x++) {
      image.pixels[(size_t)y * width + x] =
          color_at(frame, x * frame.width / width, y * frame.height / height);
    }
  }
  return image;
}

void draw_video_behind_page(Image *image, const unsigned short *page, const MediaFrame &frame,
                            const int rect[4]) {
  int left = rect[0];
  int top = rect[1];
  Image video = image_of_video(frame, rect[2], rect[3]);
  for (int y = std::max(0, top); y < std::min(image->height, top + video.height); y++) {
    for (int x = std::max(0, left); x < std::min(image->width, left + video.width); x++) {
      size_t at = (size_t)y * image->width + x;
      if (page[at] == VIDEO_KEY_COLOR) {
        image->pixels[at] = video.pixels[(size_t)(y - top) * video.width + (x - left)];
      }
    }
  }
}

bool write_png(const Image &image, const std::string &path) {
  plutovg_surface_t *surface = plutovg_surface_create(image.width, image.height);
  unsigned char *data = plutovg_surface_get_data(surface);
  int stride = plutovg_surface_get_stride(surface);
  for (int y = 0; y < image.height; y++) {
    memcpy(data + y * stride, &image.pixels[(size_t)y * image.width], (size_t)image.width * 4);
  }
  bool good = plutovg_surface_write_to_png(surface, path.c_str());
  plutovg_surface_destroy(surface);
  return good;
}
