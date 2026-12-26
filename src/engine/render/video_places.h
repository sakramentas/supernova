// SPDX-License-Identifier: MIT
//
// The <video> and <audio> elements of the page, by the number of their node, and which of them
// plays. The painter only draws their places; the player's pictures come on top of them on the
// way to the screen (docs/architecture/rendering.md).
#pragma once
#include <string>
#include <unordered_map>

struct VideoPlace {
  std::string poster; // address of a picture, or empty
  bool has_controls = false;
  bool audio_only = false; // an <audio> element
};

class VideoPlaces {
public:
  // Another page. The playing element stays: the same document is written anew at every change.
  void clear() { places_.clear(); }

  void add(int node, VideoPlace place) { places_[node] = std::move(place); }

  // Null if this is not the number of a <video> or <audio>.
  const VideoPlace *find(int node) const {
    const auto entry = places_.find(node);
    return entry == places_.end() ? nullptr : &entry->second;
  }

  // The element that plays, 0 for none, and the size of its pictures, 0 as long as it is not
  // known. Returns false if nothing is new.
  bool set_playing(int node, int width, int height) {
    if (node == playing_node_ && width == width_ && height == height_) {
      return false;
    }
    playing_node_ = node;
    width_ = width;
    height_ = height;
    return true;
  }

  int playing_node() const { return playing_node_; }

  int width() const { return width_; }

  int height() const { return height_; }

private:
  std::unordered_map<int, VideoPlace> places_;
  int playing_node_ = 0;
  int width_ = 0;
  int height_ = 0;
};
