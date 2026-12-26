// SPDX-License-Identifier: MIT
#include "engine/log.h"

#include <cstdarg>
#include <cstdio>

void log_line(const EngineHost &host, const char *format, ...) {
  char line[600];
  va_list arguments;
  va_start(arguments, format);
  vsnprintf(line, sizeof line, format, arguments);
  va_end(arguments);
  host.log(line);
}
