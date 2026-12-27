/* SPDX-License-Identifier: MIT
 *
 * The border between the two halves of the host.
 *
 * Below it is the platform: everything that talks to Windows CE, Qt, OpenGL ES and the head
 * unit's HMI (main.cpp, window/, system/, screen/, net/, audio/, car/, crt/). Above it is the app
 * that runs the engine and the player and fetches what they ask for. The platform calls app_...
 * and video_..., the app calls host_....
 *
 * "GUI thread" is the thread that runs Qt's event loop. It also draws, and it is the only one
 * that may call Qt, OpenGL and the HMI.
 */
#pragma once

#include <ihu/ihu.h>

/* The unit's screen, in pixels. A tile is a part of it. */
enum { SCREEN_W = 768, SCREEN_H = 1024 };

/* Thread priorities of Windows CE: 0 is the most important, 7 the least. CE always runs the most
 * important thread that has something to do; the others get nothing until it waits.
 *
 * That goes for the unit's own programs too. Qt loads the pictures of the unit's home screen on a
 * thread with HOST_PRIORITY_LOWEST. A busy thread of ours that is more important than that keeps
 * the home screen black, even while our app is hidden. So whatever may work for long must not be
 * above HOST_PRIORITY_LOWEST, and the pages, which may never stop, are at HOST_PRIORITY_IDLE. */
enum {
  HOST_PRIORITY_ABOVE_NORMAL = 2,
  HOST_PRIORITY_NORMAL = 3,
  HOST_PRIORITY_LOWEST = 5,
  HOST_PRIORITY_IDLE = 7,
};

struct MediaFrame;

#ifdef __cplusplus
extern "C" {
#endif

/* ---- the platform, for the app. Any thread may call these unless noted ---- */

/* Files in the app's data folder, which updates of the app keep.
 * host_write_data replaces the file and returns 1 if all of it was written.
 * host_read_data reads at most `size` bytes and returns the size of the whole file, or -1 if it
 * cannot be read. With size 0 it only asks for the size. */
int host_write_data(const wchar_t *name, const void *bytes, unsigned size);
int host_read_data(const wchar_t *name, void *bytes, unsigned size);

/* The folder that the program was started from, with a \ at the end. An update replaces it. */
const wchar_t *host_program_dir(void);

/* The number under which the unit knows this app, taken from the name of its folder: the same
 * program serves many apps. 0 if the folder has no such name. */
unsigned host_package_id(void);

/* Ends the program at once, whatever is stuck. Never while the tile is open or about to change: the
 * unit goes on talking to a program that is gone, and its screen stays black until the car has
 * slept (docs/architecture/head-unit.md). */
void host_end_now(void);

/* Asks the HMI to make the tile full screen. If it agrees, app_resize follows. GUI thread only. */
void host_request_full_screen(void);

/* Starts a thread. Returns 0 if the system refuses. Without a priority it gets
 * HOST_PRIORITY_LOWEST, and without a stack size 256 KB. */
int host_thread_start(DWORD (*work)(void *), void *arg);
int host_thread_start_with_stack(DWORD (*work)(void *), void *arg, unsigned stack);
int host_thread_start_with_priority(DWORD (*work)(void *), void *arg, unsigned stack, int priority);

/* Ends the calling thread. */
__attribute__((noreturn)) void host_thread_end(void);

/* ---- the app, for the platform. GUI thread only ---- */

/* The name of the app, for the closed tile. */
const wchar_t *app_name(void);

/* Called once, after Qt is up and before the first app_resize. */
void app_start(void);

/* The tile has been opened or has changed its place. x, y, w, h is where it is on the screen. The
 * head unit draws over the first `banner` lines and takes the touches there. */
void app_resize(int x, int y, unsigned w, unsigned h, int full_screen, int banner);

/* kind is one of TOUCH_... in abi/engine_api.h; x and y count from the corner of the tile. */
void app_touch(int kind, int x, int y);

/* Called about 50 times a second: app_poll always, app_tick only while the tile is visible.
 * unit_is_busy: the unit is changing its screen. Nothing that can wait should ask it for something
 * now. */
void app_poll(int unit_is_busy);
void app_tick(void);
/* The engine has committed a frame that Qt can take now. */
int app_frame_pending(void);

/* The tile has left the screen. */
void app_hide(void);

/* Copies the lines that have changed into `pixels` (RGB565, `stride` pixels per line) and says
 * which: *from up to, but not including, *to. Returns 0 if there is nothing new to show. It may
 * return 1 with no lines at all when only the place of the video has changed. */
int app_draw(unsigned short *pixels, unsigned stride, unsigned lines, int *from, int *to);

/* The picture of the video that is due, or 0 if none is to be seen. place gets x, y, w, h in the
 * tile. The picture stays valid until the next call. */
const struct MediaFrame *app_video_frame(int place[4]);

/* 1 while a video plays: the platform then looks for a new picture twice as often. */
int video_is_open(void);

/* The program ends in good order: stops the sound and the messages from the car. */
void video_shutdown(void);

#ifdef __cplusplus
}
#endif
