// SPDX-License-Identifier: MIT
//
// The bar above the page: back, home, the address, save, reload, the menu and full screen (or, in
// the app of one site, a button that hides the bar), with the gradient line below that also shows
// how far a page has come. Above it, in an open tile, lies
// the banner of the head unit, where the page's title is written.
#pragma once
#include "engine/ui/painter.h"
#include "engine/ui/rect.h"
#include <optional>
#include <string>
#include <vector>

class Toolbar {
public:
  enum class Button { Back, Home, Address, SaveSite, ReloadOrStop, Menu, FullScreen, HideOrKeep };

  // `top` is the first line below the head unit's banner.
  void layout(int width, int top, bool full_screen);
  // The program stands for one site: shows its name in place of the address.
  void set_site_app(const std::string &name, const std::string &home_url);
  void set_page(const std::string &url, const std::string &title, bool can_go_back, bool saved);

  // In an app of one site, the toolbar can be hidden. While it is hidden and shows itself only for
  // a moment, its button offers to keep it. `notice` takes the place of the site's name.
  void set_hidden(bool hidden, const std::string &notice);

  bool is_site_app() const { return !site_name_.empty(); }

  // The app has left its own site, for example to sign in somewhere.
  bool is_away_from_site() const;

  // 100: nothing is awaited.
  void set_progress(int percent);

  bool is_loading() const { return progress_ < 100; }

  const std::string &url() const { return url_; }

  // A finger comes down at x, y. The button acts when it is lifted.
  void press(int x, int y);
  // The button at this place, if there is one.
  std::optional<Button> button_at(int x, int y) const;
  std::optional<Button> release();
  void cancel();

  void invalidate();
  void paint(Painter &painter);
  // Paints the gradient line alone: below something else that has the toolbar's place, or on top
  // of the page's first lines.
  void paint_progress_only(Painter &painter);
  void paint_progress_over_page(Painter &painter);

  void invalidate_progress() { progress_stale_ = true; }

  void paint_title(Painter &painter);

private:
  struct Item {
    Button button;
    Rect rect;
    bool stale;
  };

  void add_items();
  void mark_pressed_stale();
  void paint_item(Painter &painter, const Item &item, bool pressed) const;
  void paint_address(Painter &painter, const Rect &rect, bool pressed) const;
  void paint_site_name(Painter &painter, const Rect &rect) const;
  void paint_button(Painter &painter, const Item &item, bool pressed) const;
  void paint_progress(Painter &painter, int y, float done) const;
  std::string shown_address() const;

  int width_ = 0, top_ = 0;
  bool full_screen_ = false;
  std::string site_name_, site_home_; // empty in the browser itself
  bool hidden_ = false;
  std::string notice_;
  std::string url_, title_;
  bool can_go_back_ = false, saved_ = false;
  int progress_ = 100;
  std::vector<Item> items_;
  int pressed_ = -1; // index in items_
  bool items_stale_ = true, title_stale_ = true, progress_stale_ = true;
};
