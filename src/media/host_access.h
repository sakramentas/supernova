// SPDX-License-Identifier: MIT
//
// What every file of the player may use: the functions of the host, and the log.
#pragma once

#include "abi/media_api.h"

// The functions that the host gave to media_init(). They stay valid as long as the program runs.
extern const MediaHost *host;

// Writes one line to the host's log, like printf. A line ends after 400 characters.
void log_line(const char *format, ...) __attribute__((format(printf, 1, 2)));
