// SPDX-License-Identifier: MIT
#include "desktop/site_app_installer.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

#include "abi/engine_api.h"
#include "desktop/app_files.h"
#include "desktop/basic_host.h"

using std::string;

enum {
  PACKING_MS = 700,
  INSTALLING_MS = 700,
  APP_ID = 240,
  MAX_APPS = 8,
  // Some number for the page to show: on the unit it comes from the installer.
  ERROR_DETAIL = 7,
};

struct SiteApp {
  string name;
  string url;
};

static const Settings *settings;

// The last order. command is 0 before the first one.
static struct {
  int command = 0;
  unsigned started_at = 0;
  SiteApp app;
} last_order;

void site_apps_start(const Settings &the_settings) {
  settings = &the_settings;
}

int site_app_command(int command, unsigned id, const char *name, const char *url,
                     const void *const *icons, const unsigned *icon_sizes) {
  fprintf(stderr, "site app command %d, id %u: %s, %s\n", command, id, name, url);
  if (command == SITE_APP_INSTALL || (command == SITE_APP_UPDATE && icon_sizes[0])) {
    last_order.app = {name, url};
    for (int i = 0; i < SITE_APP_ICONS; i++) {
      app_file_write("site-app-icon-" + std::to_string(i) + ".png", icons[i], icon_sizes[i]);
    }
  }
  last_order.command = command;
  last_order.started_at = desktop_ticks();
  return 1;
}

static int installation_state(unsigned ms) {
  if (!last_order.command) {
    return SITE_APP_IDLE;
  }
  if (ms < PACKING_MS) {
    return SITE_APP_PACKING;
  }
  if (ms < PACKING_MS + INSTALLING_MS) {
    return SITE_APP_INSTALLING;
  }
  return settings->install_result;
}

static string json_string(const string &text) {
  string json = "\"";
  for (char c : text) {
    if (c == '"' || c == '\\') {
      json += '\\';
    }
    json += (unsigned char)c < ' ' ? ' ' : c;
  }
  return json + "\"";
}

char *site_apps_json() {
  unsigned ms = desktop_ticks() - last_order.started_at;
  int state = installation_state(ms);
  bool removes = last_order.command == SITE_APP_REMOVE;
  bool installed = last_order.command && !removes && state == SITE_APP_DONE;
  SiteApp app = installed ? last_order.app : SiteApp{"Packagist", "https://packagist.org/"};

  string json = "{\"state\":" + std::to_string(state);
  json += ",\"percent\":" + std::to_string(std::min(ms / (PACKING_MS / 100), 100u));
  json += ",\"detail\":" + std::to_string(ERROR_DETAIL);
  json += ",\"id\":" + std::to_string(APP_ID);
  json += ",\"most\":" + std::to_string(MAX_APPS) + ",\"apps\":[";
  if (installed || settings->has_old_site_app) {
    json += "{\"id\":" + std::to_string(APP_ID) + ",\"name\":" + json_string(app.name);
    json += ",\"old\":" + string(settings->has_old_site_app ? "1" : "0");
    json += ",\"url\":" + json_string(app.url) + "}";
  }
  json += "]}";
  return strdup(json.c_str());
}
