/* SPDX-License-Identifier: MIT
 *
 * Where site apps and what belongs to them lie on the drives of the head unit.
 */
#pragma once

#include <ihu/ihu.h>

/* The PackageIDs that site apps may have. The browser touches nothing else, and of these only what
 * is free or was made by itself (installed.h). */
enum { FIRST_SITE_APP_ID = 0xF0, MAX_SITE_APPS = 8 };

/* Room for every path that these functions write, and for a file name behind it. */
enum { SITE_APP_PATH_SIZE = 340 };

/* A path in the folder of an app, such as \HDD3\Qt\0x000000F0 for an empty `rest`. */
void place_of_app(wchar_t *path, unsigned id, const wchar_t *rest);

/* The package on its way to the unit's installer: \HDD3\homebrew\Supernova\0x000000F0.zip. Makes
 * the folder. */
void place_of_package(wchar_t *path, unsigned id);

/* The folder in which the installer unpacks a package. */
void place_of_unpacking(wchar_t *path, unsigned id);

/* The two pictures of an app in the unit's list of apps. */
enum { LAUNCHER_ICONS = 2 };

void place_of_launcher_icon(wchar_t *path, unsigned id, int which);
