// SPDX-License-Identifier: MIT
#include "engine/ui/painter.h"
#include "engine/text.h"
#include "engine/ui/theme.h"
#include <algorithm>

namespace {

Font make_font(float size, bool bold) {
  Font font{};
  font.face = bold;
  font.size = size;
  return font;
}

unsigned short to_rgb565(uint32_t argb) {
  return (unsigned short)((argb >> 8 & 0xf800) | (argb >> 5 & 0x07e0) | (argb >> 3 & 0x001f));
}

// Ordered dithering: neighbours are rounded differently, so the eye sees the colour in between.
unsigned short to_rgb565_dithered(uint32_t argb, int x, int y) {
  static const unsigned char BAYER[4][4] = {
      {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  unsigned threshold = BAYER[y & 3][x & 3];
  unsigned red = std::min(255u, (argb >> 16 & 255) + threshold / 2);
  unsigned green = std::min(255u, (argb >> 8 & 255) + threshold / 4);
  unsigned blue = std::min(255u, (argb & 255) + threshold / 2);
  return to_rgb565(red << 16 | green << 8 | blue);
}

plutovg_color_t to_color(uint32_t argb) {
  plutovg_color_t color;
  plutovg_color_init_rgba(&color, (argb >> 16 & 255) / 255.f, (argb >> 8 & 255) / 255.f,
                          (argb & 255) / 255.f, (argb >> 24) / 255.f);
  return color;
}

} // namespace

float text_width(const std::string &text, float size, bool bold) {
  return text_width(make_font(size, bold), text.c_str());
}

void Painter::resize(int width, int height) {
  width_ = width;
  height_ = height;
  canvas_.reset();
  surface_.reset();
  sheet_.assign((size_t)width * MAX_PATCH_HEIGHT, 0);
  surface_.reset(plutovg_surface_create_for_data((unsigned char *)sheet_.data(), width,
                                                 MAX_PATCH_HEIGHT, width * 4));
  canvas_.reset(plutovg_canvas_create(surface_.get()));
}

void Painter::begin_frame(unsigned short *pixels, int stride, int clip_top, int clip_bottom) {
  pixels_ = pixels;
  stride_ = stride;
  clip_top_ = std::max(0, clip_top);
  clip_bottom_ = std::min(height_, clip_bottom);
  changed_from_ = height_;
  changed_to_ = 0;
}

bool Painter::end_frame(int *from, int *to) {
  pixels_ = nullptr;
  if (changed_from_ >= changed_to_) {
    return false;
  }
  *from = changed_from_;
  *to = changed_to_;
  return true;
}

void Painter::mark_changed(int top, int bottom) {
  changed_from_ = std::min(changed_from_, std::max(clip_top_, top));
  changed_to_ = std::max(changed_to_, std::min(clip_bottom_, bottom));
}

void Painter::begin(const Rect &patch, uint32_t background) {
  patch_ = patch;
  dither_ = false;
  for (int y = 0; y < patch.h; y++) {
    uint32_t *line = &sheet_[(size_t)y * width_];
    std::fill(line, line + patch.w, background);
  }
  plutovg_canvas_reset_matrix(canvas_.get());
  plutovg_canvas_translate(canvas_.get(), (float)-patch.x, (float)-patch.y);
}

void Painter::end(int hidden_lines) {
  for (int line = hidden_lines; line < patch_.h; line++) {
    int y = patch_.y + line;
    if (y < clip_top_ || y >= clip_bottom_) {
      continue;
    }
    const uint32_t *from = &sheet_[(size_t)line * width_];
    unsigned short *to = pixels_ + (size_t)y * stride_ + patch_.x;
    if (dither_) {
      for (int x = 0; x < patch_.w; x++) {
        to[x] = to_rgb565_dithered(from[x], x, y);
      }
    } else {
      for (int x = 0; x < patch_.w; x++) {
        to[x] = to_rgb565(from[x]);
      }
    }
  }
  mark_changed(patch_.y + hidden_lines, patch_.bottom());
}

void Painter::fill_lines(int top, int bottom, uint32_t color) {
  top = std::max(top, clip_top_);
  bottom = std::min(bottom, clip_bottom_);
  for (int y = top; y < bottom; y++) {
    unsigned short *line = pixels_ + (size_t)y * stride_;
    std::fill(line, line + width_, to_rgb565(color));
  }
  mark_changed(top, bottom);
}

void Painter::round_rect(float x, float y, float w, float h, float radius, uint32_t color) {
  plutovg_color_t fill = to_color(color);
  plutovg_canvas_set_color(canvas_.get(), &fill);
  plutovg_canvas_round_rect(canvas_.get(), x, y, w, h, radius, radius);
  plutovg_canvas_fill(canvas_.get());
}

void Painter::gradient_rect(float x, float y, float w, float h, float radius, float gradient_x,
                            float gradient_w) {
  const plutovg_gradient_stop_t stops[] = {{0, to_color(theme::COSMIC_PURPLE)},
                                           {.55f, to_color(theme::NOVA_PINK)},
                                           {1, to_color(theme::SOLAR_CORAL)}};
  plutovg_canvas_set_linear_gradient(canvas_.get(), gradient_x, 0, gradient_x + gradient_w, 0,
                                     PLUTOVG_SPREAD_METHOD_PAD, stops, 3, nullptr);
  plutovg_canvas_round_rect(canvas_.get(), x, y, w, h, radius, radius);
  plutovg_canvas_fill(canvas_.get());
  dither_ = true;
}

void Painter::text(float x, float y, const std::string &text, float size, uint32_t color, bool bold,
                   int right_edge) {
  ClipRect clip = {0, 0, std::min(patch_.w, right_edge - patch_.x), patch_.h};
  text_draw(sheet_.data(), width_, clip, make_font(size, bold), x - patch_.x, y - patch_.y,
            text.c_str(), color);
}

void Painter::clipped_text(float x, float y, const std::string &text, float size, uint32_t color,
                           int left_edge, int right_edge) {
  ClipRect clip = {left_edge - patch_.x, 0, std::min(patch_.w, right_edge - patch_.x), patch_.h};
  text_draw(sheet_.data(), width_, clip, make_font(size, false), x - patch_.x, y - patch_.y,
            text.c_str(), color);
}

void Painter::icon(Icon icon, float center_x, float center_y, uint32_t color) {
  draw_icon(canvas_.get(), icon, center_x, center_y, color);
}
