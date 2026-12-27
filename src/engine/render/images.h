// SPDX-License-Identifier: MIT
//
// The store of the pictures that pages use.
#pragma once
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/render/drawing.h"

struct Image {
  SurfacePtr surface; // null as long as the picture has not come, or if it cannot be read
  // In the page. The surface may have another size.
  int width = 0;
  int height = 0;
  bool complete = false;
  unsigned revision = 0; // a canvas may change in place
  int video_node = 0;    // not a picture but the place of this <video> or <audio>

private:
  friend class ImageStore;
  size_t bytes = 0;
  unsigned last_document = 0; // the last one that wanted it
};

// Stable addresses for litehtml. A page has at most 12 active surfaces and 8 MiB of pixels.
struct CanvasSurface {
  int id = 0;
  Image image;
  CanvasPtr context;
  bool readable = true;
  int segments = 0;
  int depth = 0;
};

enum class CanvasResult { Error, Done, Changed };

// Pictures by their address. Those of earlier documents stay, since the next one mostly wants the
// same ones, until their room is needed. Then the oldest go first. litehtml keeps pointers to the
// pictures of the present document, so those stay in any case; if there are too many, new ones
// get fewer pixels.
class ImageStore {
public:
  // `wanted` gets the addresses of pictures that somebody has to fetch and give to add().
  explicit ImageStore(std::vector<std::string> &wanted) : wanted_(wanted) {}

  // Nobody has a pointer from find() any more.
  void begin_document() { document_++; }

  // Never waits: a picture that has yet to come is empty until then. "data:" addresses are
  // decoded at once. The runtime writes "video:12" as the address of the <video> with the node
  // number 12. Returns null for an empty address.
  Image *find(const std::string &url);

  // Stores the answer to a wanted picture; no data if it failed. A page may also bring a picture
  // that nobody has wanted yet, or another one for the same address. Returns true if there is a
  // new picture to be seen.
  bool add(const std::string &url, const void *data, unsigned size);

  const Image *completed(const std::string &url) const {
    const auto it = images_.find(url);
    return it != images_.end() && it->second.complete ? &it->second : nullptr;
  }

  void clear_canvases();
  CanvasResult canvas(int id, const char *op, const float *values, const char *color, float opacity,
                      float line_width, unsigned char *pixels, size_t length, const char *source);

  size_t bytes() const { return bytes_; }

private:
  static constexpr size_t ROOM = 24 << 20; // Pictures and canvas pixels share one budget.
  void keep(Image &image, struct DecodedImage decoded, size_t address_size);
  void make_room(size_t bytes);

  CanvasSurface canvases_[12];
  std::unordered_map<std::string, Image> images_;
  std::vector<std::string> &wanted_;
  unsigned document_ = 1;
  size_t bytes_ = 0;
};
