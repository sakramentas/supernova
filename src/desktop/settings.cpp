// SPDX-License-Identifier: MIT
#include "desktop/settings.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "abi/engine_api.h"

using std::string;

namespace {

struct Option {
  const char *name;
  const char *value; // what stands behind it, for the help text; 0: nothing
  const char *variable;
  const char *help;
  // Returns false when the value is wrong.
  bool (*apply)(const string &value, Settings *settings);
};

bool apply_data_folder(const string &value, Settings *settings) {
  settings->data_folder = value;
  return !value.empty();
}

bool apply_site_app(const string &value, Settings *settings) {
  size_t bar = value.find('|');
  if (bar == string::npos || bar == 0 || value.compare(bar + 1, 4, "http") != 0) {
    return false;
  }
  settings->site_name = value.substr(0, bar);
  settings->site_url = value.substr(bar + 1);
  return true;
}

bool apply_driving(const string &value, Settings *settings) {
  settings->driving = atoi(value.c_str());
  return true;
}

bool apply_open_tile(const string &, Settings *settings) {
  settings->open_tile = true;
  return true;
}

bool apply_install_result(const string &value, Settings *settings) {
  settings->install_result = atoi(value.c_str());
  return true;
}

bool apply_old_site_app(const string &, Settings *settings) {
  settings->has_old_site_app = true;
  return true;
}

bool apply_log_streams(const string &, Settings *settings) {
  settings->log_streams = true;
  return true;
}

} // namespace

static const Option OPTIONS[] = {
    {"--data", "FOLDER", "SUPERNOVA_DATA",
     "where pages store things; the default is desktop-data next to STAGE", apply_data_folder},
    {"--site-app", "'NAME|ADDRESS'", "SUPERNOVA_SITE_APP",
     "runs as the app of one site instead of the browser", apply_site_app},
    {"--driving", "STATE", "SUPERNOVA_DRIVING",
     "1: the car moves, videos show no picture; -1: the car does not say, a person\n"
     "has to confirm that it is parked; 0: it is parked (the default)",
     apply_driving},
    {"--open-tile", nullptr, "SUPERNOVA_OPEN_TILE",
     "begins as an open tile on the home screen instead of the full screen", apply_open_tile},
    {"--install-result", "STATE", "SUPERNOVA_INSTALL_RESULT",
     "how installing a site app ends: a number of SITE_APP_... in src/abi/engine_api.h",
     apply_install_result},
    {"--old-site-app", nullptr, "SUPERNOVA_OLD_SITE_APP",
     "as if a site app of an older version was installed", apply_old_site_app},
    {"--log-streams", nullptr, "SUPERNOVA_LOG_STREAMS",
     "writes every request of the media player to the log", apply_log_streams},
};

static const Option *find_option(const char *name) {
  for (const Option &option : OPTIONS) {
    if (strcmp(option.name, name) == 0) {
      return &option;
    }
  }
  return nullptr;
}

static bool apply(const Option &option, const char *source, const char *value, Settings *settings) {
  if (option.apply(value, settings)) {
    return true;
  }
  fprintf(stderr, "%s: expected %s, not \"%s\"\n", source, option.value, value);
  return false;
}

static bool read_environment(Settings *settings) {
  for (const Option &option : OPTIONS) {
    const char *value = getenv(option.variable);
    if (value && !apply(option, option.variable, value, settings)) {
      return false;
    }
  }
  return true;
}

int read_options(int argc, char **argv, Settings *settings) {
  settings->install_result = SITE_APP_DONE;
  if (!read_environment(settings)) {
    return -1;
  }
  int i = 1;
  while (i < argc && strncmp(argv[i], "--", 2) == 0) {
    const Option *option = find_option(argv[i]);
    if (!option) {
      fprintf(stderr, "no such option: %s\n", argv[i]);
      return -1;
    }
    if (option->value && i + 1 >= argc) {
      fprintf(stderr, "%s: expected %s\n", option->name, option->value);
      return -1;
    }
    const char *value = option->value ? argv[i + 1] : "";
    if (!apply(*option, option->name, value, settings)) {
      return -1;
    }
    i += option->value ? 2 : 1;
  }
  return i;
}

void print_options_help() {
  for (const Option &option : OPTIONS) {
    printf("  %s%s%s\n", option.name, option.value ? " " : "", option.value ? option.value : "");
    // Every line of the text gets the same margin.
    const char *line = option.help;
    while (line) {
      const char *line_end = strchr(line, '\n');
      int length = line_end ? (int)(line_end - line) : (int)strlen(line);
      printf("      %.*s\n", length, line);
      line = line_end ? line_end + 1 : nullptr;
    }
    printf("      variable: %s\n", option.variable);
  }
}
