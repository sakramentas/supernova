/* SPDX-License-Identifier: MIT
 *
 * The interface between the page engine and the program around it (the "host").
 *
 * Only integers and pointers cross this border, so the two sides may be built for different
 * systems: on the head unit the engine is a static Linux program and the host a Windows CE one
 * (docs/architecture/linux-on-ce.md). All calls in both directions happen on one thread, the
 * engine thread.
 *
 * Memory that crosses the border always comes from EngineHost.alloc and goes back through
 * EngineHost.release. Strings are UTF-8 and end with a zero byte.
 *
 * The order of the members is the binary interface: append, never reorder.
 */
#pragma once

#include "abi/media_api.h"

#ifdef __cplusplus
extern "C" {
#endif

/* What the engine needs from the host. */
typedef struct EngineHost {
  /* Returns zeroed memory, or 0 when there is none left. */
  void *(*alloc)(unsigned bytes);
  void (*release)(void *memory);
  void (*log)(const char *text);
  /* A millisecond clock with an arbitrary start. */
  unsigned (*ticks)(void);
  void (*utc)(long long *ms_since_1970);
  void (*random)(void *to, unsigned bytes);
  /* The program cannot go on. reason is one of ABORT_... This does not come back: the thread ends,
   * and the host may start the program anew. */
  void (*abort)(int reason);

  /* Files of the app or of its data folder. read_file returns 0 when there is no such file. */
  void *(*read_file)(const char *name, unsigned *size);
  int (*write_file)(const char *name, const void *data, unsigned size);

  /* Starts a request; EngineApi.fetch_done brings the answer. options: REQUEST_..., added up */
  void (*fetch)(int id, const char *method, const char *url, const char *headers, const void *body,
                unsigned size, int options);
  /* Asks for another page; EngineApi.load brings it with the same serial. options: REQUEST_...,
   * added up. post_body is the data of a submitted form, or 0. */
  void (*navigate)(const char *url, int serial, int options, const char *post_body);
  /* Asks the head unit for the full-screen place. */
  void (*request_full_screen)(void);

  /* Controls the media player. command 0 opens the URL, otherwise MEDIA_PLAY... or
   * VIDEO_SET_VOLUME... */
  void (*video_command)(int command, int value, const char *url, const char *headers, int serial);
  /* driving: 0 pictures may be shown, 1 the car moves and they may not, -1 the car does not say,
   * so a person has to confirm that it is parked (VIDEO_CONFIRM_PARKED). */
  void (*video_state)(MediaState *state, int *driving);

  /* Site apps: web sites with a tile of their own on the unit's home screen.
   * SITE_APP_INSTALL makes a new one from a name, an address and PNG icons in the sizes of
   * SITE_APP_ICON_SIZES. SITE_APP_REMOVE and SITE_APP_UPDATE work on the app with this id. An
   * update always keeps the address, and also the name and the icons if they are empty here.
   * Returns 0 while another order is being worked on. */
  int (*site_app_command)(int command, unsigned id, const char *name, const char *url,
                          const void *const *icons, const unsigned *icon_sizes);
  /* The progress of the last order and the installed site apps, as JSON. The caller releases it. */
  char *(*site_apps_json)(void);

  /* The cookies that scripts of this page may see, or 0. The caller releases the result.
   * set_cookie: stores one first, in the syntax of document.cookie. url 0: deletes all cookies
   * of all sites. */
  char *(*cookies)(const char *url, const char *set_cookie);

  /* Whether a finger has come down in the meantime, while the engine was working, and has been
   * waiting for at least WAITING_TOUCH_MS. EngineApi.touch brings it later as always. */
  int (*waiting_touch)(int *x, int *y);
} EngineHost;

/* What the engine offers to the host. */
typedef struct EngineApi {
  /* banner: so many lines at the top belong to the head unit, which takes the touches there.
   * Returns 1 when the engine is ready. */
  int (*start)(int width, int height, int banner, int full_screen);
  /* Shows a document. kind is one of LOAD_... */
  void (*load)(int serial, const char *url, const char *html, unsigned size, int kind);
  void (*resize)(int width, int height, int banner, int full_screen);
  /* The app has left the screen. */
  void (*hide)(void);
  /* kind is one of TOUCH_... */
  void (*touch)(int kind, int x, int y);
  /* Runs timers, scripts and layout. Returns the milliseconds until the next call is due. */
  int (*tick)(void);
  /* Paints the lines *from to *to, as RGB565. Returns 0 if nothing has changed. */
  int (*draw)(unsigned short *pixels, unsigned stride, int *from, int *to);
  void (*fetch_done)(int id, int status, const char *headers, const void *body, unsigned size);
  /* Unpacks gzip data. The caller releases the result. */
  void *(*gunzip)(const void *data, unsigned size, unsigned *unpacked_size);
  /* Milliseconds of the last script, HTML, layout and paint step, then nodes, script bytes... */
  void (*stats)(unsigned out[8]);
  /* Valid after draw(): the place x, y, w, h of the video, or 0 if there is none. The host shows
   * the video only where the page has the colour VIDEO_KEY_COLOR, so whatever the page draws on
   * top of the video stays visible. */
  int (*video_rect)(int rect[4]);
} EngineApi;

/* EngineHost.fetch and EngineHost.navigate, options */
enum {
  REQUEST_ALLOW_CACHED = 1, /* an answer that came earlier will do */
  REQUEST_DESKTOP_SITE = 2, /* the browser introduces itself as one on a computer */
};

/* EngineApi.load, kind */
enum {
  LOAD_PAGE = 0,
  LOAD_ERROR_PAGE = 1, /* the document only explains why the page did not come */
  LOAD_MEDIA = 2,      /* the address is a media file: the engine opens its player page */
};

/* EngineApi.touch, kind */
enum { TOUCH_UP = 0, TOUCH_DOWN = 1, TOUCH_MOVE = 2, TOUCH_CANCEL = 3 };

/* EngineHost.waiting_touch */
enum { WAITING_TOUCH_MS = 400 };

/* EngineHost.video_command, beyond the commands of media_api.h */
enum {
  VIDEO_SET_VOLUME = 7, /* 0..256 */
  VIDEO_CONFIRM_PARKED = 8,
};

/* RGB565 with one step of each colour. It looks black. */
enum { VIDEO_KEY_COLOR = 0x0821 };

/* EngineHost.site_app_command */
enum { SITE_APP_INSTALL = 1, SITE_APP_REMOVE, SITE_APP_UPDATE };

enum { SITE_APP_ICONS = 3 };

/* In the list of apps, minimised, and on the closed tile. */
#define SITE_APP_ICON_SIZES                                                                        \
  { 84, 80, 176 }

/* "state" in EngineHost.site_apps_json */
enum {
  SITE_APP_IDLE,
  SITE_APP_PACKING,
  SITE_APP_INSTALLING,
  SITE_APP_DONE,
  SITE_APP_AFTER_RESTART,      /* the files are in place; the unit finds them when it restarts */
  SITE_APP_ERROR_NO_SLOT = 10, /* all eight places are taken */
  SITE_APP_ERROR_DISK,         /* the package could not be written */
  SITE_APP_ERROR_NO_INSTALLER, /* this unit has no such function */
  SITE_APP_ERROR_REFUSED,      /* the unit's installer said no */
  SITE_APP_ERROR_ROLLED_BACK,  /* the installer began and undid it */
  SITE_APP_ERROR_BUSY,         /* another installation is running */
  SITE_APP_ERROR_NO_ANSWER,    /* the installer never came back */
};

const EngineApi *engine_init(const EngineHost *host);

#ifdef __cplusplus
}
#endif
