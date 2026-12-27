// SPDX-License-Identifier: MIT
#include "engine/ui/toolbar.h"
#include "engine/internal_pages.h"
#include "engine/ui/theme.h"
#include <algorithm>

namespace {

constexpr int BUTTON_WIDTH = 66;
constexpr int BUTTONS_HEIGHT = theme::TOOLBAR_HEIGHT - theme::PROGRESS_HEIGHT;
constexpr float ADDRESS_SIZE = 22;
constexpr float TITLE_SIZE = 32;
constexpr float NOTICE_SIZE = 19;

std::string host_of(const std::string &url) {
  size_t scheme = url.find("://");
  if (scheme == std::string::npos) {
    return "";
  }
  size_t host = scheme + 3;
  return url.substr(host, url.find_first_of("/?#", host) - host);
}

// Leaves out what everybody knows: https://, www. and the last slash.
std::string without_decoration(const std::string &url) {
  size_t scheme = url.find("://");
  std::string text = scheme == std::string::npos ? url : url.substr(scheme + 3);
  if (text.compare(0, 4, "www.") == 0) {
    text = text.substr(4);
  }
  if (!text.empty() && text.back() == '/') {
    text.pop_back();
  }
  return text;
}

} // namespace

void Toolbar::layout(int width, int top, bool full_screen) {
  width_ = width;
  top_ = top;
  full_screen_ = full_screen;
  add_items();
}

void Toolbar::set_site_app(const std::string &name, const std::string &home_url) {
  site_name_ = name;
  site_home_ = home_url;
  add_items();
}

void Toolbar::set_hidden(bool hidden, const std::string &notice) {
  hidden_ = hidden;
  notice_ = notice;
  items_stale_ = true;
}

bool Toolbar::is_away_from_site() const {
  return is_site_app() && url_.compare(0, 4, "http") == 0 && host_of(url_) != host_of(site_home_);
}

void Toolbar::add_items() {
  items_.clear();
  pressed_ = -1;
  int left = 0, right = width_;
  auto add_left = [&](Button button) {
    items_.push_back({button, {left, top_, BUTTON_WIDTH, BUTTONS_HEIGHT}, false});
    left += BUTTON_WIDTH;
  };
  auto add_right = [&](Button button) {
    right -= BUTTON_WIDTH;
    items_.push_back({button, {right, top_, BUTTON_WIDTH, BUTTONS_HEIGHT}, false});
  };
  add_left(Button::Back);
  add_left(Button::Home);
  if (!full_screen_) {
    add_right(Button::FullScreen);
  } else if (is_site_app()) {
    add_right(Button::HideOrKeep);
  }
  add_right(Button::Menu);
  add_right(Button::ReloadOrStop);
  if (site_name_.empty()) {
    add_right(Button::SaveSite);
  }
  items_.push_back({Button::Address, {left, top_, right - left, BUTTONS_HEIGHT}, false});
  invalidate();
}

void Toolbar::set_page(const std::string &url, const std::string &title, bool can_go_back,
                       bool saved) {
  if (url == url_ && title == title_ && can_go_back == can_go_back_ && saved == saved_) {
    return;
  }
  title_stale_ |= title != title_ || url != url_;
  items_stale_ = true;
  url_ = url;
  title_ = title;
  can_go_back_ = can_go_back;
  saved_ = saved;
}

void Toolbar::set_progress(int percent) {
  if (percent == progress_) {
    return;
  }
  bool was_loading = is_loading();
  progress_ = percent;
  progress_stale_ = true;
  items_stale_ |= was_loading != is_loading(); // reload turns into stop
}

/* ---- touch ---- */

void Toolbar::mark_pressed_stale() {
  if (pressed_ >= 0) {
    items_[(size_t)pressed_].stale = true;
  }
}

std::optional<Toolbar::Button> Toolbar::button_at(int x, int y) const {
  for (const Item &item : items_) {
    if (item.rect.contains(x, y)) {
      return item.button;
    }
  }
  return std::nullopt;
}

void Toolbar::press(int x, int y) {
  pressed_ = -1;
  for (size_t i = 0; i < items_.size(); i++) {
    if (items_[i].rect.contains(x, y)) {
      pressed_ = (int)i;
    }
  }
  mark_pressed_stale();
}

std::optional<Toolbar::Button> Toolbar::release() {
  if (pressed_ < 0) {
    return std::nullopt;
  }
  Button button = items_[(size_t)pressed_].button;
  cancel();
  return button;
}

void Toolbar::cancel() {
  mark_pressed_stale();
  pressed_ = -1;
}

/* ---- painting ---- */

void Toolbar::invalidate() {
  items_stale_ = title_stale_ = progress_stale_ = true;
}

void Toolbar::paint(Painter &painter) {
  for (size_t i = 0; i < items_.size(); i++) {
    if (items_stale_ || items_[i].stale) {
      paint_item(painter, items_[i], pressed_ == (int)i);
      items_[i].stale = false;
    }
  }
  items_stale_ = false;
  paint_progress_only(painter);
}

void Toolbar::paint_progress_only(Painter &painter) {
  if (progress_stale_) {
    paint_progress(painter, top_ + BUTTONS_HEIGHT, progress_ / 100.f);
    progress_stale_ = false;
  }
}

