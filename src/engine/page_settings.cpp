// SPDX-License-Identifier: MIT
#include "engine/page_settings.h"

#include <algorithm>

#include "engine/internal_pages.h"

/* A page for computers expects a window that is about as wide as this. */
static constexpr float DESKTOP_WIDTH = 1024;

static constexpr unsigned ZOOM_PAUSE_MS = 350;
static constexpr int NOTHING_DUE = 1000;

void PageSettings::page_replaced(bool is_own_page) {
  if (is_zoom_pending_) {
    store_.set(url_, settings_); // that of the page before
  }
  url_ = is_own_page ? HOME_PAGE : page_.url;
  settings_ = store_.of(url_);
  page_.is_desktop_site = settings_.wants_desktop_site;
  is_zoom_pending_ = false;
  view_.set_zoom(pixels_per_css_pixel());
  show_in_menu();
}

float PageSettings::pixels_per_css_pixel() const {
  const float zoom = (float)settings_.zoom / 100;
  const float shrinking = std::min(1.f, (float)view_.width / DESKTOP_WIDTH);
  return page_.is_desktop_site ? zoom * shrinking : zoom;
}

void PageSettings::show_in_menu() {
  MenuSheet::State state;
  state.is_web_site = url_.compare(0, 4, "http") == 0;
  state.zoom = settings_.zoom;
  state.is_desktop_site = settings_.wants_desktop_site;
  shell_.set_menu(state);
}

void PageSettings::set_zoom(int percent) {
  settings_.zoom = percent;
  is_zoom_pending_ = true;
  zoom_due_at_ = host_.ticks() + ZOOM_PAUSE_MS;
  show_in_menu();
}

void PageSettings::set_desktop_site(bool is_wanted) {
  if (is_wanted != settings_.wants_desktop_site) {
    settings_.wants_desktop_site = is_wanted;
    store_.set(url_, settings_);
    navigation_.reload();
  }
}

int PageSettings::tick(unsigned now) {
  if (!is_zoom_pending_) {
    return NOTHING_DUE;
  }
  const int remaining = (int)(zoom_due_at_ - now);
  if (remaining > 0) {
    return remaining;
  }
  is_zoom_pending_ = false;
  store_.set(url_, settings_);
  view_.set_zoom(pixels_per_css_pixel());
  if (script_.is_running()) {
    script_.call("zoomed");
    document_.update_without_delay();
  }
  return 0;
}
