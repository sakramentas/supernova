/* SPDX-License-Identifier: MIT
 *
 * The manifest of a site app: ManifestFile.ini, in which the unit reads what an app is called and
 * which program it starts.
 */
#pragma once

#include <ihu/ihu.h>

enum { SITE_APP_NAME_SIZE = 64 };

typedef struct ManifestValues {
  unsigned id;
  const wchar_t *program; /* the name of the .exe */
  wchar_t name[SITE_APP_NAME_SIZE];
} ManifestValues;

/* Makes a new manifest from another one, which begins with a byte order mark and has `length`
 * UTF-16 units. Only the values that belong to one app are replaced. Everything else stays as it
 * is, because the browser's own manifest is known to work in the unit in which it runs. Returns the
 * text and its length in units; the caller releases it with ihu_free. Returns 0 if `own` is no
 * manifest or there is no memory. */
wchar_t *manifest_for_site_app(const wchar_t *own, unsigned length, const ManifestValues *values,
                               unsigned *new_length);
