/* SPDX-License-Identifier: MIT
 *
 * Puts the app's picture on the screen: the page, and a video behind the holes in it.
 *
 * It is drawn with OpenGL ES 2 on top of what Qt has just drawn, in Qt's own context. GUI thread
 * only.
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* Finds the OpenGL functions. Returns 0 if the unit does not have them; then nothing else here
 * may be called except screen_place and screen_refresh. */
int screen_load(void);

/* Where the tile is on the screen, in pixels from the top left. */
void screen_place(int x, int y, int width, int height);

/* Asks the app for what has changed. Returns 1 if the window has to be drawn again. */
int screen_refresh(void);

/* Draws. To be called from Qt's signal afterRendering. */
void screen_draw(void);

#ifdef __cplusplus
}
#endif
