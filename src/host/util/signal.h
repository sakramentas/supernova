/* SPDX-License-Identifier: MIT
 *
 * Lets a thread sleep until its next work is due or until another thread wakes it.
 */
#pragma once

#include <ihu/ihu.h>

typedef struct Signal {
  HANDLE event; /* 0 before signal_init, or when the unit has no events */
} Signal;

/* Call it once, before the first thread that waits is started. */
void signal_init(Signal *signal);

/* Any thread. Wakes the waiting thread, or lets its next signal_wait return at once. */
void signal_raise(Signal *signal);

/* Returns after signal_raise or after `ms` milliseconds. Without an event it returns after 15 ms
 * at most, so that the caller looks for new work by itself. */
void signal_wait(Signal *signal, DWORD ms);
