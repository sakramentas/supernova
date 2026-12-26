// SPDX-License-Identifier: MIT
//
// Pictures of the screen, as PNG files.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "abi/media_api.h"

// A picture on its way into a file: 32 bits for each pixel, 0xAARRGGBB.
struct Image {
  int width;
  int height;
  std::vector<uint32_t> pixels;
};

// From the format of the engine, RGB565. Each line has width pixels.
Image image_of_page(const unsigned short *pixels, int width, int height);

// A picture of a video in this size, without smoothing.
Image image_of_video(const MediaFrame &frame, int width, int height);

// Puts the video at the place x, y, w, h, wherever the page has the colour VIDEO_KEY_COLOR, as
// the screen of the head unit does.
void draw_video_behind_page(Image *image, const unsigned short *page, const MediaFrame &frame,
                            const int rect[4]);

// Returns false when the file cannot be written.
bool write_png(const Image &image, const std::string &path);
