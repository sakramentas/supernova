// SPDX-License-Identifier: MIT
//
// The menu of the open page, at the lower end of the window: zoom, view, find in page and, in the
// browser, making an app of the site.
#pragma once
#include "engine/ui/painter.h"
#include "engine/ui/rect.h"
#include <optional>
#include <string>
#include <vector>

class MenuSheet {
public:
  struct State {
    int zoom = 100; // percent
    bool is_desktop_site = false;
    // One of our own pages has no other view and cannot become an app.
    bool is_web_site = false;
  };

  enum class Command { ZoomOut, ZoomIn, ResetZoom, MobileSite, DesktopSite, FindInPage, SaveSite };

  void set_state(const State &state);

  const State &state() const { return state_; }

  // A site app cannot be made of a site app.
  void set_site_app() { is_site_app_ = true; }

  void open(int width, int bottom);
  void layout(int width, int bottom);
  void close();

  bool is_open() const { return open_; }

  int top() const { return top_; }

  void press(int x, int y);
  std::optional<Command> release();
  void cancel();

  void invalidate() { stale_ = true; }

  void paint(Painter &painter);

private:
  // Something to press. It lies in one of the rows.
  struct Item {
    Command command;
    Rect rect;
  };

  enum class Row { Zoom, View, Find, SaveSite };

  void add_items(Row row, int top);
  bool is_enabled(Command command) const;
  void paint_row(Painter &painter, Row row, int top) const;
  void paint_label(Painter &painter, Icon icon, const char *text, float middle) const;
  void paint_item(Painter &painter, const Item &item, bool pressed) const;
  void paint_button(Painter &painter, const Item &item, const std::string &text, bool chosen,
                    bool pressed) const;

  State state_;
  bool is_site_app_ = false;
  bool open_ = false, stale_ = false;
  int width_ = 0, top_ = 0;
  std::vector<Row> rows_;
  std::vector<Item> items_;
  int pressed_ = -1; // index in items_
};

// The next step from this zoom: larger if `direction` is positive, otherwise smaller. The same
// number if there is none.
int next_zoom(int percent, int direction);
