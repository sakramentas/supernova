// SPDX-License-Identifier: MIT
//
// The keyboard on the screen, with the line above it that shows what has been typed.
//
// The keyboard keeps the text itself: a letter is on the screen before the page hears of it, so
// a slow page does not slow down a finger.
#pragma once
#include "engine/ui/painter.h"
#include "engine/ui/rect.h"
#include <functional>
#include <string>
#include <vector>

// The last two belong to the browser and not to a field of the page.
enum class InputKind { Text, Url, Secret, Number, AddressBar, FindBar };

class Keyboard {
public:
  // The text has changed. `key` is what was typed, or "Backspace" or "Delete".
  std::function<void(const std::string &text, const std::string &key)> on_edit;
  // OK or Go was pressed.
  std::function<void(const std::string &text)> on_submit;
  // The arrow that puts the keyboard away was pressed.
  std::function<void()> on_dismiss;

  void open(InputKind kind, const std::string &value, const std::string &hint);
  void close();
  // `bottom` is the line below the keyboard.
  void layout(int width, int bottom);

  bool is_open() const { return open_; }

  InputKind kind() const { return kind_; }

  int top() const { return top_; }

  const std::string &text() const { return text_; }

  // The page has made something else of the text.
  void set_text(const std::string &text);

  void press(int x, int y, unsigned now);
  void release(int x);
  void cancel();
  // Repeats a key that is held down. Returns the milliseconds until the next call is due.
  int tick(unsigned now);

  void invalidate() { stale_ = true; }

  void paint(Painter &painter);

  // For tests: the middle of the key with this label.
  bool find_key(const std::string &label, int *x, int *y) const;

private:
  enum class Action { Insert, Backspace, Shift, SwitchSheet, Accent, Submit };
  enum class Sheet { Letters, Signs };
  enum class ShiftState { Off, Once, Locked };
  enum class Zone { None, InputLine, Key };

  struct Key {
    Action action;
    std::string label, inserted;
    bool is_function; // darker than the letters
    float share;      // of the row's width
    Rect rect;
    bool stale;
  };

  using Row = std::vector<Key>;

  void lay_out_keys();
  void add_row(int index, Row row);
  Row character_row(int index) const;
  Row bottom_row() const;
  void perform(const Key &key);
  void insert(const std::string &characters);
  void erase_before_caret();
  void cycle_accent();
  void clear_text();
  void place_caret(int x);

  void paint_frame(Painter &painter) const;
  void paint_key(Painter &painter, const Key &key, bool pressed) const;
  void paint_input_line(Painter &painter);
  float width_of_text(size_t from, size_t to) const;

  bool open_ = false;
  InputKind kind_ = InputKind::Text;
  int width_ = 0, bottom_ = 0, top_ = 0;

  std::string text_, hint_;
  size_t caret_ = 0;      // a byte index in text_
  float text_scroll_ = 0; // of a text that is wider than the line
  Sheet sheet_ = Sheet::Letters;
  ShiftState shift_ = ShiftState::Off;
  std::vector<Key> keys_;

  Zone pressed_zone_ = Zone::None;
  int pressed_key_ = -1;   // index in keys_
  unsigned repeat_at_ = 0; // 0: nothing is held down that repeats

  bool stale_ = false, line_stale_ = false;
};
