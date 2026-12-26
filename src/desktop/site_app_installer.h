// SPDX-License-Identifier: MIT
//
// Plays the part of the head unit's app installer, so that the page that makes site apps can be
// tried on this computer. Nothing is installed: an order takes a moment, reports its progress and
// ends as the settings say. The real one is in src/host and is tested on the simulated unit.
#pragma once

#include "desktop/settings.h"

// To be called once, before the functions below. The settings have to stay where they are.
void site_apps_start(const Settings &settings);

// See EngineHost.site_app_command and site_apps_json. The icons go into the data folder.
int site_app_command(int command, unsigned id, const char *name, const char *url,
                     const void *const *icons, const unsigned *icon_sizes);
char *site_apps_json();
