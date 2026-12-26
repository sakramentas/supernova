// SPDX-License-Identifier: MIT
//
// Colors that litehtml does not know, computed to plain rgb().
#pragma once
#include <string>
#include <string_view>

// Red, green and blue go from 0 to 255 and may lie outside: other color spaces are larger. Alpha
// goes from 0 to 1.
struct CssColor {
  double red, green, blue, alpha;
};

// "rgb(...)" or "rgba(...)".
std::string to_css(const CssColor &color);

// Computes `name`(`arguments`), where `name` is oklch, oklab, lch or lab. False if the arguments
// contain functions such as calc() or var(), or begin with "from".
bool parse_lab_color(std::string_view name, std::string_view arguments, CssColor &color);

// Computes color-mix(`arguments`). The mixing is done in sRGB, whatever the arguments ask for:
// that is near enough. `is_text_color`: the value is meant for the property "color".
bool mix_colors(std::string_view arguments, bool is_text_color, CssColor &color);
