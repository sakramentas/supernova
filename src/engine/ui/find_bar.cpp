// SPDX-License-Identifier: MIT
#include "engine/ui/find_bar.h"
#include "engine/ui/theme.h"

namespace {

constexpr int BUTTON_WIDTH = 66;
constexpr int HEIGHT = theme::TOOLBAR_HEIGHT - theme::PROGRESS_HEIGHT;
constexpr float WORDS_SIZE = 22;
constexpr float RESULT_SIZE = 19;
constexpr int MOST_COUNTED = 999; // as many as the page marks

} // namespace

void FindBar::close() {
  open_ = stale_ = false;
  words_.clear();
  set_result(-1, 0);
  pressed_ = -1;
}

void FindBar::layout(int width, int top) {
  int right = width - 2 * BUTTON_WIDTH;
  items_ = {
      {Button::Close, {0, top, BUTTON_WIDTH, HEIGHT}},
      {Button::Words, {BUTTON_WIDTH, top, right - BUTTON_WIDTH, HEIGHT}},
      {Button::Previous, {right, top, BUTTON_WIDTH, HEIGHT}},
      {Button::Next, {right + BUTTON_WIDTH, top, BUTTON_WIDTH, HEIGHT}},
  };
  cancel();
}

void FindBar::set_words(const std::string &words) {
  words_ = words;
  stale_ = true;
}

void FindBar::set_result(int current, int count) {
  stale_ |= current != current_ || count != count_;
  current_ = current;
  count_ = count;
}

/* ---- touch ---- */

bool FindBar::is_enabled(Button button) const {
  bool is_step = button == Button::Previous || button == Button::Next;
  return !is_step || count_ > 1;
}

void FindBar::press(int x, int y) {
  cancel();
  for (size_t i = 0; i < items_.size(); i++) {
    if (items_[i].rect.contains(x, y) && is_enabled(items_[i].button)) {
      pressed_ = (int)i;
    }
  }
}

std::optional<FindBar::Button> FindBar::release() {
  if (pressed_ < 0) {
    return std::nullopt;
  }
  Button button = items_[(size_t)pressed_].button;
  cancel();
  return button;
}

void FindBar::cancel() {
  pressed_ = -1;
  stale_ = true;
}

/* ---- painting ---- */

void FindBar::paint(Painter &painter) {
  if (!open_ || !stale_) {
    return;
  }
  stale_ = false;
  for (size_t i = 0; i < items_.size(); i++) {
    const Item &item = items_[i];
    const Rect &rect = item.rect;
    bool pressed = pressed_ == (int)i;
    painter.begin(rect, theme::MIDNIGHT);
    if (item.button == Button::Words) {
      paint_words(painter, rect, pressed);
    } else {
      if (pressed) {
        painter.round_rect(rect.x + 5.f, rect.y + 6.f, rect.w - 10.f, rect.h - 10.f, 14,
                           theme::PRESSED);
      }
      Icon icon = item.button == Button::Close      ? Icon::Close
                  : item.button == Button::Previous ? Icon::ChevronUp
                                                    : Icon::ChevronDown;
      painter.icon(icon, rect.center_x(), rect.center_y() + 1,
                   is_enabled(item.button) ? theme::TEXT : theme::TEXT_DISABLED);
    }
    painter.end();
  }
}

std::string FindBar::result_text() const {
  if (words_.empty()) {
    return "";
  }
  if (count_ == 0) {
    return "Not found";
  }
  return std::to_string(current_ + 1) + " / " + std::to_string(count_) +
         (count_ >= MOST_COUNTED ? "+" : "");
}

void FindBar::paint_words(Painter &painter, const Rect &rect, bool pressed) const {
  painter.round_rect(rect.x + 4.f, rect.y + 7.f, rect.w - 8.f, rect.h - 13.f, 12,
                     pressed ? theme::PRESSED : theme::FIELD);
  float base = rect.center_y() + 9;
  std::string result = result_text();
  float result_x = rect.right() - 22 - text_width(result, RESULT_SIZE);
  painter.text(result_x, base - 1, result, RESULT_SIZE, theme::LILAC);
  bool has_words = !words_.empty();
  painter.text(rect.x + 22.f, base, has_words ? words_ : "Find in page", WORDS_SIZE,
               has_words ? theme::TEXT : theme::TEXT_MUTED, false, (int)result_x - 14);
}
