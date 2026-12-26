// SPDX-License-Identifier: MIT
//
// Pictures: decoding them, and the store of those that pages have used.
#pragma once
#include <string>
#include <unordered_map>
#include <vector>

#include <plutovg.h>

#include "engine/render/drawing.h"

// Decodes PNG, JPEG, GIF (its first picture), BMP... or SVG. Returns null for anything else, WebP
// and AVIF included; otherwise the caller owns the surface. `width` and `height` get the size
// that the picture wants to have in the page: an SVG surface may have more pixels than that.
plutovg_surface_t *decode_image(const void *data, unsigned size, int *width = nullptr,
                                int *height = nullptr);

struct Image {
  SurfacePtr surface; // null as long as the picture has not come, or if it cannot be read
  int width = 0;
  int height = 0;
  int video_node = 0; // not a picture but the place of this <video> or <audio>
};

// Pictures by their address. They are never dropped, not even with their page, and litehtml
// keeps pointers to them.
class ImageStore {
public:
  // `wanted` gets the addresses of pictures that somebody has to fetch and give to add().
  explicit ImageStore(std::vector<std::string> &wanted) : wanted_(wanted) {}

  // Never waits: a picture that has yet to come is empty until then. "data:" addresses are
  // decoded at once. The runtime writes "video:12" as the address of the <video> with the node
  // number 12. Returns null for an address that makes no sense.
  Image *find(const std::string &url);

  // Stores the answer to a wanted picture; no data if it failed. Returns true if there is a new
  // picture to be seen.
  bool add(const std::string &url, const void *data, unsigned size);

private:
  Image *decode_data_url(const std::string &url);

  std::unordered_map<std::string, Image> images_;
  std::vector<std::string> &wanted_;
};
