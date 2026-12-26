// SPDX-License-Identifier: MIT
//
// The files of the app, as on the head unit: what was stored lies in the data folder, everything
// else came with the program and lies in the stage folder. The data folder is looked into first.
#pragma once

#include <string>

#include "desktop/settings.h"

// To be called once, before the functions below. The settings have to stay where they are.
void app_files_start(const Settings &settings);

// Returns false when there is no such file. Names may contain folders.
bool app_file_read(const std::string &name, std::string *content);

// Writes into the data folder, which is made when it is needed. Returns false when it fails.
bool app_file_write(const std::string &name, const void *data, size_t size);

// The name of the file behind an address of the app itself, app://local/PATH?QUERY#FRAGMENT, or ""
// for another address.
std::string app_file_of_url(const std::string &url);
