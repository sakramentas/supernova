// SPDX-License-Identifier: MIT
#include "engine/render/band_cache.h"

#include <algorithm>

#include "engine/render/pixels.h"

void BandCache::resize(int width, int bands) {
  width_ = width;
  bands_.clear();
  bands_.resize((size_t)bands);
}

bool BandCache::is_current(int number) const {
  const Band &band = bands_[slot(number)];
  return band.number == number && band.page_version == page_version_;
}

const unsigned short *BandCache::line(int page_line) const {
  const int number = page_line / BAND_LINES;
  const Band &band = bands_[slot(number)];
  if (band.number != number || !band.drawn) {
    return nullptr;
  }
  return &band.pixels[(size_t)(page_line % BAND_LINES) * width_];
}

int BandCache::update(int first, int last, std::vector<int> *drawn) {
  // Measuring walks through the page once, however many bands are asked for, so one walk covers
  // everything from the first to the last band that needs it.
  int first_unknown = last;
  int last_unknown = first;
  for (int number = first; number < last; number++) {
    if (!is_current(number)) {
      first_unknown = std::min(first_unknown, number);
      last_unknown = number + 1;
    }
  }
  if (first_unknown >= last_unknown) {
    return 0;
  }
  find_changed_bands(first_unknown, last_unknown);

  int count = 0;
  int number = first_unknown;
  while (number < last_unknown) {
    const int strip = number;
    while (number < last_unknown && number - strip < STRIP_BANDS && !bands_[slot(number)].drawn) {
      number++;
    }
    if (number == strip) {
      number++; // this one is good as it is
      continue;
    }
    draw_strip(strip, number);
    count += number - strip;
    if (drawn) {
      for (int i = strip; i < number; i++) {
        drawn->push_back(i);
      }
    }
  }
  return count;
}

// Compares the bands with what the page would look like now. Afterwards `drawn` is false in all
// that need drawing.
void BandCache::find_changed_bands(int first, int last) {
  source_.measure_bands(first, last, hashes_);
  for (int number = first; number < last; number++) {
    Band &band = bands_[slot(number)];
    const uint64_t hash = hashes_[(size_t)(number - first)];
    if (band.number != number || band.hash != hash) {
      band.drawn = false;
    }
    band.number = number;
    band.hash = hash;
    band.page_version = page_version_;
  }
}

void BandCache::draw_strip(int first, int last) {
  const uint32_t *source = source_.draw_bands(first, last);
  const size_t pixels_per_band = (size_t)width_ * BAND_LINES;
  for (int number = first; number < last; number++) {
    Band &band = bands_[slot(number)];
    band.pixels.resize(pixels_per_band);
    to_rgb565(source, band.pixels.data(), pixels_per_band);
    source += pixels_per_band;
    band.drawn = true;
  }
}
