/* SPDX-License-Identifier: MIT
 *
 * Tells the scripts of the page that it has been scrolled, by whom ever: a finger, a script or
 * "find in page". They hear of it when the page has come to rest, since what they do then may take
 * longer than the finger would like to wait.
 */
#pragma once

#include "engine/script/script_context.h"
#include "engine/view.h"

class ScrollNotice {
public:
  ScrollNotice(ScriptContext &script, View &view) : script_(script), view_(view) {}

  /* That a new page begins at its top is no news for it. */
  void page_replaced() { told_ = seen_ = view_.times_scrolled; }

  /* Returns after how many milliseconds it wants to be called again. */
  int tick(unsigned now);

private:
  ScriptContext &script_;
  View &view_;

  /* Values of View::times_scrolled */
  unsigned told_ = 0;
  unsigned seen_ = 0;
  unsigned seen_at_ = 0; /* host ticks */
};
