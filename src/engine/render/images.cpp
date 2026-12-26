// SPDX-License-Identifier: MIT
#include "engine/render/images.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "engine/render/svg.h"

static const std::string VIDEO_SCHEME = "video:";
static const std::string DATA_SCHEME = "data:";

static bool starts_with(const std::string &text, const std::string &start) {
  return text.compare(0, start.size(), start) == 0;
}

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

plutovg_surface_t *decode_image(const void *data, unsigned size, int *width, int *height) {
  if (!data || !size) {
    return nullptr;
  }
  int own_width = 0;
  int own_height = 0;
  plutovg_surface_t *surface = plutovg_surface_load_from_image_data(data, (int)size);
  if (surface) {
    own_width = plutovg_surface_get_width(surface);
    own_height = plutovg_surface_get_height(surface);
  } else if (memchr(data, '<', std::min(size, 64u))) {
    surface = rasterize_svg(std::string((const char *)data, size), &own_width, &own_height);
  }
  if (surface && width && height) {
    *width = own_width;
    *height = own_height;
  }
  return surface;
}

Image *ImageStore::find(const std::string &url) {
  if (url.empty()) {
    return nullptr;
  }
  const auto known = images_.find(url);
  if (known != images_.end()) {
    return &known->second;
  }
  if (starts_with(url, DATA_SCHEME)) {
    return decode_data_url(url);
  }
  Image &image = images_[url];
  if (starts_with(url, VIDEO_SCHEME)) {
    image.video_node = atoi(url.c_str() + VIDEO_SCHEME.size());
  } else {
    wanted_.push_back(url);
  }
  return &image;
}

Image *ImageStore::decode_data_url(const std::string &url) {
  const size_t comma = url.find(',');
  if (comma == std::string::npos) {
    return nullptr;
  }
  Image &image = images_[url];
  if (url.find("svg") < comma) {
    const bool is_base64 = url.find(";base64") < comma;
    const std::string code =
        is_base64 ? base64_decode(url, comma + 1) : percent_decode(url, comma + 1);
    add(url, code.data(), (unsigned)code.size());
    return &image;
  }
  image.surface.reset(plutovg_surface_load_from_image_base64(url.c_str() + comma + 1,
                                                             (int)(url.size() - comma - 1)));
  if (image.surface) {
    image.width = plutovg_surface_get_width(image.surface.get());
    image.height = plutovg_surface_get_height(image.surface.get());
  }
  return &image;
}

bool ImageStore::add(const std::string &url, const void *data, unsigned size) {
  Image &image = images_[url];
  if (image.surface) {
    return false;
  }
  image.surface.reset(decode_image(data, size, &image.width, &image.height));
  return image.surface != nullptr;
}
