/* SPDX-License-Identifier: MIT
 *
 * Makes the stack of a thread ready for the engine or the media player.
 */
#pragma once

/* Windows CE gives a thread its stack page by page, and only in order: whoever touches a page
 * before the ones above it have been touched, crashes. The engine and the player were built for
 * Linux, where that is allowed, so their functions may jump over a page. Their threads therefore
 * call this first, with nearly all of the stack that they were started with. */
void stack_grow(unsigned bytes);
