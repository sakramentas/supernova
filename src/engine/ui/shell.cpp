// SPDX-License-Identifier: MIT
#include "engine/ui/shell.h"
#include "abi/engine_api.h"
#include "engine/internal_pages.h"
#include "engine/ui/theme.h"
#include <algorithm>

namespace {

const char ADDRESS_HINT[] = "Search or enter an address";

// Below this height the home page needs the room more than the navigation bar does.
constexpr int MIN_HEIGHT_FOR_NAVIGATION = 480;

// How long a hidden toolbar shows itself.
constexpr unsigned REVEAL_MS = 6000;
constexpr unsigned NOTICE_MS = 3500;
constexpr char HOW_TO_REVEAL[] = "Pull the page down to see this bar";

} // namespace

Shell::Shell() {
  video_controls_.restore_page_lines = [this](int from, int to) { restore_page_lines(from, to); };
  keyboard_.on_edit = [this](const std::string &text, const std::string &key) {
    on_action(Action::TextEdited, text, key);
  };
  keyboard_.on_submit = [this](const std::string &text) {
    if (is_editing_address()) {
      const std::string address = text; // closing the keyboard clears it
      close_panel();
      on_action(Action::Navigate, address, "");
    } else {
      on_action(Action::Submit, text, "");
    }
  };
  keyboard_.on_dismiss = [this] {
    bool was_address = is_editing_address();
    close_panel();
    if (!was_address) {
      on_action(Action::KeyboardClosed, "", "");
    }
  };
}

/* ---- the window ---- */

void Shell::resize(int width, int height, int banner_height, bool full_screen) {
  bool unchanged = width == width_ && height == height_ && banner_height == banner_height_ &&
                   full_screen == full_screen_;
  if (unchanged) { // shown again after it was hidden: the picture has been wiped
    invalidate_all();
    return;
  }
  width_ = width;
  height_ = height;
  banner_height_ = banner_height;
  full_screen_ = full_screen;
  cancel_touch();
  presenter_.resize(width, height);
  toolbar_.layout(width, banner_height, full_screen);
  navigation_.layout(width, height);
  keyboard_.layout(width, height);
  list_.layout(width, page_top(), height);
}

void Shell::invalidate_all() {
  toolbar_.invalidate();
  navigation_.invalidate();
  keyboard_.invalidate();
  list_.invalidate();
  gap_stale_ = true;
}

// In an open tile the toolbar stays, because it has the button for the whole screen.
bool Shell::hides_toolbar() const {
  return toolbar_hidden_ && toolbar_.is_site_app() && !has_banner();
}

bool Shell::toolbar_is_visible() const {
  if (video_fullscreen_) {
    return false;
  }
  return !hides_toolbar() || hide_toolbar_at_ || toolbar_.is_away_from_site();
}

bool Shell::progress_is_over_page() const {
  return !toolbar_is_visible() && !video_fullscreen_ && toolbar_.is_loading();
}

int Shell::page_top() const {
  if (video_fullscreen_) {
    return banner_height_;
  }
  return banner_height_ + (toolbar_is_visible() ? theme::TOOLBAR_HEIGHT : 0);
}

// Does not change when a site app shows its toolbar: the page would have to be laid out anew.
int Shell::page_height() const {
  if (video_fullscreen_) {
    return height_ - banner_height_;
  }
  int above = hides_toolbar() ? 0 : theme::TOOLBAR_HEIGHT;
  return height_ - banner_height_ - above - navigation_.height();
}

int Shell::panel_top() const {
  if (keyboard_.is_open()) {
    return keyboard_.top();
  }
  return list_.is_open() ? list_.top() : height_;
}

int Shell::visible_page_lines() const {
  return std::max(0, std::min(page_height(), panel_top() - page_top()));
}

template <typename Change>
void Shell::change_page_area(Change change) {
  int top = page_top(), height = page_height(), covered = covered_lines();
  change();
  if (top != page_top() || height != page_height() || covered != covered_lines()) {
    toolbar_.invalidate();
    navigation_.invalidate();
    on_action(Action::PageAreaChanged, "", "");
  }
}

void Shell::set_toolbar_hidden(bool hidden) {
  toolbar_hidden_ = hidden;
  toolbar_.set_hidden(hidden, "");
}

