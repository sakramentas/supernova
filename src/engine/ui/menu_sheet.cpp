// SPDX-License-Identifier: MIT
#include "engine/ui/menu_sheet.h"
#include "engine/ui/theme.h"
#include <algorithm>

namespace {

constexpr int ZOOM_STEPS[] = {50, 60, 70, 80, 90, 100, 110, 125, 150, 175, 200, 250, 300};

constexpr int ROW_HEIGHT = 74;
constexpr int MARGIN = 24;
constexpr int ICON_X = 42;
constexpr int LABEL_X = 78;
constexpr float LABEL_SIZE = 24;
constexpr float BUTTON_TEXT_SIZE = 21;
constexpr int BUTTON_HEIGHT = 54;
constexpr int BUTTON_GAP = 8;
constexpr int ZOOM_BUTTON_WIDTH = 84;
constexpr int ZOOM_VALUE_WIDTH = 116;
constexpr int VIEW_BUTTON_WIDTH = 142;

} // namespace

int next_zoom(int percent, int direction) {
  if (direction > 0) {
    for (int step : ZOOM_STEPS) {
      if (step > percent) {
        return step;
      }
    }
    return percent;
  }
  int smaller = percent;
  for (int step : ZOOM_STEPS) {
    if (step < percent) {
      smaller = step;
    }
  }
  return smaller;
}

void MenuSheet::set_state(const State &state) {
  state_ = state;
  stale_ = open_;
}

void MenuSheet::open(int width, int bottom) {
  open_ = true;
  layout(width, bottom);
}

void MenuSheet::close() {
  open_ = stale_ = false;
  cancel();
}

void MenuSheet::layout(int width, int bottom) {
  if (!open_) {
    return;
  }
  width_ = width;
  rows_ = {Row::Zoom};
  if (state_.is_web_site) {
    rows_.push_back(Row::View);
  }
  rows_.push_back(Row::Find);
  if (state_.is_web_site && !is_site_app_) {
    rows_.push_back(Row::SaveSite);
  }
  top_ = bottom - (int)rows_.size() * ROW_HEIGHT;
  items_.clear();
  int top = top_;
  for (Row row : rows_) {
    add_items(row, top);
    top += ROW_HEIGHT;
  }
  cancel();
}

void MenuSheet::add_items(Row row, int top) {
  int right = width_ - MARGIN;
  auto add_from_right = [&](Command command, int width) {
    right -= width;
    items_.push_back(
        {command, {right, top + (ROW_HEIGHT - BUTTON_HEIGHT) / 2, width, BUTTON_HEIGHT}});
    right -= BUTTON_GAP;
  };
  switch (row) {
  case Row::Zoom:
    add_from_right(Command::ZoomIn, ZOOM_BUTTON_WIDTH);
    add_from_right(Command::ResetZoom, ZOOM_VALUE_WIDTH);
    add_from_right(Command::ZoomOut, ZOOM_BUTTON_WIDTH);
    break;
  case Row::View:
    add_from_right(Command::DesktopSite, VIEW_BUTTON_WIDTH);
    add_from_right(Command::MobileSite, VIEW_BUTTON_WIDTH);
    break;
  case Row::Find:
    items_.push_back({Command::FindInPage, {0, top, width_, ROW_HEIGHT}});
    break;
  case Row::SaveSite:
    items_.push_back({Command::SaveSite, {0, top, width_, ROW_HEIGHT}});
    break;
  }
}

/* ---- touch ---- */

bool MenuSheet::is_enabled(Command command) const {
  switch (command) {
  case Command::ZoomOut:
    return next_zoom(state_.zoom, -1) != state_.zoom;
  case Command::ZoomIn:
    return next_zoom(state_.zoom, 1) != state_.zoom;
  default:
    return true;
  }
}

void MenuSheet::press(int x, int y) {
  cancel();
  for (size_t i = 0; i < items_.size(); i++) {
    if (items_[i].rect.contains(x, y) && is_enabled(items_[i].command)) {
      pressed_ = (int)i;
    }
  }
}

