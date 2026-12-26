/* SPDX-License-Identifier: MIT
 *
 * Which site apps the unit has, as the files in their folders tell.
 */
#pragma once

#include <ihu/ihu.h>

/* The version in the manifest of an app. 0: there is no such app. */
unsigned installed_version(unsigned id);

/* A small text file of an app without the white space at its end, or 0. The caller releases it with
 * ihu_free. */
char *installed_text(unsigned id, const wchar_t *file);

/* The first line of this file in the package says that the browser has made the app. */
#define ORIGIN_FILE "origin.txt"
extern const char ORIGIN_TEXT[];

/* Whether the id is that of a site app, and the browser has made it. Nothing else may be updated or
 * removed. */
int installed_is_site_app(unsigned id);

/* An id that no app has, or 0 if all are taken. */
unsigned installed_free_id(void);