void Shell::reveal_toolbar(unsigned now) {
  if (hides_toolbar()) {
    change_page_area([&] { hide_toolbar_at_ = std::max(1u, now + REVEAL_MS); });
  }
}

void Shell::hide_or_keep_toolbar(unsigned now) {
  change_page_area([&] {
    toolbar_hidden_ = !toolbar_hidden_;
    toolbar_.set_hidden(toolbar_hidden_, toolbar_hidden_ ? HOW_TO_REVEAL : "");
    hide_toolbar_at_ = toolbar_hidden_ ? std::max(1u, now + NOTICE_MS) : 0;
  });
  on_action(Action::ToolbarHidden, toolbar_hidden_ ? "hidden" : "shown", "");
}

void Shell::page_was_painted(int from, int to) {
  if (progress_is_over_page() && from < page_top() + theme::PROGRESS_HEIGHT && to > page_top()) {
    toolbar_.invalidate_progress();
  }
}

int Shell::tick(unsigned now) {
  int next = keyboard_.tick(now);
  if (hide_toolbar_at_) {
    int left = (int)(hide_toolbar_at_ - now);
    if (left <= 0 && holder_ != Holder::Toolbar) {
      change_page_area([&] { hide_toolbar_at_ = 0; });
      toolbar_.set_hidden(toolbar_hidden_, "");
    } else {
      next = std::min(next, std::max(1, left));
    }
  }
  return next;
}

/* ---- the page ---- */

void Shell::set_page(const std::string &url, const std::string &title, bool can_go_back,
                     bool saved) {
  change_page_area([&] {
    toolbar_.set_page(url, title, can_go_back, saved);
    bool has_room = height_ - banner_height_ >= MIN_HEIGHT_FOR_NAVIGATION;
    navigation_.set_active(has_room ? home_tab_of(url) : HomeTab::None);
  });
}

void Shell::set_site_app(const std::string &name, const std::string &home_url) {
  toolbar_.set_site_app(name, home_url);
}

void Shell::set_progress(int percent) {
  toolbar_.set_progress(percent);
}

/* ---- the panel ---- */

void Shell::open_keyboard(InputKind kind, const std::string &value, const std::string &hint) {
  list_.close();
  cancel_touch();
  keyboard_.open(kind, value, hint);
  gap_stale_ = true;
}

void Shell::open_list(const std::vector<std::string> &rows, int chosen) {
  keyboard_.close();
  cancel_touch();
  list_.open(rows, chosen, width_, page_top(), height_);
  gap_stale_ = true;
}

void Shell::close_panel() {
  if (!panel_open()) {
    return;
  }
  if (panel_covers_toolbar()) {
    toolbar_.invalidate();
  }
  navigation_.invalidate();
  cancel_touch();
  keyboard_.close();
  list_.close();
}

void Shell::edit_address() {
  on_action(Action::KeyboardClosed, "", ""); // a field of the page loses the keyboard
  const std::string &url = toolbar_.url();
  open_keyboard(InputKind::AddressBar, is_internal_page(url) ? "" : url, ADDRESS_HINT);
  on_action(Action::KeyboardOpened, "", "");
}

/* ---- video ---- */

void Shell::set_video(const VideoState &state) {
  video_controls_.set_state(state, width_, height_, page_top(), page_top() + visible_page_lines());
}

bool Shell::video_controls_contain(int x, int y) const {
  return !panel_open() && y >= page_top() && video_controls_.contains(x, y);
}

void Shell::set_video_fullscreen(bool on) {
  if (on != video_fullscreen_) {
    video_fullscreen_ = on;
    toolbar_.invalidate();
    navigation_.invalidate();
  }
}

bool Shell::paint_video_controls(unsigned short *pixels, int stride, int *from, int *to) {
  presenter_.begin_frame(pixels, stride, page_top(), page_top() + visible_page_lines());
  video_controls_.paint(presenter_);
  return presenter_.end_frame(from, to);
}

/* ---- touch ---- */

