// SPDX-License-Identifier: MIT
#include "media/http_headers.h"

#include <cstring>

char ascii_lower(char c) {
  return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
}

// The length of the name when the line begins with it and a colon, otherwise 0.
static size_t match_name(const char *line, const char *name) {
  size_t length = 0;
  while (name[length] && ascii_lower(line[length]) == name[length]) {
    length++;
  }
  return !name[length] && line[length] == ':' ? length : 0;
}

std::string header_value(const char *headers, const char *name) {
  const char *line = headers;
  while (line && *line) {
    if (size_t length = match_name(line, name)) {
      const char *value = line + length + 1;
      value += strspn(value, " ");
      return std::string(value, strcspn(value, "\r\n"));
    }
    const char *line_end = strchr(line, '\n');
    line = line_end ? line_end + 1 : nullptr;
  }
  return "";
}
