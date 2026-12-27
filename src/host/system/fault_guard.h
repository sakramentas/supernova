/* SPDX-License-Identifier: MIT
 *
 * Threads that may fail without taking the whole program with them.
 *
 * When code does something that the processor refuses, such as reading from an address where there
 * is no memory, Windows CE ends the program. For the page engine and the media player that would be
 * too much: they work with whatever the internet brings, and while our tile is open, the unit must
 * never lose its program (docs/architecture/head-unit.md, "When the engine fails"). So their
 * threads ask to be caught.
 */
#pragma once

#include <ihu/ihu.h>

/* What runs after a fault, on the same thread, instead of the code that failed. It must not return.
 * code is one of Windows, such as 0xC0000005 for a wrong address; at is the address of the
 * instruction that failed. */
typedef void (*FaultHandler)(DWORD code, DWORD at);

/* Protects the calling thread, which was started with a stack of so many bytes. Only faults in our
 * own program are caught, not those inside of the unit's libraries. Without the function of the
 * unit that is needed for this nothing is protected, and the log says so. */
void fault_guard_protect(unsigned stack_size, FaultHandler caught);

/* The calling thread is about to end. */
void fault_guard_leave(void);
