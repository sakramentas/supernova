// SPDX-License-Identifier: MIT
//
// The bar at the lower end of the home page with its four tabs. The page itself could draw it,
// but something that stays in place while the page scrolls would make the engine paint every
// line anew. Drawn here, it costs nothing.
#pragma once
#include "engine/internal_pages.h"
#include "engine/ui/painter.h"
#include "engine/ui/rect.h"

class NavigationBar {
public:
  // `bottom` is the line below the bar.
  void layout(int width, int bottom);
  // HomeTab::None hides the bar.
  void set_active(HomeTab tab);

  bool is_visible() const { return active_ != HomeTab::None; }

  int height() const;

  bool contains(int y) const { return is_visible() && y >= bottom_ - height() && y < bottom_; }

  // A finger comes down. The tab opens when it is lifted.
  void press(int x);
  // Returns HomeTab::None if there was nothing under the finger.
  HomeTab release();
  void cancel();

  void invalidate() { stale_ = true; }

  void paint(Painter &painter);

private:
  Rect tab_rect(int index) const;
  void paint_tab(Painter &painter, int index) const;

  int width_ = 0, bottom_ = 0;
  HomeTab active_ = HomeTab::None, pressed_ = HomeTab::None;
  bool stale_ = true;
};
