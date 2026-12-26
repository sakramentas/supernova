// SPDX-License-Identifier: MIT
//
// Translates modern CSS into the CSS that litehtml understands: nested rules, @container, new
// colors, logical sides... docs/architecture/css-support.md lists what is translated and how.
//
// What litehtml knows already is copied without a closer look. Web sites have sheets of hundreds
// of kilobytes, and the head unit is slow.
#pragma once
#include <cstddef>
#include <string>

// `css` is a whole style sheet or "selector{declarations}". The runtime calls this once for every
// sheet, and for a style="..." in which it sees something new.
std::string modern(const char *css, size_t size);
