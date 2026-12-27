// SPDX-License-Identifier: MIT
#include "engine/ui/shell.h"
#include "abi/engine_api.h"
#include "engine/internal_pages.h"
#include "engine/ui/theme.h"
#include <algorithm>

namespace {

const char ADDRESS_HINT[] = "Search or enter an address";
const char FIND_HINT[] = "Find in page";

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
    if (keyboard_.kind() == InputKind::FindBar) {
      find_bar_.set_words(text);
      on_action(Action::Find, text, "");
    } else if (panel_is_for_page()) {
      on_action(Action::TextEdited, text, key);
    }
  };
  keyboard_.on_submit = [this](const std::string &text) {
    if (keyboard_.kind() == InputKind::FindBar) {
      close_panel_for_good();
    } else if (keyboard_.kind() == InputKind::AddressBar) {
      const std::string address = text; // closing the keyboard clears it
      close_panel();
      on_action(Action::Navigate, address, "");
    } else {
      on_action(Action::Submit, text, "");
    }
  };
  keyboard_.on_dismiss = [this] {
    bool was_for_page = panel_is_for_page();
    close_panel_for_good();
    if (was_for_page) {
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
  find_bar_.layout(width, banner_height);
  navigation_.layout(width, height);
  choose_tab(); // an open tile has no room for the tabs, the whole screen has
  keyboard_.layout(width, height);
  list_.layout(width, page_top(), height);
  menu_.layout(width, height);
}

void Shell::invalidate_all() {
  toolbar_.invalidate();
  find_bar_.invalidate();
  navigation_.invalidate();
  keyboard_.invalidate();
  list_.invalidate();
  menu_.invalidate();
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
  return !hides_toolbar() || hide_toolbar_at_ || toolbar_.is_away_from_site() || is_finding();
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
  if (list_.is_open()) {
    return list_.top();
  }
  return menu_.is_open() ? menu_.top() : height_;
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
    find_bar_.invalidate();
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
    bool is_in_use = holder_ == Holder::Toolbar || menu_.is_open() || is_finding();
    if (left <= 0 && !is_in_use) {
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
    choose_tab();
  });
}

void Shell::choose_tab() {
  bool has_room = height_ - banner_height_ >= MIN_HEIGHT_FOR_NAVIGATION;
  navigation_.set_active(has_room ? home_tab_of(toolbar_.url()) : HomeTab::None);
}

void Shell::set_site_app(const std::string &name, const std::string &home_url) {
  toolbar_.set_site_app(name, home_url);
  menu_.set_site_app();
}

void Shell::set_progress(int percent) {
  toolbar_.set_progress(percent);
}

/* ---- the panel ---- */

bool Shell::panel_is_for_page() const {
  bool is_for_browser =
      keyboard_.kind() == InputKind::AddressBar || keyboard_.kind() == InputKind::FindBar;
  return list_.is_open() || (keyboard_.is_open() && !is_for_browser);
}

void Shell::open_keyboard(InputKind kind, const std::string &value, const std::string &hint) {
  list_.close();
  menu_.close();
  cancel_touch();
  keyboard_.open(kind, value, hint);
  gap_stale_ = true;
}

void Shell::open_list(const std::vector<std::string> &rows, int chosen) {
  keyboard_.close();
  menu_.close();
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
    find_bar_.invalidate();
  }
  navigation_.invalidate();
  cancel_touch();
  keyboard_.close();
  list_.close();
  menu_.close();
}

// The same, and the page gets the room.
void Shell::close_panel_for_good() {
  change_page_area([&] { close_panel(); });
}

void Shell::edit_address() {
  on_action(Action::KeyboardClosed, "", ""); // a field of the page loses the keyboard
  const std::string &url = toolbar_.url();
  open_keyboard(InputKind::AddressBar, is_internal_page(url) ? "" : url, ADDRESS_HINT);
  on_action(Action::KeyboardOpened, "", "");
}

/* ---- menu and find in page ---- */

void Shell::open_menu() {
  on_action(Action::KeyboardClosed, "", ""); // a field of the page loses the keyboard
  change_page_area([&] {
    close_panel();
    menu_.open(width_, height_);
    gap_stale_ = true;
  });
}

