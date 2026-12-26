// SPDX-License-Identifier: MIT
//
// Drawing SVG: icons that stand in the HTML and picture files. The reading is done by nanosvg, the
// painting by plutovg. nanosvg knows shapes, gradients and strokes; it does not know text, masks,
// filters or style sheets.
#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>

#include <litehtml.h>
#include <plutovg.h>

struct NSVGimage;

// Draws an SVG document as a picture. Returns null if it cannot be read or is unreasonably
// large; the caller owns the surface. `width` and `height` get the size that the document asks
// for; the surface may have more pixels.
plutovg_surface_t *rasterize_svg(std::string code, int *width, int *height);

// An <svg> element of a page.
class SvgIcon {
public:
  explicit SvgIcon(std::string code);
  ~SvgIcon();
  SvgIcon(const SvgIcon &) = delete;
  SvgIcon &operator=(const SvgIcon &) = delete;

  bool is_valid() const { return image_ != nullptr; }

  litehtml::size size() const;

  // Fills the box, keeping the proportions. `current_color` takes the place of the word
  // currentColor in the drawing.
  void draw(plutovg_canvas_t *canvas, const litehtml::position &box,
            const litehtml::web_color &current_color);

private:
  void set_current_color(const litehtml::web_color &color);

  std::string code_;
  NSVGimage *image_;
  uint32_t image_color_ = 0; // what stands for currentColor in `image_`
};

// The icon with this code. Icons are kept for ever, since the same ones come back with every
// layout and on every page of a site.
SvgIcon &find_svg_icon(const std::string &code);
