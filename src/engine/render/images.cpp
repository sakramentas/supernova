// SPDX-License-Identifier: MIT
#include "engine/render/images.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

#include "engine/render/image_decoder.h"

static const std::string VIDEO_SCHEME = "video:";
static const std::string DATA_SCHEME = "data:";

// All pictures together.
constexpr size_t ROOM = 24 << 20;
// One of them. A picture as large as the screen takes 2.5 MB.
constexpr size_t MAX_PICTURE = 6 << 20;
// Wide enough for the whole screen, so that half of it would not be.
constexpr int WIDE_ENOUGH = 2 * 748;

static bool starts_with(const std::string &text, const std::string &start) {
  return text.compare(0, start.size(), start) == 0;
}

static size_t bytes_of(const SurfacePtr &surface) {
  return (size_t)plutovg_surface_get_stride(surface.get()) *
         (size_t)plutovg_surface_get_height(surface.get());
}

Image *ImageStore::find(const std::string &url) {
  if (url.empty()) {
    return nullptr;
  }
  if (url.compare(0, 7, "canvas:") == 0) {
    const int id = atoi(url.c_str() + 7);
    for (auto &slot : canvases_) {
      if (id > 0 && slot.id == id) {
        return &slot.image;
      }
    }
    return nullptr;
  }
  const auto known = images_.find(url);
  if (known != images_.end()) {
    known->second.last_document = document_;
    return &known->second;
  }
  Image &image = images_[url];
  image.last_document = document_;
  if (starts_with(url, DATA_SCHEME)) {
    keep(image, decode_data_url(url), url.size());
  } else if (starts_with(url, VIDEO_SCHEME)) {
    image.video_node = atoi(url.c_str() + VIDEO_SCHEME.size());
  } else {
    wanted_.push_back(url);
  }
  return &image;
}

bool ImageStore::add(const std::string &url, const void *data, unsigned size) {
  Image &image = images_[url];
  image.last_document = document_;
  bytes_ -= image.bytes;
  image.width = image.height = 0;
  image.surface.reset();
  keep(image, decode_image(data, size), url.size());
  return image.width > 0;
}

void ImageStore::keep(Image &image, DecodedImage decoded, size_t address_size) {
  image.complete = true;
  image.bytes = address_size; // a "data:" address may be long
  if (decoded.surface) {
    image.width = decoded.width;
    image.height = decoded.height;
    size_t bytes = bytes_of(decoded.surface);
    make_room(std::min(bytes, MAX_PICTURE));
    const size_t left = std::min(ROOM - std::min(bytes_, ROOM), MAX_PICTURE);
    while (decoded.surface &&
           (bytes > left || plutovg_surface_get_width(decoded.surface.get()) >= WIDE_ENOUGH)) {
      decoded.surface = halve(decoded.surface.get());
      bytes = decoded.surface ? bytes_of(decoded.surface) : 0;
    }
    image.bytes += bytes;
    image.surface = std::move(decoded.surface);
  }
  bytes_ += image.bytes;
}

void ImageStore::make_room(size_t bytes) {
  while (bytes_ + bytes > ROOM) {
    auto oldest = images_.end();
    for (auto image = images_.begin(); image != images_.end(); ++image) {
      const bool is_free = image->second.last_document != document_ && image->second.bytes > 0;
      if (is_free &&
          (oldest == images_.end() || image->second.last_document < oldest->second.last_document)) {
        oldest = image;
      }
    }
    if (oldest == images_.end()) {
      return;
    }
    bytes_ -= oldest->second.bytes;
    images_.erase(oldest);
  }
}
