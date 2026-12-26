/* SPDX-License-Identifier: MIT
 *
 * Draws the icons for a new site app: the site's own image on a tile with round corners, or a
 * letter if the site has no usable image.
 */
#pragma once

#include <cstdint>
#include <string>

#include "abi/engine_api.h"

struct SiteAppIconSource {
  /* A PNG, JPEG, SVG... file. nullptr, or something that cannot be read: the letter is drawn. */
  const void *image;
  unsigned image_size;
  const char *letter;
  /* 0xRRGGBB. The colour of the tile behind the letter. */
  uint32_t color;
};

struct SiteAppIcons {
  /* PNG files in the sizes of SITE_APP_ICON_SIZES. */
  std::string png[SITE_APP_ICONS];
  /* The longer side of the site's image in pixels, or 0 if there was none. */
  int image_side = 0;
};

/* The icon for the closed tile, which is large enough to judge how all of them look. */
enum { SITE_APP_PREVIEW_ICON = 2 };

/* only_preview: the other sizes stay empty, and the tile has no margin. */
SiteAppIcons draw_site_app_icons(const SiteAppIconSource &source, bool only_preview);
