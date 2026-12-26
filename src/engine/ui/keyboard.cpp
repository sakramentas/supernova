// SPDX-License-Identifier: MIT
#include "engine/ui/keyboard.h"
#include "engine/ui/theme.h"
#include "engine/ui/utf8.h"
#include <algorithm>

namespace {

constexpr int KEY_ROWS = 5;
constexpr int SIDE_MARGIN = 4;
constexpr int LINE_MARGIN = 84;       // left and right of the typed text
constexpr int LINE_BUTTON_WIDTH = 66; // the arrow and the cross beside it
constexpr float LINE_TEXT_SIZE = 25;
constexpr float SECRET_DOT_STEP = 14;

constexpr unsigned REPEAT_DELAY_MS = 450;
constexpr unsigned REPEAT_INTERVAL_MS = 70;

const char *const LETTER_ROWS[] = {"1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm"};
const char *const SIGN_ROWS[] = {"1234567890", "-_/:;()$&@", ".,?!'\"%+=#", "*~^[]{}<>"};

// One key for all signs over and under letters: each touch gives the next one of its ring.
const char *const ACCENT_RINGS[] = {"aáãâàäå", "eéêèë", "iíîï", "oóõôöø", "uúüùû", "cç", "nñ", "sß",
                                    "AÁÃÂÀÄÅ", "EÉÊÈË", "IÍÎÏ", "OÓÕÔÖØ", "UÚÜÙÛ", "CÇ", "NÑ"};

std::string to_upper_ascii(std::string letter) {
  letter[0] = (char)(letter[0] - 'a' + 'A');
  return letter;
}

} // namespace

/* ---- opening and layout ---- */

void Keyboard::open(InputKind kind, const std::string &value, const std::string &hint) {
  open_ = true;
  kind_ = kind;
  text_ = value;
  hint_ = hint;
  caret_ = text_.size();
  text_scroll_ = 0;
  sheet_ = kind == InputKind::Number ? Sheet::Signs : Sheet::Letters;
  shift_ = ShiftState::Off;
  cancel();
  layout(width_, bottom_);
}

void Keyboard::close() {
  open_ = false;
  stale_ = line_stale_ = false;
  text_.clear();
  cancel();
}

void Keyboard::layout(int width, int bottom) {
  width_ = width;
  bottom_ = bottom;
  top_ = bottom - theme::INPUT_LINE_HEIGHT - KEY_ROWS * theme::KEY_HEIGHT - 2 * SIDE_MARGIN;
  if (open_) {
    lay_out_keys();
  }
}

void Keyboard::lay_out_keys() {
  keys_.clear();
  for (int i = 0; i < KEY_ROWS - 1; i++) {
    add_row(i, character_row(i));
  }
  add_row(KEY_ROWS - 1, bottom_row());
  stale_ = true;
}

void Keyboard::add_row(int index, Row row) {
  int y = top_ + theme::INPUT_LINE_HEIGHT + SIDE_MARGIN + index * theme::KEY_HEIGHT;
  float all_shares = 0;
  for (const Key &key : row) {
    all_shares += key.share;
  }
  float x = SIDE_MARGIN;
  for (Key &key : row) {
    float key_width = (width_ - 2 * SIDE_MARGIN) * key.share / all_shares;
    key.rect = {(int)x, y, (int)(x + key_width) - (int)x, theme::KEY_HEIGHT};
    x += key_width;
    keys_.push_back(std::move(key));
  }
}

Keyboard::Row Keyboard::character_row(int index) const {
  bool letters = sheet_ == Sheet::Letters, is_last = index == KEY_ROWS - 2;
  Row row;
  if (is_last && letters) {
    row.push_back({Action::Shift, "", "", true, 1.5f, {}, false});
  }
  const std::string characters = letters ? LETTER_ROWS[index] : SIGN_ROWS[index];
  for (char c : characters) {
    std::string label(1, c);
    if (letters && shift_ != ShiftState::Off && index > 0) {
      label = to_upper_ascii(label);
    }
    row.push_back({Action::Insert, label, label, false, 1, {}, false});
  }
  if (is_last) {
    row.push_back({Action::Backspace, "", "", true, 1.5f, {}, false});
  }
  return row;
}

