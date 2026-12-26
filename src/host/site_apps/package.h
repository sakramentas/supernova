/* SPDX-License-Identifier: MIT
 *
 * What a site app consists of: this very program once more, with another name, id, address and
 * other pictures.
 */
#pragma once

#include <ihu/ihu.h>

#include "abi/engine_api.h"
#include "host/site_apps/manifest.h"

/* What makes a site app different from the browser. */
typedef struct SiteApp {
  unsigned id;
  char name[SITE_APP_NAME_SIZE]; /* UTF-8 */
  char *url;
  BYTE *icons[SITE_APP_ICONS]; /* PNG, in the sizes of SITE_APP_ICON_SIZES */
  unsigned icon_sizes[SITE_APP_ICONS];
} SiteApp;

/* The files of an installed site app that hold its name and its address. */
#define SITE_APP_NAME_FILE "name.txt"
#define SITE_APP_URL_FILE "site.txt"

/* The files of an installed site app from which its pictures can be read again. */
extern const char *const SITE_APP_ICON_FILES[SITE_APP_ICONS];

/* Writes the package for the unit's installer. Returns 0 if that failed; then there is no file.
 * Takes seconds and reports to site_app_progress. */
int package_write(const SiteApp *app, const wchar_t *path);

/* Puts the files where the installer would put them, without it. Returns 0 if that failed; then
 * everything has been removed again. */
int package_write_to_folder(const SiteApp *app);
