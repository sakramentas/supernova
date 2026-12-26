/* SPDX-License-Identifier: MIT
 *
 * The pictures of a video. They are seen through the page: the engine paints the place of the
 * video in the colour VIDEO_KEY_COLOR (abi/engine_api.h), and the graphics processor replaces that
 * colour with the video. So buttons and texts of the page can lie on top of it.
 *
 * GUI thread only. The functions that draw need Qt's OpenGL context.
 */
#pragma once

#include "abi/media_api.h"

/* Tells which picture is due, 0 for none, and the place of the video in the tile: x, y, w, h.
 * Returns 1 if it is not the same as the last time. The picture must stay valid until the next
 * call. */
int video_layer_update(const MediaFrame *frame, const int place[4]);

/* Gets everything ready to draw page and video in one go: uploads the picture if it is new, and
 * selects the program and its textures. The caller binds the page to texture unit 0 and draws.
 *
 * Returns 0 if there is no video to show; then nothing has been changed. After 1 the caller has to
 * call video_layer_end. Both leave texture unit 0 active. */
int video_layer_begin(void);
void video_layer_end(void);
