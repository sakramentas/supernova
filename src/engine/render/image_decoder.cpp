// SPDX-License-Identifier: MIT
#include "engine/render/image_decoder.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <webp/decode.h>

#include "engine/render/svg.h"

// While a JPEG is being decoded, it takes up to 17 bytes for each pixel.
constexpr unsigned MAX_PIXELS = 4 << 20;

// ---- the size that a file claims to have ----

namespace {

struct Bytes {
  const unsigned char *data;
  unsigned size;

  bool begins_with(const char *text, unsigned length) const {
    return size >= length && memcmp(data, text, length) == 0;
  }

  // Beyond the end there are only zeros.
  unsigned at(unsigned place) const { return place < size ? data[place] : 0; }

  unsigned big16(unsigned place) const { return at(place) << 8 | at(place + 1); }

  unsigned big32(unsigned place) const { return big16(place) << 16 | big16(place + 2); }

  unsigned little16(unsigned place) const { return at(place + 1) << 8 | at(place); }
};

} // namespace

static double jpeg_pixels(const Bytes &file) {
  unsigned place = 2;
  while (place + 9 < file.size) {
    if (file.at(place) != 0xff) {
      place++;
      continue;
    }
    const unsigned marker = file.at(place + 1);
    // "Start of frame" has 13 numbers; the 3 in between mean something else.
    const bool is_frame =
        marker >= 0xc0 && marker <= 0xcf && marker != 0xc4 && marker != 0xc8 && marker != 0xcc;
    if (is_frame) {
      return (double)file.big16(place + 5) * file.big16(place + 7);
    }
    const bool has_length = marker > 0x01 && marker < 0xff && (marker < 0xd0 || marker > 0xd9);
    place += has_length ? 2 + file.big16(place + 2) : marker == 0xff ? 1 : 2;
  }
  return 0;
}

// 0 if this is another kind of file. In a double, because a file may claim anything.
static double claimed_pixels(const Bytes &file) {
  if (file.begins_with("\x89PNG", 4)) {
    return (double)file.big32(16) * file.big32(20);
  }
  if (file.begins_with("GIF8", 4)) {
    return (double)file.little16(6) * file.little16(8);
  }
  if (file.begins_with("BM", 2)) {
    return (double)file.little16(18) * file.little16(22);
  }
  if (file.begins_with("\xff\xd8", 2)) {
    return jpeg_pixels(file);
  }
  return 0;
}

// ---- decoding ----

// Decode directly into a premultiplied surface. Downscale in the decoder, before a full-sized
// phone photo can consume the address space of the browser.
static DecodedImage decode_webp(const uint8_t *data, unsigned size) {
  WebPDecoderConfig config;
  DecodedImage image;
  if (!WebPInitDecoderConfig(&config) ||
      WebPGetFeatures(data, size, &config.input) != VP8_STATUS_OK || config.input.has_animation ||
      (double)config.input.width * config.input.height > MAX_PIXELS) {
    return image;
  }
  int w = config.input.width;
  int h = config.input.height;
  while (w * h > (1 << 20) || w >= 1496) {
    w = std::max(1, w / 2);
    h = std::max(1, h / 2);
    config.options.use_scaling = 1;
  }
  config.options.scaled_width = w;
  config.options.scaled_height = h;
  SurfacePtr surface(plutovg_surface_create(w, h));
  if (!surface) {
    return image;
  }
  config.output.colorspace = MODE_bgrA;
  config.output.is_external_memory = 1;
  auto &out = config.output.u.RGBA;
  out.rgba = plutovg_surface_get_data(surface.get());
  out.stride = plutovg_surface_get_stride(surface.get());
  out.size = (size_t)out.stride * h;
  if (WebPDecode(data, size, &config) == VP8_STATUS_OK) {
    image.width = config.input.width;
    image.height = config.input.height;
    image.surface = std::move(surface);
  }
  WebPFreeDecBuffer(&config.output);
  return image;
}

DecodedImage decode_image(const void *data, unsigned size) {
  DecodedImage image;
  if (!data || !size || claimed_pixels({(const unsigned char *)data, size}) > MAX_PIXELS) {
    return image;
  }
  if (size >= 12 && !memcmp(data, "RIFF", 4) && !memcmp((const char *)data + 8, "WEBP", 4)) {
    return decode_webp((const uint8_t *)data, size);
  }
  image.surface.reset(plutovg_surface_load_from_image_data(data, (int)size));
  if (image.surface) {
    image.width = plutovg_surface_get_width(image.surface.get());
    image.height = plutovg_surface_get_height(image.surface.get());
  } else if (memchr(data, '<', std::min(size, 64u))) {
    const std::string code((const char *)data, size);
    image.surface.reset(rasterize_svg(code, &image.width, &image.height));
  }
  return image;
}

SurfacePtr halve(plutovg_surface_t *surface) {
  const int width = plutovg_surface_get_width(surface) / 2;
  const int height = plutovg_surface_get_height(surface) / 2;
  if (!width || !height) {
    return nullptr;
  }
  SurfacePtr half(plutovg_surface_create(width, height));
  const unsigned char *from = plutovg_surface_get_data(surface);
  unsigned char *to = plutovg_surface_get_data(half.get());
  const int from_stride = plutovg_surface_get_stride(surface);
  const int to_stride = plutovg_surface_get_stride(half.get());
  for (int y = 0; y < height; y++) {
    const unsigned char *upper = from + 2 * y * from_stride;
    const unsigned char *lower = upper + from_stride;
    unsigned char *out = to + y * to_stride;
    for (int i = 0; i < width * 4; i++) {
      // The four colors of a pixel lie one after the other, and are multiplied by its alpha.
      const int left = i / 4 * 8 + i % 4;
      out[i] =
          (unsigned char)((upper[left] + upper[left + 4] + lower[left] + lower[left + 4] + 2) / 4);
    }
  }
  return half;
}

// ---- "data:" ----

static std::string percent_decode(const std::string &text, size_t from) {
  std::string decoded;
  for (size_t i = from; i < text.size(); i++) {
    if (text[i] == '%' && i + 2 < text.size()) {
      decoded += (char)strtol(text.substr(i + 1, 2).c_str(), nullptr, 16);
      i += 2;
    } else {
      decoded += text[i];
    }
  }
  return decoded;
}

static int base64_value(char c) {
  static const char DIGITS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  const char *found = c ? strchr(DIGITS, c) : nullptr;
  return found ? (int)(found - DIGITS) : -1;
}

static std::string base64_decode(const std::string &text, size_t from) {
  std::string decoded;
  unsigned bits = 0;
  int bit_count = 0;
  for (size_t i = from; i < text.size(); i++) {
    const int value = base64_value(text[i]);
    if (value < 0) {
      continue; // white space, or the "=" at the end
    }
    bits = bits << 6 | (unsigned)value;
    bit_count += 6;
    if (bit_count >= 8) {
      bit_count -= 8;
      decoded += (char)(bits >> bit_count & 0xff);
    }
  }
  return decoded;
}

DecodedImage decode_data_url(const std::string &url) {
  const size_t comma = url.find(',');
  if (comma == std::string::npos) {
    return {};
  }
  const bool is_base64 = url.find(";base64") < comma;
  const std::string file =
      is_base64 ? base64_decode(url, comma + 1) : percent_decode(url, comma + 1);
  return decode_image(file.data(), (unsigned)file.size());
}
