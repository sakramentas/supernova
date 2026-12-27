/* SPDX-License-Identifier: MIT
 *
 * The media player (src/media), a program of its own behind this one, and the thread in which it
 * runs. This part gives it orders and what it needs from outside, and makes its state and its
 * pictures available to the other threads. When a video may be seen is decided in video.h.
 *
 * As everywhere in the host there are no locks: every value is written by one thread only.
 *
 * If a video brings the player down, only the player's thread ends. The state says that the video
 * cannot be played, and the next PLAYER_OPEN starts the player anew.
 */
#pragma once

#include <ihu/ihu.h>

#include "abi/media_api.h"

/* ---- The engine's thread ---- */

enum { PLAYER_OPEN = 0 };

/* PLAYER_OPEN or one of MEDIA_PLAY... (abi/media_api.h). url, headers and serial count for
 * PLAYER_OPEN only. The first video starts the player's thread; orders before that are ignored. */
void player_order(int command, int value, const char *url, const char *headers, int serial);

/* ---- Any thread ---- */

/* Whether a video has ever been opened. */
int player_is_started(void);

/* The latest state. All zero as long as there is none. */
void player_state(MediaState *state);

/* Wakes the player's thread, because there is something new for it. */
void player_wake(void);

/* ---- The GUI thread ---- */

/* Whether pictures of a video are wanted, even while it waits for the network. */
int player_is_showing_video(void);

/* Nobody sees the pictures: the player need not make any. */
void player_set_visible(int is_visible);

/* The picture that is due, or 0 if there is none or nobody may see it. It stays valid until the
 * next call. */
const MediaFrame *player_frame(void);

/* The program is being closed in good order. */
void player_shutdown(void);

/* ---- The player's thread ---- */

/* Sleeps until player_wake is called, `ms` milliseconds at most. */
void player_sleep(DWORD ms);
