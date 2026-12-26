/* SPDX-License-Identifier: MIT
 *
 * Videos on the head unit: the engine's orders to the media player, and whether the pictures may
 * be seen. They may while the browser is on the screen and the car does not drive. If the car does
 * not say whether it drives, a person has to confirm that it is parked.
 *
 * player.h runs the player itself, video_stream.h brings its bytes and src/host/audio.h plays its
 * sound.
 */
#pragma once

#include "abi/media_api.h"

/* ---- The engine's thread: EngineHost.video_command and .video_state (abi/engine_api.h) ---- */

void video_command(int command, int value, const char *url, const char *headers, int serial);
void video_state(MediaState *state, int *driving);

/* ---- The GUI thread ---- */

/* Must be called again and again. is_shown: the browser is on the screen. */
void video_poll(int is_shown);

/* The picture that is due, or 0 if there is none or it may not be seen. It stays valid until the
 * next call. */
const MediaFrame *video_frame(void);

/* Whether a video with pictures plays, so that the screen has to be drawn more often. Any thread.
 */
int video_is_open(void);

/* The program is being closed in good order. */
void video_shutdown(void);
