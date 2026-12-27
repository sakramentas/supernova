/* SPDX-License-Identifier: MIT
 *
 * Notices when the GUI thread does not answer any more.
 *
 * When a tile opens, closes or moves, the HMI asks the app and waits for its answer. An app that
 * never answers leaves the middle of the unit's screen black. A program that is gone does the same,
 * as we have seen in a car, and it can never answer again. So as long as the tile is open the
 * program stays, whatever happens: most calls that take long do come back. A note in the log says
 * where it hung. Only a program that nobody sees and that has been silent for very long is ended.
 */
#pragma once

#include <ihu/ihu.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The GUI thread, once, when its event loop is about to run. */
void watchdog_start(void);

/* The GUI thread, all the time: it is alive. */
void watchdog_beat(void);

/* The GUI thread: whether the tile is on the screen or about to be moved. At first it is. */
void watchdog_set_on_screen(int is_on_screen);

/* The GUI thread: what it is about to ask of the unit, a text that stays; 0 when it is back. If it
 * never comes back, this is in the note about the trouble. Returns the step before. */
const wchar_t *watchdog_step(const wchar_t *step);

#ifdef __cplusplus
}

/* The step lasts as long as this object. */
class WatchedStep {
public:
  explicit WatchedStep(const wchar_t *step) : before_(watchdog_step(step)) {}

  ~WatchedStep() { watchdog_step(before_); }

  WatchedStep(const WatchedStep &) = delete;
  WatchedStep &operator=(const WatchedStep &) = delete;

private:
  const wchar_t *before_;
};
#endif
