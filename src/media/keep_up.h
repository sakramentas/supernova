// SPDX-License-Identifier: MIT
//
// What the picture decoder leaves out when the processor is too slow. The sound always goes on;
// the pictures get a little less beautiful, then fewer, and come back when there is time again.
//
//   level 0   nothing is left out
//   level 1   no deblocking filter for pictures that no other picture is built upon
//   level 2   no deblocking filter at all: small blocks become visible
//   level 3   pictures that no other picture is built upon are not decoded
//
// When that is not enough either, the decoder jumps to the next key frame.
#pragma once

struct AVCodecContext;

class KeepUp {
public:
  int level() const { return level_; }

  // Another video begins.
  void reset() { level_ = 0; }

  // Gives the decoder some time before it is judged again.
  void excuse();

  // Judges by a picture that was just decoded. late: by how many samples it comes after its
  // time; negative when it is early. rate: samples per second. Returns true when the decoder has
  // to jump to the next key frame.
  bool judge(int late, int rate);

  // Tells the decoder what to leave out of the next packet. hurry: the picture will not be shown
  // anyway, it is only on the way to another one.
  void configure(AVCodecContext *codec, bool hurry) const;

private:
  void set_level(int level);

  int level_ = 0;
  unsigned changed_at_ = 0; // on the host's clock, in milliseconds
};
