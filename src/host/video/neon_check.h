/* SPDX-License-Identifier: MIT
 *
 * Whether the media player may use the processor's vector instructions (NEON).
 *
 * They need the registers d16 to d31, which the unit's own programs never touch. A system that does
 * not know of them would not save them when it switches from one thread to another, and threads
 * would spoil each other's values.
 */
#pragma once

/* Lets four threads fill the registers and look at them again, for up to a few seconds. Returns 1
 * if every thread always found its own values. */
int neon_registers_are_kept(void);
