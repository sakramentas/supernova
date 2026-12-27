/* SPDX-License-Identifier: MIT
 *
 * The picture of the page on its way from the engine's thread to the GUI thread. There is one
 * picture, and it belongs to one of the two at any time: the engine may draw only after the GUI
 * thread has taken the last one.
 */
#pragma once

#include "abi/engine_api.h"

/* ---- The engine's thread ---- */

int display_pending(void);

/* Lets the engine draw, if the last picture has been taken. Returns 0 if it has not. */
int display_draw(const EngineApi *engine);

/* ---- The GUI thread ---- */

/* Takes the picture and copies its new lines, *from to *to, into `pixels`, which has `lines` lines
 * of `stride` RGB565 pixels. *has_changed: there are such lines, or the video is at another place.
 * Returns 0 if there is no picture to take; if it returns 1, the engine may draw again. */
int display_take(unsigned short *pixels, unsigned stride, unsigned lines, int *from, int *to,
                 int *has_changed);

/* The place x, y, w, h of the video in the picture that was taken last. Returns 0 if it has
 * none. */
int display_video_place(int place[4]);
