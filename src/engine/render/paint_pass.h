// SPDX-License-Identifier: MIT
#pragma once

namespace litehtml {
class render_item;
}

// litehtml passes its opaque drawing argument unchanged to every layer. A null argument is
// always a complete reference paint. The page pass excludes only independently drawn roots.
struct PaintPass {
  static constexpr int MAX_LAYERS = 4;
  const litehtml::render_item *roots[MAX_LAYERS] = {};
  int count = 0;
  float viewport_y = 0;

  bool omits(const litehtml::render_item *item) const {
    for (int i = 0; i < count; ++i) {
      if (item == roots[i]) {
        return true;
      }
    }
    return false;
  }
};
