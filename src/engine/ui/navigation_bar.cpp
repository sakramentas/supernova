// SPDX-License-Identifier: MIT
#include "engine/ui/navigation_bar.h"
#include "engine/ui/theme.h"

namespace {

constexpr int TABS = (int)HomeTab::Count;

struct TabLook {
  const char *label;
  Icon icon;
};

constexpr TabLook LOOKS[TABS] = {{"Home", Icon::Home},
                                 {"Favorites", Icon::Star},
                                 {"Media", Icon::Media},
                                 {"Settings", Icon::Settings}};

} // namespace

void NavigationBar::layout(int width, int bottom) {
  width_ = width;
  bottom_ = bottom;
  stale_ = true;
}

void NavigationBar::set_active(HomeTab tab) {
  if (tab != active_) {
    active_ = tab;
    stale_ = true;
  }
}

int NavigationBar::height() const {
  return is_visible() ? theme::NAVIGATION_HEIGHT : 0;
}

Rect NavigationBar::tab_rect(int index) const {
  int left = width_ * index / TABS;
  int right = width_ * (index + 1) / TABS;
  return {left, bottom_ - height(), right - left, height()};
}

void NavigationBar::press(int x) {
  pressed_ = (HomeTab)(x * TABS / width_);
  stale_ = true;
}

HomeTab NavigationBar::release() {
  HomeTab tab = pressed_;
  cancel();
  return tab;
}

void NavigationBar::cancel() {
  stale_ |= pressed_ != HomeTab::None;
  pressed_ = HomeTab::None;
}

void NavigationBar::paint(Painter &painter) {
  if (!is_visible() || !stale_) {
    return;
  }
  stale_ = false;
  for (int i = 0; i < TABS; i++) {
    paint_tab(painter, i);
  }
}

void NavigationBar::paint_tab(Painter &painter, int index) const {
  constexpr float PILL_WIDTH = 116, PILL_HEIGHT = 42, LABEL_SIZE = 17;
  Rect rect = tab_rect(index);
  bool active = index == (int)active_, pressed = index == (int)pressed_;
  painter.begin(rect, theme::MIDNIGHT);
  painter.round_rect((float)rect.x, (float)rect.y, (float)rect.w, 1, 0, theme::OUTLINE);
  if (active || pressed) {
    painter.round_rect(rect.center_x() - PILL_WIDTH / 2, rect.y + 6.f, PILL_WIDTH, PILL_HEIGHT, 14,
                       pressed ? theme::PRESSED : theme::ACTIVE_PILL);
  }
  const TabLook &look = LOOKS[index];
  uint32_t color = active ? theme::LILAC : theme::TEXT_MUTED;
  painter.icon(look.icon, rect.center_x(), rect.y + 27.f, color);
  painter.text(rect.center_x() - text_width(look.label, LABEL_SIZE) / 2, rect.bottom() - 9.f,
               look.label, LABEL_SIZE, color);
  painter.end();
}
