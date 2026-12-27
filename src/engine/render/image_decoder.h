// SPDX-License-Identifier: MIT
//
// From the file of a picture to its pixels.
#pragma once
#include <string>

#include <plutovg.h>

#include "engine/render/drawing.h"

struct DecodedImage {
  SurfacePtr surface; // null if the file is no picture that can be read
  // The size that the picture wants to have in the page. The surface may have more pixels than
  // that, or fewer.
  int width = 0;
  int height = 0;
};

// Decodes PNG, JPEG, GIF (its first picture), BMP... or SVG. WebP and AVIF cannot be read, and a
// picture with too many pixels is refused, because the unit's memory is not only ours.
DecodedImage decode_image(const void *data, unsigned size);

// The same for an address that contains the picture itself: "data:image/png;base64,...".
DecodedImage decode_data_url(const std::string &url);

// The same picture with half the width and half the height. Null if it is too small for that.
SurfacePtr halve(plutovg_surface_t *surface);
