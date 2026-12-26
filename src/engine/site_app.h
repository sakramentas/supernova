/* SPDX-License-Identifier: MIT
 *
 * Site apps: web sites with a tile of their own on the head unit's home screen. Each one is a copy
 * of this program, whose folder also holds the address (site.txt), the name (name.txt) and the icon
 * (tile.png) of the site. This is how such a copy finds out what it stands for. New ones are made
 * by the host (EngineHost.site_app_command) with icons from site_app_icons.h.
 */
#pragma once

#include <string>

#include "abi/engine_api.h"

class View;

struct SiteApp {
  /* The page to open at the start; "" in the browser itself. */
  std::string home_url;
  /* "" in the browser itself, and in a copy that only opens one of our own pages. */
  std::string name;
  /* A person has chosen to hide the toolbar, so that the site has the whole screen. */
  bool hides_toolbar = false;
};

SiteApp read_site_app(const EngineHost &host);

/* Keeps the choice for the next start. choice: "hidden" or "shown" */
void save_toolbar_choice(const EngineHost &host, const std::string &choice);

/* Shows the icon and the name of the site until its first page comes. */
void show_splash(const EngineHost &host, View &view, const std::string &name);
