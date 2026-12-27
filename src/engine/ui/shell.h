// SPDX-License-Identifier: MIT
//
// Everything in the window that is not the page: the toolbar, the navigation bar of the home
// page, the keyboard, the list of a <select>, the menu, the bar of "find in page" and the video
// controls.
//
// The Shell decides who gets a touch, how much room is left for the page, and what has to be
// painted. The parts themselves know nothing of each other. It is painted independently of the
// page, so that no page, however slow, can hold up a finger.
#pragma once
#include "engine/ui/find_bar.h"
#include "engine/ui/keyboard.h"
#include "engine/ui/list_picker.h"
#include "engine/ui/menu_sheet.h"
#include "engine/ui/navigation_bar.h"
#include "engine/ui/painter.h"
#include "engine/ui/toolbar.h"
#include "engine/ui/video_controls.h"
#include <functional>
#include <string>
#include <vector>

class Shell {
public:
  enum class Action {
    Back,
    Home,
    Reload,
    Stop,
    SaveSite,
    FullScreen,
    Navigate,        // text: an address or words to search for
    TextEdited,      // text: all of it; key: what was typed, "Backspace" or "Delete"
    Submit,          // text: all of it
    KeyboardOpened,  // the address is being edited
    KeyboardClosed,  // by a person
    ListItemChosen,  // text: its number
    ToolbarHidden,   // text: "hidden" or "shown", as the person wants it from now on
    SetZoom,         // text: percent
    SetDesktopSite,  // text: "desktop" or "mobile"
    Find,            // text: the words to look for in the page, "" for no more
    FindNext,        // text: how many places further, "1" or "-1"
    PageAreaChanged, // page_top(), page_height() or covered_lines() gives something else now
  };

  std::function<void(Action action, const std::string &text, const std::string &key)> on_action;

  Shell();

  /* ---- the window ---- */

  // `banner_height` lines at the top belong to the head unit. `full_screen`: the app has the
  // whole screen already.
  void resize(int width, int height, int banner_height, bool full_screen);

  // In an open tile, a part of the window belongs to the head unit and room is short.
  bool has_banner() const { return banner_height_ > 0; }

  // The window's first line of the page.
  int page_top() const;
  // The lines that the page is laid out for.
  int page_height() const;
  // The lines of the page that nothing covers.
  int visible_page_lines() const;

  // The lines of the page's lower end that are out of sight: under the keyboard or a list, or
  // pushed out of the window by the toolbar of a site app.
  int covered_lines() const { return page_height() - visible_page_lines(); }

  // The toolbar of an app of one site can be hidden with a button, so that the site has the whole
  // screen and, while it loads, the gradient line on top. The engine keeps the choice.
  void set_toolbar_hidden(bool hidden);
  // Shows a hidden toolbar for a while. The engine calls it when a finger pulls the page down
  // beyond its beginning.
  void reveal_toolbar(unsigned now);

  // The page has been painted on these lines of the window: what lies on top has to follow.
  void page_was_painted(int from, int to);
  // Paints these lines of the page again, because something on top of them is gone.
  std::function<void(int from, int to)> restore_page_lines;

  /* ---- what is known of the page ---- */

  void set_page(const std::string &url, const std::string &title, bool can_go_back, bool saved);
  // This program stands for one site: shows its name in place of the address.
  void set_site_app(const std::string &name, const std::string &home_url);
  // 100: nothing is awaited.
  void set_progress(int percent);

  // What the menu shows.
  void set_menu(const MenuSheet::State &state) { menu_.set_state(state); }

  /* ---- find in page ---- */

  bool is_finding() const { return find_bar_.is_open(); }

  // `current` of `count` places is shown; 0 is the first one.
  void set_find_result(int current, int count) { find_bar_.set_result(current, count); }

  void close_find_bar();

  /* ---- keyboard, lists and menu: the "panel" at the window's lower end ---- */

  void open_keyboard(InputKind kind, const std::string &value, const std::string &hint);
  void open_list(const std::vector<std::string> &rows, int chosen);
  void close_panel();

  bool panel_open() const { return keyboard_.is_open() || list_.is_open() || menu_.is_open(); }

  // It is a list or the keyboard, and belongs to a field of the page.
  bool panel_is_for_page() const;

  bool keyboard_open() const { return keyboard_.is_open(); }

  void set_text(const std::string &text) { keyboard_.set_text(text); }

  /* ---- video ---- */

  // The callbacks are the engine's. Touches over the video go to it directly, because the engine
  // decides whether a finger scrolls the page or uses the buttons.
  VideoControls &video_controls() { return video_controls_; }

  void set_video(const VideoState &state);
  bool video_controls_contain(int x, int y) const;
  // Nothing but the video and its buttons is in the window.
  void set_video_fullscreen(bool on);
  // Paints what has changed of the video controls. They lie on the page and are painted after it.
  bool paint_video_controls(unsigned short *pixels, int stride, int *from, int *to);

  /* ---- input and painting ---- */

  // kind is one of TOUCH_... in abi/engine_api.h. Returns false if the touch is the page's.
  bool touch(int kind, int x, int y, unsigned now);

  // Here is a button that leads away from the page: back, home, reload or stop.
  bool leaves_page_at(int x, int y) const;

  // Repeats keys that are held down and hides the toolbar in time. Returns the milliseconds until
  // the next call is due.
  int tick(unsigned now);

  // Paints what has changed. Returns false if nothing has, else the lines *from..*to.
  bool paint(unsigned short *pixels, int stride, int *from, int *to);

  // For tests: the middle of a key.
  bool find_key(const std::string &label, int *x, int *y) const {
    return keyboard_.find_key(label, x, y);
  }

private:
  // Who has the finger until it is lifted.
  enum class Holder {
    None,
    HeadUnit,
    Toolbar,
    FindBar,
    Navigation,
    Keyboard,
    List,
    Menu,
    BesideMenu, // which only closes it
  };

  // The bar with the tabs belongs to the home page, if there is room for it.
  void choose_tab();

  int panel_top() const;
  bool hides_toolbar() const;
  bool toolbar_is_visible() const;
  bool progress_is_over_page() const;
  // Calls `change` and tells the engine if the page has another place after it.
  template <typename Change>
  void change_page_area(Change change);

  // In a small window, the keyboard needs the toolbar's room too.
  bool panel_covers_toolbar() const { return panel_open() && panel_top() < page_top(); }

  Holder holder_at(int x, int y) const;
  void press(int x, int y, unsigned now);
  void release(int x, unsigned now);
  void cancel_touch();
  void perform(Toolbar::Button button, unsigned now);
  void hide_or_keep_toolbar(unsigned now);
  void perform(FindBar::Button button);
  void perform(MenuSheet::Command command);
  void edit_address();
  void edit_words_to_find();
  void open_menu();
  void close_panel_for_good();
  void invalidate_all();

  int width_ = 0, height_ = 0, banner_height_ = 0;
  bool full_screen_ = false;
  bool video_fullscreen_ = false;
  bool toolbar_hidden_ = false;  // a person's choice
  unsigned hide_toolbar_at_ = 0; // while a hidden toolbar shows itself, otherwise 0
  bool progress_was_over_page_ = false;
  bool gap_stale_ = false; // between the banner and a panel that covers the toolbar
  Holder holder_ = Holder::None;

  Painter presenter_;
  Toolbar toolbar_;
  FindBar find_bar_;
  NavigationBar navigation_;
  Keyboard keyboard_;
  ListPicker list_;
  MenuSheet menu_;
  VideoControls video_controls_;
};
