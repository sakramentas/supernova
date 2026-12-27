/* SPDX-License-Identifier: MIT
 *
 * The page engine (src/engine) and the thread in which it runs. The engine has a thread of its own
 * so that a slow page never makes the unit's user interface wait. It is the least important one of
 * all (HOST_PRIORITY_IDLE in host.h): a page gets the time that nobody else in the unit wants.
 * Touches and answers go in and pictures come out through queues and flags without locks
 * (util/queue.h says why).
 *
 * The engine may fail: a page may want more memory than there is, or meet a mistake in the engine.
 * Then only its thread ends. The program goes on and answers the unit, and the engine starts anew
 * on another thread, with a page that explains what has happened.
 */
#pragma once

/* ---- The GUI thread ---- */

/* The place on the screen that the app has, as EngineApi.resize wants it. */
typedef struct EnginePlace {
  int width;
  int height;
  int banner; /* lines at the top that belong to the head unit */
  int is_full_screen;
} EnginePlace;

/* Tells the engine its place. Starts the engine if it does not run. */
void engine_thread_set_place(EnginePlace place);

/* Whether the app is on the screen. When nobody looks, the engine works less. */
void engine_thread_set_visible(int is_visible);
int engine_thread_is_visible(void);

/* A touch, in coordinates of the app's place. kind is one of TOUCH_... (abi/engine_api.h). */
void engine_thread_touch(int kind, int x, int y);

/* Whether the engine has asked for the full-screen place since the last call. */
int engine_thread_wants_full_screen(void);

/* To be called again and again. Starts the engine anew when it has failed. Notes in trouble.log
 * when a page has kept the engine busy for very long, and closes the page if it also is hidden. */
void engine_thread_check(void);

/* ---- Any thread ---- */

/* Wakes the engine's thread, because there is something new for it. */
void engine_thread_wake(void);