void Toolbar::paint_progress_over_page(Painter &painter) {
  if (progress_stale_) {
    paint_progress(painter, top_, progress_ / 100.f);
    progress_stale_ = false;
  }
}

void Toolbar::paint_title(Painter &painter) {
  if (!title_stale_) {
    return;
  }
  title_stale_ = false;
  if (top_ == 0) {
    return; // no banner, no title
  }
  std::string title = !title_.empty() ? title_ : !site_name_.empty() ? site_name_ : "Supernova";
  painter.fill_lines(0, top_, theme::MIDNIGHT);
  painter.begin({0, top_ / 2 - 34, width_, 60}, theme::MIDNIGHT);
  painter.text(28, top_ / 2.f + 8, title, TITLE_SIZE, theme::TEXT, true, width_ - 20);
  painter.end();
}

void Toolbar::paint_item(Painter &painter, const Item &item, bool pressed) const {
  painter.begin(item.rect, theme::MIDNIGHT);
  if (item.button != Button::Address) {
    paint_button(painter, item, pressed);
  } else if (site_name_.empty()) {
    paint_address(painter, item.rect, pressed);
  } else {
    paint_site_name(painter, item.rect);
  }
  painter.end();
}

void Toolbar::paint_button(Painter &painter, const Item &item, bool pressed) const {
  const Rect &rect = item.rect;
  bool enabled = item.button != Button::Back || can_go_back_;
  if (pressed && enabled) {
    painter.round_rect(rect.x + 5.f, rect.y + 6.f, rect.w - 10.f, rect.h - 10.f, 14,
                       theme::PRESSED);
  }
  uint32_t color = enabled ? theme::TEXT : theme::TEXT_DISABLED;
  Icon icon = Icon::Back;
  switch (item.button) {
  case Button::Back:
  case Button::Address:
    break;
  case Button::Home:
    icon = Icon::Home;
    break;
  case Button::SaveSite:
    icon = saved_ ? Icon::StarFilled : Icon::Star;
    color = saved_ ? theme::SOLAR_CORAL : color;
    break;
  case Button::ReloadOrStop:
    icon = is_loading() ? Icon::Close : Icon::Reload;
    break;
  case Button::Menu:
    icon = Icon::Menu;
    break;
  case Button::FullScreen:
    icon = Icon::EnterFullScreen;
    break;
  case Button::HideOrKeep:
    icon = hidden_ ? Icon::Pin : Icon::ChevronUp;
    break;
  }
  painter.icon(icon, rect.center_x(), rect.center_y() + 1, color);
}

std::string Toolbar::shown_address() const {
  if (is_internal_page(url_)) {
    return to_supernova_address(url_);
  }
  return without_decoration(url_);
}

void Toolbar::paint_address(Painter &painter, const Rect &rect, bool pressed) const {
  painter.round_rect(rect.x + 4.f, rect.y + 7.f, rect.w - 8.f, rect.h - 13.f, 12,
                     pressed ? theme::PRESSED : theme::FIELD);
  std::string address = shown_address();
  float left = rect.x + 22.f, base = rect.center_y() + 9;
  int right = rect.right() - 18;
  if (is_internal_page(url_) || address.empty()) {
    painter.text(left, base, address, ADDRESS_SIZE, theme::TEXT_MUTED, false, right);
    return;
  }
  // The site is bright and the rest is not: that is the part that says whom one talks to.
  size_t path = std::min(address.find_first_of("/?#"), address.size());
  std::string site = address.substr(0, path);
  painter.text(left, base, site, ADDRESS_SIZE, theme::TEXT, false, right);
  painter.text(left + text_width(site, ADDRESS_SIZE), base, address.substr(path), ADDRESS_SIZE,
               theme::TEXT_MUTED, false, right);
}

void Toolbar::paint_site_name(Painter &painter, const Rect &rect) const {
  if (!notice_.empty()) {
    float x = rect.x + (rect.w - text_width(notice_, NOTICE_SIZE)) / 2;
    painter.text(std::max(rect.x + 6.f, x), rect.center_y() + 7, notice_, NOTICE_SIZE, theme::LILAC,
                 false, rect.right() - 6);
    return;
  }
  // Away from its own site, the app shows where it is.
  bool is_away = is_away_from_site();
  std::string text = is_away ? host_of(url_) : site_name_;
  bool bold = !is_away;
  float centered = rect.x + (rect.w - text_width(text, ADDRESS_SIZE, bold)) / 2;
  painter.text(std::max(rect.x + 6.f, centered), rect.center_y() + 9, text, ADDRESS_SIZE,
               is_away ? theme::TEXT_MUTED : theme::TEXT, bold, rect.right() - 6);
}

void Toolbar::paint_progress(Painter &painter, int y, float done) const {
  painter.begin({0, y, width_, theme::PROGRESS_HEIGHT}, theme::MIDNIGHT);
  if (done > 0) {
    painter.gradient_rect(0, (float)y, width_ * done, theme::PROGRESS_HEIGHT, 0, 0, (float)width_);
  }
  painter.end();
}
