// SPDX-License-Identifier: MIT
//
// Reading the header lines of an HTTP answer.
#pragma once

#include <string>

// The value of a header, or "" when the answer does not have it. headers: the status line and the
// header lines, as they came. name: in lower case.
std::string header_value(const char *headers, const char *name);

// A letter of ASCII in lower case; everything else stays as it is.
char ascii_lower(char c);
