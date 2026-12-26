// SPDX-License-Identifier: MIT
#include "engine/css/scanner.h"

#include <algorithm>

std::string_view trim(std::string_view text) {
  while (!text.empty() && is_css_space(text.front())) {
    text.remove_prefix(1);
  }
  while (!text.empty() && is_css_space(text.back())) {
    text.remove_suffix(1);
  }
  return text;
}

static size_t skip_string(std::string_view text, size_t i) {
  const char quote = text[i];
  for (i++; i < text.size() && text[i] != quote; i++) {
    if (text[i] == '\\') {
      i++;
    }
  }
  return std::min(i + 1, text.size());
}

// True if the bracket at `i` belongs to a url( whose address has no quotation marks. Such an
// address may contain all kinds of brackets and semicolons.
static bool opens_bare_url(std::string_view text, size_t i) {
  if (i < 3 || i + 1 >= text.size()) {
    return false;
  }
  const bool is_url =
      (text[i - 3] | 32) == 'u' && (text[i - 2] | 32) == 'r' && (text[i - 1] | 32) == 'l';
  return is_url && text[i + 1] != '"' && text[i + 1] != '\'';
}

size_t skip_character(std::string_view text, size_t i) {
  switch (text[i]) {
  case '\\':
    return std::min(i + 2, text.size());
  case '"':
  case '\'':
    return skip_string(text, i);
  case '(':
    if (opens_bare_url(text, i)) {
      const size_t end = text.find(')', i);
      if (end != std::string_view::npos) {
        return end + 1;
      }
    }
    return i + 1;
  default:
    return i + 1;
  }
}

size_t find_closing(std::string_view text, size_t i) {
  int depth = 0;
  while (i < text.size()) {
    const char c = text[i];
    const size_t next = skip_character(text, i);
    const bool is_whole_url = c == '(' && next > i + 1; // opened and closed in one step
    if (is_whole_url) {
      if (depth == 0) {
        return next - 1; // this was the bracket in question
      }
    } else if (c == '(' || c == '{' || c == '[') {
      depth++;
    } else if (c == ')' || c == '}' || c == ']') {
      depth--;
      if (depth == 0) {
        return i;
      }
    }
    i = next;
  }
  return text.size();
}

size_t find_outside_strings(std::string_view text, std::string_view part, size_t from) {
  size_t i = from;
  while (i < text.size()) {
    if (starts_with(text.substr(i), part)) {
      return i;
    }
    i = skip_character(text, i);
  }
  return std::string_view::npos;
}

std::vector<std::string_view> split(std::string_view text, char separator) {
  const bool by_space = separator == ' ';
  const bool keeps_empty_parts = !by_space;
  std::vector<std::string_view> parts;
  size_t part = 0;
  size_t i = 0;
  while (i < text.size()) {
    const char c = text[i];
    if (c == '(' || c == '[' || c == '{') {
      i = std::min(find_closing(text, i) + 1, text.size());
    } else if (c == separator || (by_space && is_css_space(c))) {
      if (i > part || keeps_empty_parts) {
        parts.push_back(text.substr(part, i - part));
      }
      i++;
      part = i;
    } else {
      i = skip_character(text, i);
    }
  }
  if (text.size() > part || keeps_empty_parts) {
    parts.push_back(text.substr(part));
  }
  return parts;
}

std::string strip_comments(std::string_view css) {
  std::string result;
  result.reserve(css.size());
  size_t i = 0;
  while (i < css.size()) {
    if (css[i] == '/' && i + 1 < css.size() && css[i + 1] == '*') {
      const size_t end = css.find("*/", i + 2);
      i = end == std::string_view::npos ? css.size() : end + 2;
      result += ' ';
    } else {
      const size_t next = skip_character(css, i);
      result.append(css, i, next - i);
      i = next;
    }
  }
  return result;
}