Keyboard::Row Keyboard::bottom_row() const {
  bool is_address = kind_ == InputKind::Url || kind_ == InputKind::AddressBar;
  auto character = [](const char *label, const char *inserted, float share) {
    return Key{Action::Insert, label, inserted, false, share, {}, false};
  };
  Row row;
  row.push_back(
      {Action::SwitchSheet, sheet_ == Sheet::Letters ? "?123" : "abc", "", true, 1.4f, {}, false});
  if (is_address) {
    row.push_back(character("/", "/", 1));
    row.push_back(character("space", " ", 2.8f));
    row.push_back(character(".", ".", 1));
    row.push_back(character(".com", ".com", 1.3f));
  } else {
    row.push_back({Action::Accent, "á ü ç", "", true, 1.3f, {}, false});
    row.push_back(character(",", ",", 1));
    row.push_back(character("space", " ", 3));
    row.push_back(character(".", ".", 1));
  }
  bool opens_something = kind_ == InputKind::AddressBar || kind_ == InputKind::Url;
  const char *submit = opens_something ? "Go" : "OK";
  row.push_back({Action::Submit, submit, "", false, 1.7f, {}, false});
  return row;
}

bool Keyboard::find_key(const std::string &label, int *x, int *y) const {
  if (!open_) {
    return false;
  }
  for (const Key &key : keys_) {
    if (key.label == label || (key.action == Action::Insert && key.inserted == label)) {
      *x = key.rect.x + key.rect.w / 2;
      *y = key.rect.y + key.rect.h / 2;
      return true;
    }
  }
  return false;
}

/* ---- editing ---- */

void Keyboard::set_text(const std::string &text) {
  if (text == text_) {
    return;
  }
  text_ = text;
  caret_ = std::min(caret_, text_.size());
  while (caret_ > 0 && caret_ < text_.size() && (text_[caret_] & 0xc0) == 0x80) {
    caret_--; // not in the middle of a character
  }
  line_stale_ = true;
}

void Keyboard::insert(const std::string &characters) {
  text_.insert(caret_, characters);
  caret_ += characters.size();
  line_stale_ = true;
  on_edit(text_, characters);
}

void Keyboard::erase_before_caret() {
  size_t begin = previous_character(text_, caret_);
  if (begin == caret_) {
    return;
  }
  text_.erase(begin, caret_ - begin);
  caret_ = begin;
  line_stale_ = true;
  on_edit(text_, "Backspace");
}

void Keyboard::clear_text() {
  text_.clear();
  caret_ = 0;
  line_stale_ = true;
  on_edit(text_, "Delete");
}

void Keyboard::cycle_accent() {
  size_t begin = previous_character(text_, caret_);
  if (begin == caret_) {
    return;
  }
  const std::string letter = text_.substr(begin, caret_ - begin);
  for (const std::string ring : ACCENT_RINGS) {
    size_t at = ring.find(letter);
    if (at == std::string::npos) {
      continue;
    }
    size_t next = next_character(ring, at);
    if (next >= ring.size()) {
      next = 0;
    }
    const std::string replacement = ring.substr(next, next_character(ring, next) - next);
    text_.replace(begin, caret_ - begin, replacement);
    caret_ = begin + replacement.size();
    line_stale_ = true;
    on_edit(text_, replacement);
    return;
  }
}

/* ---- touch ---- */

void Keyboard::press(int x, int y, unsigned now) {
  cancel();
  if (y < top_ + theme::INPUT_LINE_HEIGHT) {
    pressed_zone_ = Zone::InputLine;
    return;
  }
  pressed_zone_ = Zone::Key;
  for (size_t i = 0; i < keys_.size(); i++) {
    if (keys_[i].rect.contains(x, y)) {
      pressed_key_ = (int)i;
      keys_[i].stale = true;
    }
  }
  // Backspace works at once and repeats. All others wait until the finger is lifted.
  if (pressed_key_ >= 0 && keys_[(size_t)pressed_key_].action == Action::Backspace) {
    erase_before_caret();
    repeat_at_ = now + REPEAT_DELAY_MS;
  }
}

