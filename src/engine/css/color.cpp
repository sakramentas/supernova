// SPDX-License-Identifier: MIT
#include "engine/css/color.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "litehtml.h"
#include "litehtml/css_parser.h"

#include "engine/css/scanner.h"

static int to_byte(double value) {
  return (int)std::lround(std::min(255., std::max(0., value)));
}

std::string to_css(const CssColor &color) {
  char text[64];
  const int red = to_byte(color.red);
  const int green = to_byte(color.green);
  const int blue = to_byte(color.blue);
  if (color.alpha >= 1) {
    snprintf(text, sizeof text, "rgb(%d,%d,%d)", red, green, blue);
  } else {
    snprintf(text, sizeof text, "rgba(%d,%d,%d,%.3g)", red, green, blue, color.alpha);
  }
  return text;
}

// A number, or a percentage of `whole`. Units are ignored: angles are in degrees nearly always.
static double parse_number(std::string_view text, double whole) {
  if (text == "none") {
    return 0;
  }
  const double value = strtod(std::string(text).c_str(), nullptr);
  const bool is_percentage = !text.empty() && text.back() == '%';
  return is_percentage ? value / 100 * whole : value;
}

// ---- lab() and its relatives ----

struct LinearRgb {
  double red, green, blue;
};

// The transfer curve of sRGB.
static double to_srgb_byte(double linear) {
  const double value =
      linear <= .0031308 ? 12.92 * linear : 1.055 * std::pow(linear, 1 / 2.4) - .055;
  return value * 255;
}

static LinearRgb oklab_to_linear_rgb(double lightness, double a, double b) {
  double l = lightness + .3963377774 * a + .2158037573 * b;
  double m = lightness - .1055613458 * a - .0638541728 * b;
  double s = lightness - .0894841775 * a - 1.291485548 * b;
  l = l * l * l;
  m = m * m * m;
  s = s * s * s;
  return {4.0767416621 * l - 3.3077115913 * m + .2309699292 * s,
          -1.2684380046 * l + 2.6097574011 * m - .3413193965 * s,
          -.0041960863 * l - .7034186147 * m + 1.707614701 * s};
}

static double lab_curve(double t) {
  return t > 6. / 29 ? t * t * t : 3 * 36. / 841 * (t - 4. / 29);
}

static LinearRgb lab_to_linear_rgb(double lightness, double a, double b) {
  // By way of XYZ. The white of CSS's lab() is D50.
  const double middle = (lightness + 16) / 116;
  const double x = .9643 * lab_curve(middle + a / 500);
  const double y = lab_curve(middle);
  const double z = .8251 * lab_curve(middle - b / 200);
  return {3.1341359 * x - 1.6172206 * y - .4906849 * z,
          -.9787684 * x + 1.9161415 * y + .0334540 * z,
          .0719453 * x - .2289914 * y + 1.4052427 * z};
}

bool parse_lab_color(std::string_view name, std::string_view arguments, CssColor &color) {
  std::string text(arguments);
  for (char &c : text) {
    if (c == '/' || c == ',') {
      c = ' ';
    }
  }
  const auto parts = split(text, ' ');
  if (parts.size() < 3 || contains(arguments, "(") || starts_with(parts[0], "from")) {
    return false;
  }
  const bool is_ok = starts_with(name, "ok");
  const bool is_polar = name.back() == 'h'; // chroma and hue instead of a and b

  // What 100% stands for.
  const double whole_lightness = is_ok ? 1 : 100;
  double whole_chroma = is_polar ? 150 : 125;
  if (is_ok) {
    whole_chroma = .4;
  }

  const double lightness = parse_number(parts[0], whole_lightness);
  double a = parse_number(parts[1], whole_chroma);
  double b;
  if (is_polar) {
    const double chroma = a;
    const double hue = parse_number(parts[2], 360) * 3.14159265358979 / 180;
    a = chroma * std::cos(hue);
    b = chroma * std::sin(hue);
  } else {
    b = parse_number(parts[2], whole_chroma);
  }
  const LinearRgb linear =
      is_ok ? oklab_to_linear_rgb(lightness, a, b) : lab_to_linear_rgb(lightness, a, b);
  color.red = to_srgb_byte(linear.red);
  color.green = to_srgb_byte(linear.green);
  color.blue = to_srgb_byte(linear.blue);
  color.alpha = parts.size() > 3 ? std::min(1., parse_number(parts[3], 1)) : 1;
  return true;
}

// ---- color-mix() ----

// Any color that litehtml knows.
static bool parse_known_color(const std::string &text, CssColor &color) {
  const auto tokens =
      litehtml::normalize(text, litehtml::f_componentize | litehtml::f_remove_whitespace);
  litehtml::web_color result;
  if (tokens.size() != 1 || !litehtml::parse_color(tokens[0], result, nullptr) ||
      result.is_current_color) {
    return false;
  }
  color = {(double)result.red, (double)result.green, (double)result.blue, result.alpha / 255.};
  return true;
}

static bool is_current_color(const std::string &text) {
  static const std::string WORD = "currentcolor";
  return text.size() == WORD.size() && std::equal(text.begin(), text.end(), WORD.begin(),
                                                  [](char a, char b) { return (a | 32) == b; });
}

// One side of a color-mix(): a color, and its share if there is one.
struct MixPart {
  CssColor color;
  double share = -1; // 0 to 1, or -1 if it is not given
  bool is_current_color = false;
};

static bool parse_mix_part(std::string_view text, MixPart &part) {
  std::string color;
  for (std::string_view word : split(trim(text), ' ')) {
    if (word.back() == '%' && !contains(word, "(")) {
      part.share = parse_number(word, 1);
      continue;
    }
    if (!color.empty()) {
      color += ' ';
    }
    color += word;
  }
  if (is_current_color(color)) {
    // The color of the text is not known here. Grey can be seen on dark and on light.
    part.color = {128, 128, 128, 1};
    part.is_current_color = true;
    return true;
  }
  return parse_known_color(color, part.color);
}

bool mix_colors(std::string_view arguments, bool is_text_color, CssColor &color) {
  const auto parts = split(arguments, ','); // the first one is the color space
  MixPart first, second;
  if (parts.size() != 3 || !parse_mix_part(parts[1], first) || !parse_mix_part(parts[2], second)) {
    return false;
  }
  if (first.share < 0) {
    first.share = second.share < 0 ? .5 : 1 - second.share;
  }
  if (second.share < 0) {
    second.share = 1 - first.share;
  }
  const double shares = first.share + second.share;
  if (shares <= 0) {
    return false;
  }
  // A translucent color counts less.
  const double first_weight = first.share * first.color.alpha;
  const double second_weight = second.share * second.color.alpha;
  const double weights = first_weight + second_weight;
  if (weights <= 0) {
    color = {0, 0, 0, 0};
    return true;
  }
  const auto mix = [&](double a, double b) {
    return (a * first_weight + b * second_weight) / weights;
  };
  color.red = mix(first.color.red, second.color.red);
  color.green = mix(first.color.green, second.color.green);
  color.blue = mix(first.color.blue, second.color.blue);
  color.alpha = weights / std::max(1., shares);
  // Grey text is weak enough already; it need not be translucent too.
  if ((first.is_current_color || second.is_current_color) && is_text_color && color.alpha >= .3) {
    color.alpha = 1;
  }
  return true;
}