void Shell::edit_words_to_find() {
  change_page_area([&] { find_bar_.open(); });
  open_keyboard(InputKind::FindBar, find_bar_.words(), FIND_HINT);
  on_action(Action::KeyboardOpened, "", "");
}

void Shell::close_find_bar() {
  if (!is_finding()) {
    return;
  }
  change_page_area([&] {
    if (keyboard_.is_open() && keyboard_.kind() == InputKind::FindBar) {
      close_panel();
    }
    find_bar_.close();
  });
  toolbar_.invalidate();
  on_action(Action::Find, "", "");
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
    return keyboard_.is_open() ? Holder::Keyboard : list_.is_open() ? Holder::List : Holder::Menu;
  }
  if (menu_.is_open() && y >= banner_height_) {
    return Holder::BesideMenu;
  }
  if (y < banner_height_) {
    return Holder::HeadUnit;
  }
  if (y < page_top()) {
    // The toolbar is not always in sight: then the touch does nothing.
    bool in_sight = toolbar_is_visible() && !panel_covers_toolbar();
    Holder bar = is_finding() ? Holder::FindBar : Holder::Toolbar;
    return in_sight ? bar : Holder::HeadUnit;
  }
  return !video_fullscreen_ && navigation_.contains(y) ? Holder::Navigation : Holder::None;
}

bool Shell::leaves_page_at(int x, int y) const {
  if (holder_at(x, y) != Holder::Toolbar) {
    return false;
  }
  const auto button = toolbar_.button_at(x, y);
  return button == Toolbar::Button::Back || button == Toolbar::Button::Home ||
         button == Toolbar::Button::ReloadOrStop;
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
  case Holder::FindBar:
    find_bar_.press(x, y);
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
  case Holder::Menu:
    menu_.press(x, y);
    break;
  case Holder::BesideMenu:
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
  } else if (holder == Holder::FindBar) {
    if (auto button = find_bar_.release()) {
      perform(*button);
    }
  } else if (holder == Holder::Menu) {
    if (auto command = menu_.release()) {
      perform(*command);
    }
  } else if (holder == Holder::BesideMenu) {
    close_panel_for_good();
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
  find_bar_.cancel();
  navigation_.cancel();
  keyboard_.cancel();
  list_.cancel();
  menu_.cancel();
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
  case Toolbar::Button::Menu:
    open_menu();
    break;
  case Toolbar::Button::FullScreen:
    on_action(Action::FullScreen, "", "");
    break;
  case Toolbar::Button::HideOrKeep:
    hide_or_keep_toolbar(now);
    break;
  }
}

void Shell::perform(FindBar::Button button) {
  switch (button) {
  case FindBar::Button::Close:
    close_find_bar();
    break;
  case FindBar::Button::Words:
    edit_words_to_find();
    break;
  case FindBar::Button::Previous:
    on_action(Action::FindNext, "-1", "");
    break;
  case FindBar::Button::Next:
    on_action(Action::FindNext, "1", "");
    break;
  }
}

// The menu stays for the zoom, so that one can press again and see the page change.
void Shell::perform(MenuSheet::Command command) {
  const int zoom = menu_.state().zoom;
  switch (command) {
  case MenuSheet::Command::ZoomOut:
    on_action(Action::SetZoom, std::to_string(next_zoom(zoom, -1)), "");
    break;
  case MenuSheet::Command::ZoomIn:
    on_action(Action::SetZoom, std::to_string(next_zoom(zoom, 1)), "");
    break;
  case MenuSheet::Command::ResetZoom:
    on_action(Action::SetZoom, "100", "");
    break;
  case MenuSheet::Command::MobileSite:
  case MenuSheet::Command::DesktopSite:
    close_panel_for_good();
    on_action(Action::SetDesktopSite,
              command == MenuSheet::Command::DesktopSite ? "desktop" : "mobile", "");
    break;
  case MenuSheet::Command::FindInPage:
    edit_words_to_find();
    break;
  case MenuSheet::Command::SaveSite:
    close_panel_for_good();
    on_action(Action::SaveSite, "", "");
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
  } else if (is_finding() && toolbar_is_visible()) {
    find_bar_.paint(presenter_);
    toolbar_.paint_progress_only(presenter_);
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
  menu_.paint(presenter_);
  return presenter_.end_frame(from, to);
}
