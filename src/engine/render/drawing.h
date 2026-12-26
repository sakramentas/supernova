// SPDX-License-Identifier: MIT
//
// What stands between litehtml and plutovg: owners for plutovg's objects, and litehtml's boxes and
// colors in plutovg's terms.
#pragma once
#include <cmath>
#include <cstdint>
#include <memory>

#include <litehtml.h>
#include <plutovg.h>

inline int round_to_int(float value) {
  return (int)floorf(value + .5f);
}

inline uint32_t to_argb(const litehtml::web_color &color) {
  return (uint32_t)color.alpha << 24 | color.red << 16 | color.green << 8 | color.blue;
}

inline plutovg_color_t to_plutovg(const litehtml::web_color &color) {
  return {color.red / 255.f, color.green / 255.f, color.blue / 255.f, color.alpha / 255.f};
}

struct SurfaceDeleter {
  void operator()(plutovg_surface_t *surface) const { plutovg_surface_destroy(surface); }
};

using SurfacePtr = std::unique_ptr<plutovg_surface_t, SurfaceDeleter>;

struct CanvasDeleter {
  void operator()(plutovg_canvas_t *canvas) const { plutovg_canvas_destroy(canvas); }
};

using CanvasPtr = std::unique_ptr<plutovg_canvas_t, CanvasDeleter>;

// A plutovg path that frees itself.
class Path {
public:
  Path() : path_(plutovg_path_create()) {}

  ~Path() { plutovg_path_destroy(path_); }

  Path(const Path &) = delete;
  Path &operator=(const Path &) = delete;

  operator plutovg_path_t *() const { return path_; }

private:
  plutovg_path_t *path_;
};

bool has_rounded_corners(const litehtml::border_radiuses &radii);

// Adds the box with its rounded corners to the path.
void add_rounded_rect(plutovg_path_t *path, const litehtml::position &box,
                      const litehtml::border_radiuses &radii);

// The border box of an element, counted from the top of the page: the content with its padding and
// borders, but without the margins. False if the element has no box, for example because of
// display: none.
bool get_border_box(const litehtml::element::ptr &element, litehtml::position &box);
