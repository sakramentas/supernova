// SPDX-License-Identifier: MIT
//
// The options of the desktop program. Each can be given on the command line or, for scripts, as
// an environment variable.
#pragma once

#include <string>

struct Settings {
  // The files that an installed app finds next to it: fonts, the runtime, pages. build/stage.
  std::string stage_folder;
  // What pages store, and what the program remembers.
  std::string data_folder;

  // The app of one site: its name and its address, or "" for the browser itself.
  std::string site_name;
  std::string site_url;

  // What the car says: 0 it is parked, 1 it moves, -1 nothing, so that a person has to confirm
  // that it is parked.
  int driving = 0;
  // Begins as an open tile instead of the full screen.
  bool open_tile = false;
  // How the installation of a site app ends: SITE_APP_DONE or another state of engine_api.h.
  int install_result;
  // As if a site app from an older version of this program was installed.
  bool has_old_site_app = false;
  // Writes every request of the media player to the log.
  bool log_streams = false;
};

// Reads the options at the beginning of the command line into *settings. Returns the index of the
// first argument that is no option, or -1 after a message about a wrong one.
int read_options(int argc, char **argv, Settings *settings);

// The part of the help text about the options.
void print_options_help();