std::optional<MenuSheet::Command> MenuSheet::release() {
  if (pressed_ < 0) {
    return std::nullopt;
  }
  Command command = items_[(size_t)pressed_].command;
  cancel();
  return command;
}

void MenuSheet::cancel() {
  pressed_ = -1;
  stale_ = open_;
}

/* ---- painting ---- */

void MenuSheet::paint(Painter &painter) {
  if (!open_ || !stale_) {
    return;
  }
  stale_ = false;
  int top = top_;
  for (Row row : rows_) {
    paint_row(painter, row, top);
    top += ROW_HEIGHT;
  }
}

void MenuSheet::paint_row(Painter &painter, Row row, int top) const {
  Rect rect = {0, top, width_, ROW_HEIGHT};
  float middle = rect.center_y();
  painter.begin(rect, theme::MIDNIGHT);
  for (size_t i = 0; i < items_.size(); i++) {
    if (rect.contains(items_[i].rect.x, items_[i].rect.y)) {
      paint_item(painter, items_[i], pressed_ == (int)i);
    }
  }
  painter.round_rect(0, (float)top, (float)width_, 1, 0, theme::OUTLINE);
  switch (row) {
  case Row::Zoom:
    paint_label(painter, Icon::Zoom, "Zoom", middle);
    break;
  case Row::View:
    paint_label(painter, Icon::Screen, "View", middle);
    break;
  case Row::Find:
    paint_label(painter, Icon::Search, "Find in page", middle);
    break;
  case Row::SaveSite:
    paint_label(painter, Icon::Star, "Make this site an app", middle);
    break;
  }
  painter.end();
}

void MenuSheet::paint_label(Painter &painter, Icon icon, const char *text, float middle) const {
  painter.icon(icon, ICON_X, middle, theme::LILAC);
  painter.text(LABEL_X, middle + 9, text, LABEL_SIZE, theme::TEXT);
}

void MenuSheet::paint_item(Painter &painter, const Item &item, bool pressed) const {
  const Rect &rect = item.rect;
  switch (item.command) {
  case Command::ZoomOut:
    paint_button(painter, item, "\u2212", false, pressed);
    break;
  case Command::ZoomIn:
    paint_button(painter, item, "+", false, pressed);
    break;
  case Command::ResetZoom: {
    std::string value = std::to_string(state_.zoom) + "%";
    float x = rect.center_x() - text_width(value, LABEL_SIZE, true) / 2;
    painter.text(x, rect.center_y() + 9, value, LABEL_SIZE, pressed ? theme::LILAC : theme::TEXT,
                 true);
    break;
  }
  case Command::MobileSite:
    paint_button(painter, item, "Mobile", !state_.is_desktop_site, pressed);
    break;
  case Command::DesktopSite:
    paint_button(painter, item, "Desktop", state_.is_desktop_site, pressed);
    break;
  case Command::FindInPage:
  case Command::SaveSite:
    if (pressed) {
      painter.round_rect((float)rect.x, (float)rect.y, (float)rect.w, (float)rect.h, 0,
                         theme::PRESSED);
    }
    break;
  }
}

void MenuSheet::paint_button(Painter &painter, const Item &item, const std::string &text,
                             bool chosen, bool pressed) const {
  const Rect &rect = item.rect;
  uint32_t background = chosen ? theme::COSMIC_PURPLE : theme::KEY;
  painter.round_rect((float)rect.x, (float)rect.y, (float)rect.w, (float)rect.h, 14,
                     pressed ? theme::PRESSED : background);
  bool is_sign = item.command == Command::ZoomIn || item.command == Command::ZoomOut;
  float size = is_sign ? 32 : BUTTON_TEXT_SIZE;
  float x = rect.center_x() - text_width(text, size, true) / 2;
  painter.text(x, rect.center_y() + size * .36f, text, size,
               is_enabled(item.command) ? theme::TEXT : theme::TEXT_DISABLED, true);
}
