// SPDX-License-Identifier: MIT
#include "media/host_access.h"

#include <cstdarg>
#include <cstdio>

const MediaHost *host;

void log_line(const char *format, ...) {
  char text[400];
  va_list arguments;
  va_start(arguments, format);
  vsnprintf(text, sizeof text, format, arguments);
  va_end(arguments);
  host->log(text);
}
