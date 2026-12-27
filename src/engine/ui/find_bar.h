// SPDX-License-Identifier: MIT
//
// Takes the toolbar's place while a person looks for words in the page: close, the words, which
// of the places is shown, and the way to the one before and the next one.
#pragma once
#include "engine/ui/painter.h"
#include "engine/ui/rect.h"
#include <optional>
#include <string>
#include <vector>

class FindBar {
public:
  enum class Button { Close, Words, Previous, Next };

  void open() { open_ = stale_ = true; }

  void close();

  bool is_open() const { return open_; }

  // `top` is the first line below the head unit's banner.
  void layout(int width, int top);

  void set_words(const std::string &words);

  const std::string &words() const { return words_; }

  // `current` of `count` places is shown; 0 is the first one.
  void set_result(int current, int count);

  void press(int x, int y);
  std::optional<Button> release();
  void cancel();

  void invalidate() { stale_ = true; }

  void paint(Painter &painter);

private:
  struct Item {
    Button button;
    Rect rect;
  };

  bool is_enabled(Button button) const;
  std::string result_text() const;
  void paint_words(Painter &painter, const Rect &rect, bool pressed) const;

  bool open_ = false, stale_ = false;
  std::string words_;
  int current_ = -1, count_ = 0;
  std::vector<Item> items_;
  int pressed_ = -1; // index in items_
};
