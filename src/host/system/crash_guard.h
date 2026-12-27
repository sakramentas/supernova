/* SPDX-License-Identifier: MIT
 *
 * Keeps an app that fails from taking the unit down at every start.
 *
 * By itself the unit starts only what a manifest names as a service, and ours names none. But the
 * function "Start with car" of the Homebrew store can open any app after each start of the unit.
 * If such an app brought the unit down, it would do so after every start.
 *
 * So every start within five minutes of the unit's own start is counted in data\starts. The count
 * is deleted when the app has run for half a minute, or was closed in good order. After three
 * starts that did not get that far, the app does nothing during those five minutes: no Qt, no HMI,
 * no drawing. A later start is a person who tries again, and the app starts as always.
 *
 * crash_guard_holds and crash_guard_wait are for the start of the program, the others for any
 * thread.
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

enum { CRASH_GUARD_TRIES = 3 };

/* Counts this start. Returns 1 if it is one too many and the app must stay away. Call it after
 * files_init and before anything that could fail. */
int crash_guard_holds(void);

/* This start was no failure: deletes the count. */
void crash_guard_clear(void);

/* Calls crash_guard_clear once the app has run for long enough. To be called about once a
 * second. */
void crash_guard_poll(void);

/* Returns when the unit has run for five minutes. */
void crash_guard_wait(void);

#ifdef __cplusplus
}
#endif