void Keyboard::release(int x) {
  Zone zone = pressed_zone_;
  int index = pressed_key_;
  cancel();
  if (zone == Zone::InputLine) {
    if (x < LINE_BUTTON_WIDTH) {
      on_dismiss();
    } else if (x > width_ - LINE_BUTTON_WIDTH) {
      clear_text();
    } else {
      place_caret(x);
    }
  } else if (index >= 0) {
    const Key key = keys_[(size_t)index]; // a copy: the action may lay out the keys anew
    if (key.action != Action::Backspace) {
      perform(key);
    }
  }
}

void Keyboard::cancel() {
  if (pressed_key_ >= 0 && pressed_key_ < (int)keys_.size()) {
    keys_[(size_t)pressed_key_].stale = true;
  }
  pressed_zone_ = Zone::None;
  pressed_key_ = -1;
  repeat_at_ = 0;
}

int Keyboard::tick(unsigned now) {
  constexpr int NOTHING_DUE = 1000;
  if (!repeat_at_) {
    return NOTHING_DUE;
  }
  if ((int)(now - repeat_at_) >= 0) {
    erase_before_caret();
    repeat_at_ = now + REPEAT_INTERVAL_MS;
  }
  return (int)(repeat_at_ - now);
}

void Keyboard::perform(const Key &key) {
  switch (key.action) {
  case Action::Insert:
    insert(key.inserted);
    if (shift_ == ShiftState::Once) {
      shift_ = ShiftState::Off;
      lay_out_keys();
    }
    break;
  case Action::Backspace:
    erase_before_caret();
    break;
  case Action::Shift:
    shift_ = shift_ == ShiftState::Off    ? ShiftState::Once
             : shift_ == ShiftState::Once ? ShiftState::Locked
                                          : ShiftState::Off;
    lay_out_keys();
    break;
  case Action::SwitchSheet:
    sheet_ = sheet_ == Sheet::Letters ? Sheet::Signs : Sheet::Letters;
    lay_out_keys();
    break;
  case Action::Accent:
    cycle_accent();
    break;
  case Action::Submit:
    on_submit(text_);
    break;
  }
}

// Puts the caret where the finger meant it.
void Keyboard::place_caret(int x) {
  float wanted = x - LINE_MARGIN + text_scroll_;
  float passed = 0;
  size_t i = 0;
  while (i < text_.size()) {
    size_t next = next_character(text_, i);
    float character = width_of_text(i, next);
    if (passed + character / 2 > wanted) {
      break;
    }
    passed += character;
    i = next;
  }
  caret_ = i;
  line_stale_ = true;
}

/* ---- painting ---- */

float Keyboard::width_of_text(size_t from, size_t to) const {
  if (kind_ != InputKind::Secret) {
    return text_width(text_.substr(from, to - from), LINE_TEXT_SIZE);
  }
  int dots = 0;
  for (size_t i = from; i < to; i = next_character(text_, i)) {
    dots++;
  }
  return dots * SECRET_DOT_STEP;
}

void Keyboard::paint(Painter &painter) {
  if (!open_) {
    return;
  }
  if (stale_) {
    paint_frame(painter);
  }
  for (size_t i = 0; i < keys_.size(); i++) {
    if (stale_ || keys_[i].stale) {
      paint_key(painter, keys_[i], pressed_key_ == (int)i);
      keys_[i].stale = false;
    }
  }
  if (stale_ || line_stale_) {
    paint_input_line(painter);
  }
  stale_ = line_stale_ = false;
}

// The thin strips around the keys.
void Keyboard::paint_frame(Painter &painter) const {
  int keys_top = top_ + theme::INPUT_LINE_HEIGHT;
  painter.fill_lines(keys_top, keys_top + SIDE_MARGIN, theme::MIDNIGHT);
  painter.fill_lines(bottom_ - SIDE_MARGIN, bottom_, theme::MIDNIGHT);
  for (int x : {0, width_ - SIDE_MARGIN}) {
    for (int y = keys_top; y < bottom_; y += Painter::MAX_PATCH_HEIGHT) {
      painter.begin({x, y, SIDE_MARGIN, std::min(Painter::MAX_PATCH_HEIGHT, bottom_ - y)},
                    theme::MIDNIGHT);
      painter.end();
    }
  }
}

