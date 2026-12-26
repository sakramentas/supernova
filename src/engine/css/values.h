// SPDX-License-Identifier: MIT
//
// Translates values of declarations into ones for litehtml: new color functions, window units such
// as dvh and env(), which it cannot read, and endless or huge numbers, which become just large.
#pragma once
#include <string>
#include <string_view>

#include "engine/css/theme.h"

// A quick test whether translate_value() would change anything in this text, which may be a value
// or a whole block of declarations. It may be true without need.
bool needs_translation(std::string_view text);

// True if the text has a color function that is translated.
bool has_new_color(std::string_view text);

std::string translate_value(std::string_view property, std::string_view value,
                            const ThemeValues &theme);
