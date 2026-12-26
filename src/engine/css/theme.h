// SPDX-License-Identifier: MIT
//
// The custom properties of a style sheet whose value is known before it is applied to a page.
//
// litehtml resolves var() by itself, but only after this translation. A color-mix() has to be
// computed here, and its colors nearly always stand in custom properties.
#pragma once
#include <string>
#include <string_view>
#include <unordered_map>

class ThemeValues {
public:
  // Finds the custom properties that `:root` sets for every page and that have the same value
  // wherever the sheet sets them. A color that another class or a dark theme changes is not among
  // them. The text has to live as long as this object; it must not contain comments.
  void collect(std::string_view css);

  // Writes the values out in place of every var() that is known.
  void expand(std::string &value) const;

private:
  std::unordered_map<std::string_view, std::string_view> values_; // by name, with the "--"
};
