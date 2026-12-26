/* SPDX-License-Identifier: MIT
 *
 * Site apps: web sites with a tile of their own on the unit's home screen. The browser packs
 * itself once more, with another name, id, address and other pictures (package.h), and asks the
 * unit to install that (installer.h). If the unit does not take it, the files of a new app are put
 * in their place without help, and the unit finds the app when it starts the next time. The Store
 * does it in the same way.
 *
 * Only the engine's thread calls these functions; a thread of its own does the work. They are
 * EngineHost.site_app_command and EngineHost.site_apps_json (abi/engine_api.h).
 */
#pragma once

int site_apps_command(int command, unsigned id, const char *name, const char *url,
                      const void *const *icons, const unsigned *icon_sizes);

/* For example {"state":3,"percent":60,"detail":0,"id":240,"most":8,"apps":[{"id":240,"name":"News",
 * "old":0,"url":"https://news.example/"}]}. state, percent, detail and id are about the last order,
 * most is the number of places for site apps, and old means that the browser is newer than the app
 * and can update it. */
char *site_apps_json(void);
