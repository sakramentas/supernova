// SPDX-License-Identifier: MIT
//
// Properties that older ones can say, too: the logical sides, such as margin-inline, and
// shorthands, such as place-items. litehtml knows a part of the logical sides itself.
#pragma once
#include <string>
#include <string_view>

// A quick test whether append_declaration() would replace any property in this block of
// declarations. It may be true without need.
bool has_new_property(std::string_view declarations);

// Appends "property:value;" to `css`, or several such declarations that mean the same.
void append_declaration(std::string &css, std::string_view property, std::string_view value);
