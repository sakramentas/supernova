// SPDX-License-Identifier: MIT
//
// Arithmetic on single pixels. A pixel is 0xAARRGGBB; in a surface its colors are premultiplied
// with the alpha.
//
// These functions run for every pixel of the screen. They work on two channels at a time in one
// 32-bit register, and divide by 256 instead of 255 because that is a shift.
#pragma once
#include <cstddef>
#include <cstdint>
#ifdef __ARM_FEATURE_SIMD32
#include <arm_acle.h>
#endif

// All four channels times factor / 256. factor: 0 to 256.
inline uint32_t scale_channels(uint32_t pixel, unsigned factor) {
  const uint32_t red_and_blue = (pixel & 0x00ff00ff) * factor >> 8 & 0x00ff00ff;
  const uint32_t alpha_and_green = (pixel >> 8 & 0x00ff00ff) * factor & 0xff00ff00;
  return red_and_blue | alpha_and_green;
}

// `source` laid over `below`, both premultiplied.
inline uint32_t blend_over(uint32_t source, uint32_t below) {
  const unsigned source_alpha = source >> 24;
  return source + scale_channels(below, 256 - source_alpha);
}

inline uint32_t premultiply(uint32_t color) {
  const unsigned alpha = color >> 24;
  return alpha == 255 ? color : scale_channels(color | 0xff000000, alpha + 1);
}

// Adds channel by channel; what goes beyond 255 becomes 255. The head unit's processor has an
// instruction for this, even without NEON.
inline uint32_t add_saturated(uint32_t a, uint32_t b) {
#ifdef __ARM_FEATURE_SIMD32
  return __uqadd8(a, b);
#else
  // The upper bit of each channel is added separately, so nothing is carried into the next one.
  const uint32_t lower_bits = (a & 0x7f7f7f7f) + (b & 0x7f7f7f7f);
  const uint32_t upper_bits = (a ^ b) & 0x80808080;
  const uint32_t overflow = ((a & b) | ((a | b) & lower_bits)) & 0x80808080;
  return (lower_bits ^ upper_bits) | (overflow >> 7) * 255;
#endif
}

// The colors of the head unit's screen: five bits of red, six of green, five of blue.
inline unsigned short to_rgb565(uint32_t pixel) {
  return (unsigned short)((pixel >> 8 & 0xf800) | (pixel >> 5 & 0x07e0) | (pixel >> 3 & 0x001f));
}

inline void to_rgb565(const uint32_t *source, unsigned short *target, size_t count) {
  // Every pixel of the page goes through this loop. Without unrolling, a quarter of its
  // instructions would only count.
#pragma clang loop unroll_count(4)
  for (size_t i = 0; i < count; i++) {
    target[i] = to_rgb565(source[i]);
  }
}

constexpr uint32_t from_rgb565(unsigned short pixel) {
  return 0xff000000u | (pixel & 0xf800u) << 8 | (pixel & 0x07e0u) << 5 | (pixel & 0x001fu) << 3;
}