void Keyboard::paint_key(Painter &painter, const Key &key, bool pressed) const {
  const Rect &rect = key.rect;
  float x = rect.x + 3.f, y = rect.y + 3.f, w = rect.w - 6.f, h = rect.h - 6.f;
  constexpr float RADIUS = 10;
  bool is_submit = key.action == Action::Submit;
  bool is_on = key.action == Action::Shift && shift_ != ShiftState::Off;

  painter.begin(rect, theme::MIDNIGHT);
  if (pressed) {
    painter.round_rect(x, y, w, h, RADIUS, is_submit ? theme::LILAC : theme::PRESSED);
  } else if (is_submit) {
    painter.gradient_rect(x, y, w, h, RADIUS, x, w);
  } else if (is_on) {
    painter.round_rect(x, y, w, h, RADIUS, theme::COSMIC_PURPLE);
  } else {
    painter.round_rect(x, y, w, h, RADIUS, key.is_function ? theme::KEY_FUNCTION : theme::KEY);
  }

  if (key.action == Action::Backspace) {
    painter.icon(Icon::Backspace, rect.center_x(), rect.center_y(), theme::TEXT);
  } else if (key.action == Action::Shift) {
    painter.icon(shift_ == ShiftState::Locked ? Icon::ShiftLocked : Icon::Shift, rect.center_x(),
                 rect.center_y(), theme::TEXT);
  } else {
    bool is_word = key.label.size() > 2;
    float size = is_word ? 21 : 27;
    painter.text(rect.center_x() - text_width(key.label, size, is_submit) / 2,
                 rect.center_y() + size * .36f, key.label, size, theme::TEXT, is_submit);
  }
  painter.end();
}

void Keyboard::paint_input_line(Painter &painter) {
  const Rect line = {0, top_, width_, theme::INPUT_LINE_HEIGHT};
  const int left = LINE_MARGIN, right = width_ - LINE_MARGIN;
  const float base = line.center_y() + 10;
  constexpr float CARET_ROOM = 20;

  // Scroll a long text so that the caret stays in sight.
  float room = (float)(right - left);
  float caret = width_of_text(0, caret_), all = width_of_text(0, text_.size());
  if (caret - text_scroll_ > room - CARET_ROOM) {
    text_scroll_ = caret - room + CARET_ROOM;
  }
  if (caret < text_scroll_) {
    text_scroll_ = std::max(0.f, caret - 3 * CARET_ROOM);
  }
  if (all < room) {
    text_scroll_ = 0;
  }
  const float text_x = left - text_scroll_;

  painter.begin(line, theme::MIDNIGHT);
  painter.round_rect(70, line.y + 7.f, width_ - 140.f, line.h - 12.f, 12, theme::VOID_BLACK);
  painter.icon(Icon::ChevronDown, 35, line.center_y(), theme::TEXT_MUTED);
  if (text_.empty()) {
    painter.text((float)left, base, hint_, 23, theme::TEXT_MUTED, false, right);
  } else {
    painter.icon(Icon::Close, width_ - 35.f, line.center_y(), theme::TEXT_MUTED);
    if (kind_ == InputKind::Secret) {
      constexpr float DOT = 9;
      for (float x = text_x + 1; x < text_x + all && x < right; x += SECRET_DOT_STEP) {
        if (x >= left - DOT) {
          painter.round_rect(x, base - 12, DOT, DOT, DOT / 2, theme::TEXT);
        }
      }
    } else {
      painter.clipped_text(text_x, base, text_, LINE_TEXT_SIZE, theme::TEXT, left - 4, right + 4);
    }
  }
  painter.round_rect(text_x + caret, line.y + 15.f, 2.5f, line.h - 28.f, 1, theme::NOVA_PINK);
  painter.end();
}
