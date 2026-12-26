// SPDX-License-Identifier: MIT
#include "engine/css/values.h"

#include "engine/css/color.h"
#include "engine/css/scanner.h"

using std::string;
using std::string_view;

static const string_view OKLCH = "oklch(";
static const string_view OKLAB = "oklab(";
static const string_view LCH = "lch(";
static const string_view LAB = "lab(";
static const string_view COLOR_MIX = "color-mix(";
static const string_view LIGHT_DARK = "light-dark(";
static const string_view COLOR_FUNCTIONS[] = {OKLCH, OKLAB, LCH, LAB, COLOR_MIX, LIGHT_DARK};

static const string_view ENV = "env(";
static const string_view INFINITY_WORD = "infinity";

// Some tools write infinity as the largest number that fits: 3.40282e38px.
static const string_view HUGE_EXPONENTS[] = {"e38", "e+38"};

// What stands for infinity: mostly the radius of a pill, so it only has to be larger than any box.
static const string_view VERY_LARGE = "9999";

bool has_new_color(string_view text) {
  for (string_view function : COLOR_FUNCTIONS) {
    if (contains(text, function)) {
      return true;
    }
  }
  return false;
}

static bool is_digit(char c) {
  return c >= '0' && c <= '9';
}

// True if the "v" at this position belongs to a unit such as dvh, svw or lvh behind a number.
static bool is_new_window_unit(string_view text, size_t v) {
  if (v < 2 || v + 1 >= text.size()) {
    return false;
  }
  const char kind = text[v - 1];
  const char axis = text[v + 1];
  const bool ends_here = v + 2 == text.size() || !is_name_char(text[v + 2]);
  return (kind == 'd' || kind == 's' || kind == 'l') && (axis == 'h' || axis == 'w') &&
         is_digit(text[v - 2]) && ends_here;
}

static bool has_new_window_unit(string_view text) {
  for (size_t v = text.find('v'); v != string_view::npos; v = text.find('v', v + 1)) {
    if (is_new_window_unit(text, v)) {
      return true;
    }
  }
  return false;
}

static bool has_huge_exponent(string_view text) {
  for (string_view exponent : HUGE_EXPONENTS) {
    if (contains(text, exponent)) {
      return true;
    }
  }
  return false;
}

bool needs_translation(string_view text) {
  return has_new_color(text) || has_new_window_unit(text) || contains(text, ENV) ||
         contains(text, INFINITY_WORD) || has_huge_exponent(text);
}

// ---- colors ----

// Finds the last call of a color function, which has no other one within it.
static size_t find_innermost_color(string_view text, string_view &function) {
  size_t innermost = string_view::npos;
  for (string_view candidate : COLOR_FUNCTIONS) {
    size_t at = text.rfind(candidate);
    while (at != string_view::npos && at > 0 && is_name_char(text[at - 1])) {
      at = text.rfind(candidate, at - 1); // only the end of a longer name, as in "oklab("
    }
    if (at != string_view::npos && (innermost == string_view::npos || at > innermost)) {
      innermost = at;
      function = candidate;
    }
  }
  return innermost;
}

// Returns the color in the words of litehtml, or nothing if it cannot be computed.
static string compute_color(string_view function, string_view arguments, bool is_text_color) {
  if (function == LIGHT_DARK) {
    // Pages are shown in their light colors.
    const auto parts = split(arguments, ',');
    return parts.size() == 2 ? string(trim(parts[0])) : string();
  }
  const string_view name = function.substr(0, function.size() - 1);
  CssColor color;
  const bool is_known = function == COLOR_MIX ? mix_colors(arguments, is_text_color, color)
                                              : parse_lab_color(name, arguments, color);
  return is_known ? to_css(color) : string();
}

static void translate_colors(string &value, bool is_text_color, const ThemeValues &theme) {
  if (contains(value, COLOR_MIX)) {
    theme.expand(value);
  }
  // From the inside out, since the arguments of a color function may be colors. There is a limit
  // because every step searches the whole value again.
  const int MAX_FUNCTIONS = 60;
  for (int i = 0; i < MAX_FUNCTIONS; i++) {
    string_view function;
    const size_t at = find_innermost_color(value, function);
    if (at == string_view::npos) {
      return;
    }
    const size_t bracket = at + function.size() - 1;
    const size_t end = find_closing(value, bracket);
    if (end >= value.size()) {
      return;
    }
    const string_view arguments = string_view(value).substr(bracket + 1, end - bracket - 1);
    const string color = compute_color(function, arguments, is_text_color);
    if (color.empty()) {
      return;
    }
    value.replace(at, end + 1 - at, color);
  }
}

// ---- numbers and units ----

// These functions leave strings and addresses alone: a file may be called infinity.svg.

static void replace_infinity(string &value) {
  size_t at = find_outside_strings(value, INFINITY_WORD, 0);
  while (at != string::npos) {
    value.replace(at, INFINITY_WORD.size(), VERY_LARGE);
    at = find_outside_strings(value, INFINITY_WORD, at + VERY_LARGE.size());
  }
}

static void replace_huge_numbers(string &value) {
  for (string_view exponent : HUGE_EXPONENTS) {
    size_t at = find_outside_strings(value, exponent, 0);
    while (at != string::npos) {
      size_t number = at;
      while (number > 0 && (is_digit(value[number - 1]) || value[number - 1] == '.')) {
        number--;
      }
      // Not a number, but a part of a word or of a color such as #1e3800.
      const bool is_part = number > 0 && value[number - 1] != '-' &&
                           (value[number - 1] == '#' || is_name_char(value[number - 1]));
      size_t next = at + exponent.size();
      if (number < at && !is_part) {
        value.replace(number, next - number, VERY_LARGE);
        next = number + VERY_LARGE.size();
      }
      at = find_outside_strings(value, exponent, next);
    }
  }
}

// The new units tell the window with and without the bars of a browser apart. Ours do not come
// and go, so dvh, svh and lvh are all the same as vh.
static void replace_window_units(string &value) {
  size_t i = 0;
  while (i < value.size()) {
    if (value[i] == 'v' && is_new_window_unit(value, i)) {
      value.erase(i - 1, 1); // now `i` is behind the "v"
    } else {
      i = skip_character(value, i);
    }
  }
}

// env() asks for the parts of the screen that a notch or round corners take away. This screen has
// neither, so the fallback holds, or nothing.
static void replace_env(string &value) {
  size_t at = value.rfind(ENV);
  while (at != string::npos) {
    const size_t end = find_closing(value, at + ENV.size() - 1);
    const bool is_longer_name = at > 0 && is_name_char(value[at - 1]);
    if (end >= value.size() || is_longer_name) {
      return;
    }
    const size_t comma = value.find(',', at);
    const string fallback =
        comma < end ? string(trim(string_view(value).substr(comma + 1, end - comma - 1))) : "0px";
    value.replace(at, end + 1 - at, fallback);
    at = value.rfind(ENV);
  }
}

string translate_value(string_view property, string_view value, const ThemeValues &theme) {
  string result(value);
  if (has_new_color(value)) {
    translate_colors(result, property == "color", theme);
  }
  replace_infinity(result);
  replace_window_units(result);
  replace_huge_numbers(result);
  replace_env(result);
  return result;
}
