/* SPDX-License-Identifier: MIT
 *
 * How the last order about a site app is going. The worker thread that carries it out writes it
 * and the engine's thread shows it to the page that has given the order.
 */
#pragma once

typedef struct SiteAppProgress {
  volatile int state;   /* SITE_APP_IDLE... (abi/engine_api.h) */
  volatile int percent; /* of the present step */
  volatile int detail;  /* the number behind an error: of Windows CE or of the installer */
  volatile unsigned app_id;
} SiteAppProgress;

/* It lives in site_apps.c. */
extern SiteAppProgress site_app_progress;
