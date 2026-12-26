// SPDX-License-Identifier: MIT
//
// A number that stands for the look of one painted item: a rectangle, a word, a picture... Two
// items with the same number look the same. The band cache compares these numbers to learn which
// parts of the page have changed (docs/architecture/rendering.md).
//
// Everything that has an influence on the pixels has to be added. Whatever is forgotten here stays
// on the screen after it has changed on the page.
#pragma once
#include <cmath>
#include <cstdint>

#include <litehtml.h>

#include "engine/render/drawing.h"

// The first thing in every hash, so that different items at the same place do not look alike.
enum class ItemKind {
  RECTANGLE = 1,
  ROUNDED_RECTANGLE,
  PAGE_BACKGROUND,
  LINEAR_GRADIENT,
  RADIAL_GRADIENT,
  CONIC_GRADIENT,
  BORDERS,
  SHADOW,
  TEXT,
  DISC_MARKER,
  CIRCLE_MARKER,
  CLOSED_MARKER,
  OPEN_MARKER,
  IMAGE,
  SVG,
  VIDEO,
  CHECKBOX,
  RADIO_BUTTON,
  SELECT_ARROW,
  OPACITY,
  TRANSFORM,
};

// Adds one number. The multiplier is 2^64 divided by the golden ratio, which spreads small
// differences over all bits; the shift brings them back down.
inline uint64_t combine_hashes(uint64_t hash, uint64_t value) {
  hash = (hash ^ value) * 0x9e3779b97f4a7c15ull;
  return hash ^ hash >> 29;
}

class ItemHash {
public:
  // `scroll_top`: how far the page is scrolled now. litehtml gives places in the window; the hash
  // counts them from the top of the page, so scrolling alone does not change it.
  ItemHash(ItemKind kind, float scroll_top) : value_((uint64_t)kind), scroll_top_(scroll_top) {}

  uint64_t value() const { return value_; }

  ItemHash &add(uint64_t number) {
    value_ = combine_hashes(value_, number);
    return *this;
  }

  // The FNV-1a hash of the text.
  ItemHash &add(const char *text) {
    while (*text) {
      value_ = (value_ ^ (unsigned char)*text++) * 0x100000001b3ull;
    }
    return *this;
  }

  // For what lives as long as the engine: pictures and icons.
  ItemHash &add_address(const void *object) { return add((uint64_t)(uintptr_t)object); }

  ItemHash &add(const litehtml::web_color &color) { return add((uint64_t)to_argb(color)); }

  ItemHash &add_length(float length) { return add((uint64_t)sixteenths(length)); }

  // For factors around 1, where the steps of add_length() are too large.
  ItemHash &add_fine(float factor) { return add_length(factor * 4096); }

  ItemHash &add(const litehtml::position &box) {
    add((uint64_t)sixteenths(box.x) << 32 | sixteenths((float)box.y + scroll_top_));
    return add((uint64_t)sixteenths(box.width) << 32 | sixteenths(box.height));
  }

  ItemHash &add(const litehtml::border_radiuses &radii) {
    if (has_rounded_corners(radii)) {
      for (float radius :
           {(float)radii.top_left_x, (float)radii.top_left_y, (float)radii.top_right_x,
            (float)radii.top_right_y, (float)radii.bottom_right_x, (float)radii.bottom_right_y,
            (float)radii.bottom_left_x, (float)radii.bottom_left_y}) {
        add_length(radius);
      }
    }
    return *this;
  }

  ItemHash &add(const litehtml::background_layer &layer) {
    return add(layer.border_box).add(layer.clip_box).add(layer.origin_box).add(layer.border_radius);
  }

private:
  // Places are sums of many fractions and come out slightly different at another scroll position.
  // Differences below a sixteenth of a pixel are only this noise.
  static uint32_t sixteenths(float length) { return (uint32_t)(int)floorf(length * 16 + .5f); }

  uint64_t value_;
  float scroll_top_;
};
