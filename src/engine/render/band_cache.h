// SPDX-License-Identifier: MIT
//
// The finished picture of the page, kept in bands of 32 lines.
//
// Painting is the slowest thing the engine does on the head unit, so it is done once: bands belong
// to the page, not to the window, and scrolling only copies them. When the page has changed, the
// cache asks for a number per band that stands for everything visible in it, and has only the
// bands drawn whose number is a new one. docs/architecture/rendering.md tells the whole story.
//
// Bands are numbered from the top of the page: band n has the page's lines n * 32 to n * 32 + 31.
#pragma once
#include <cstdint>
#include <vector>

// The painter, as the cache sees it. `first` to `last` - 1 are the numbers of bands.
class BandSource {
public:
  // Sets `hashes` to one number per band for what drawing it now would show.
  virtual void measure_bands(int first, int last, std::vector<uint64_t> &hashes) = 0;

  // Draws up to BandCache::STRIP_BANDS bands. Returns their pixels, ARGB, line after line; they
  // stay valid until the next call.
  virtual const uint32_t *draw_bands(int first, int last) = 0;

protected:
  ~BandSource() = default;
};

class BandCache {
public:
  static constexpr int BAND_LINES = 32;
  // So many bands are drawn in one go at most: every go walks through the page's elements again,
  // but the surfaces that are painted on must have room for all of its lines.
  static constexpr int STRIP_BANDS = 8;

  // The source has to live as long as the cache.
  explicit BandCache(BandSource &source) : source_(source) {}

  // Forgets all bands and makes room for `bands` neighbouring ones.
  void resize(int width, int bands);

  int capacity() const { return (int)bands_.size(); }

  // The page may look different now. The bands are kept; each is compared before its next use.
  void page_changed() { page_version_++; }

  // Brings the bands `first` to `last` - 1 up to date; not more than capacity(). Adds the
  // numbers of those that had to be drawn to `drawn`, if there is one. Returns how many.
  int update(int first, int last, std::vector<int> *drawn);

  // True if update() would have nothing to do for this band.
  bool is_current(int band) const;

  // The pixels of one line of the page as RGB565, or null if its band is not there.
  const unsigned short *line(int page_line) const;

private:
  struct Band {
    int number = -1;
    unsigned page_version = 0; // of the last comparison
    uint64_t hash = 0;
    bool drawn = false;
    std::vector<unsigned short> pixels;
  };

  // The place of a band: a ring, so the neighbours of the window push out those far away.
  size_t slot(int number) const { return (size_t)number % bands_.size(); }

  void find_changed_bands(int first, int last);
  void draw_strip(int first, int last);

  BandSource &source_;
  int width_ = 0;
  unsigned page_version_ = 1;
  std::vector<Band> bands_;
  std::vector<uint64_t> hashes_; // only used within update(); a member to keep its memory
};