Shell::Holder Shell::holder_at(int x, int y) const {
  (void)x;
  if (panel_open() && y >= panel_top()) {
    return keyboard_.is_open() ? Holder::Keyboard : Holder::List;
  }
  if (y < banner_height_) {
    return Holder::HeadUnit;
  }
  if (y < page_top()) {
    // The toolbar is not always in sight: then the touch does nothing.
    bool in_sight = toolbar_is_visible() && !panel_covers_toolbar();
    return in_sight ? Holder::Toolbar : Holder::HeadUnit;
  }
  return !video_fullscreen_ && navigation_.contains(y) ? Holder::Navigation : Holder::None;
}

bool Shell::touch(int kind, int x, int y, unsigned now) {
  if (kind == TOUCH_DOWN) {
    cancel_touch();
    holder_ = holder_at(x, y);
    press(x, y, now);
    return holder_ != Holder::None;
  }
  if (holder_ == Holder::None) {
    return false;
  }
  if (kind == TOUCH_MOVE) {
    if (holder_ == Holder::List) {
      list_.move(y);
    }
  } else if (kind == TOUCH_UP) {
    release(x, now);
  } else {
    cancel_touch();
  }
  return true;
}

void Shell::press(int x, int y, unsigned now) {
  switch (holder_) {
  case Holder::Toolbar:
    toolbar_.press(x, y);
    break;
  case Holder::Navigation:
    navigation_.press(x);
    break;
  case Holder::Keyboard:
    keyboard_.press(x, y, now);
    break;
  case Holder::List:
    list_.press(y);
    break;
  case Holder::HeadUnit:
  case Holder::None:
    break;
  }
}

void Shell::release(int x, unsigned now) {
  Holder holder = holder_;
  holder_ = Holder::None;
  if (holder == Holder::Toolbar) {
    if (auto button = toolbar_.release()) {
      perform(*button, now);
    }
  } else if (holder == Holder::Navigation) {
    HomeTab tab = navigation_.release();
    if (tab != HomeTab::None) {
      on_action(Action::Navigate, home_tab_url(tab), "");
    }
  } else if (holder == Holder::Keyboard) {
    keyboard_.release(x);
  } else if (holder == Holder::List) {
    int row = list_.release();
    if (row >= 0) {
      close_panel();
      on_action(Action::ListItemChosen, std::to_string(row), "");
    }
  }
}

void Shell::cancel_touch() {
  holder_ = Holder::None;
  toolbar_.cancel();
  navigation_.cancel();
  keyboard_.cancel();
  list_.cancel();
}

void Shell::perform(Toolbar::Button button, unsigned now) {
  if (hide_toolbar_at_) {
    hide_toolbar_at_ = std::max(1u, now + REVEAL_MS); // it is in use
  }
  switch (button) {
  case Toolbar::Button::Back:
    on_action(Action::Back, "", "");
    break;
  case Toolbar::Button::Home:
    on_action(Action::Home, "", "");
    break;
  case Toolbar::Button::Address:
    edit_address();
    break;
  case Toolbar::Button::SaveSite:
    on_action(Action::SaveSite, "", "");
    break;
  case Toolbar::Button::ReloadOrStop:
    on_action(toolbar_.is_loading() ? Action::Stop : Action::Reload, "", "");
    break;
  case Toolbar::Button::FullScreen:
    on_action(Action::FullScreen, "", "");
    break;
  case Toolbar::Button::HideOrKeep:
    hide_or_keep_toolbar(now);
    break;
  }
}

/* ---- painting ---- */

bool Shell::paint(unsigned short *pixels, int stride, int *from, int *to) {
  presenter_.begin_frame(pixels, stride, 0, height_);
  toolbar_.paint_title(presenter_);
  if (panel_covers_toolbar()) {
    if (gap_stale_ && panel_top() > banner_height_) {
      presenter_.fill_lines(banner_height_, panel_top(), theme::MIDNIGHT);
    }
  } else if (toolbar_is_visible()) {
    toolbar_.paint(presenter_);
  } else if (progress_is_over_page()) {
    toolbar_.paint_progress_over_page(presenter_);
  } else if (progress_was_over_page_ && !video_fullscreen_) {
    restore_page_lines(page_top(), page_top() + theme::PROGRESS_HEIGHT);
  }
  progress_was_over_page_ = progress_is_over_page();
  gap_stale_ = false;
  if (!panel_open() && !video_fullscreen_) {
    navigation_.paint(presenter_);
  }
  keyboard_.paint(presenter_);
  list_.paint(presenter_);
  return presenter_.end_frame(from, to);
}
