/* SPDX-License-Identifier: MIT
 *
 * Ends the program when its GUI thread does not answer any more.
 *
 * When a tile opens, closes or moves, the HMI asks the app and waits for its answer. An app that
 * never answers leaves the middle of the unit's screen black, and only a restart of the car helps.
 * So a program that hangs must go: that ends the waiting, and the app can be opened again.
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
