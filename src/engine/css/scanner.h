// SPDX-License-Identifier: MIT
//
// Walking through CSS text without mistaking what stands in strings, brackets and url(...) for
// syntax. These functions are the ground on which the translation of modern CSS stands
// (engine/css_compat.h). They never copy, except where a std::string is returned.
#pragma once
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

inline bool is_css_space(char c) {
  return c == ' ' || c == '\n' || c == '\t' || c == '\r' || c == '\f';
}

// The characters of names, including all beyond ASCII.
inline bool is_name_char(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' ||
         c == '_' || (c & 0x80);
}

inline bool contains(std::string_view text, std::string_view part) {
  return text.find(part) != std::string_view::npos;
}

inline bool starts_with(std::string_view text, std::string_view start) {
  return text.substr(0, start.size()) == start;
}

// Without the white space at both ends.
std::string_view trim(std::string_view text);

// The position behind the character at `i`, or behind the whole of it if it begins an escaped
// character, a string or url(...).
size_t skip_character(std::string_view text, size_t i);

// The position of the bracket that closes the one at `i`, or the end of the text.
size_t find_closing(std::string_view text, size_t i);

// The position of `part` at or behind `from`, or npos. Strings and url(...) are not searched.
// `from` itself must not be within one.
size_t find_outside_strings(std::string_view text, std::string_view part, size_t from);

// The parts between separators that do not stand in brackets. A space as the separator stands for
// any white space, and then empty parts are left out.
std::vector<std::string_view> split(std::string_view text, char separator);

// Puts a space in the place of every comment.
std::string strip_comments(std::string_view css);
