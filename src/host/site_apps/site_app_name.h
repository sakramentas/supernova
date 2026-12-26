/* SPDX-License-Identifier: MIT
 *
 * The names that people give to site apps.
 */
#pragma once

#include "host/site_apps/manifest.h"

/* Writes a name that the unit can show: 40 bytes of UTF-8 at most, without half a character at the
 * end, and nothing in it that would break the manifest. `name` may be 0. Returns the length. */
int site_app_clean_name(char to[SITE_APP_NAME_SIZE], const char *name);
