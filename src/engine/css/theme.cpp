// SPDX-License-Identifier: MIT
#include "engine/css/theme.h"

#include <algorithm>
#include <unordered_set>

#include "engine/css/scanner.h"

using std::string_view;

static size_t skip_spaces(string_view text, size_t i) {
  while (i < text.size() && is_css_space(text[i])) {
    i++;
  }
  return i;
}

static size_t skip_name(string_view text, size_t i) {
  while (i < text.size() && is_name_char(text[i])) {
    i++;
  }
  return i;
}

// The custom properties that the sheet sets to more than one value.
static std::unordered_set<string_view> find_ambiguous_names(string_view css) {
  std::unordered_set<string_view> ambiguous;
  std::unordered_map<string_view, string_view> first_values;
  size_t end = 0;
  for (size_t i = css.find("--"); i != string_view::npos; i = css.find("--", end)) {
    end = skip_name(css, i);
    const size_t colon = skip_spaces(css, end);
    const bool begins_declaration =
        i == 0 || css[i - 1] == ';' || css[i - 1] == '{' || is_css_space(css[i - 1]);
    if (!begins_declaration || colon >= css.size() || css[colon] != ':') {
      continue;
    }
    const size_t value_end = std::min(css.find_first_of(";{}", colon), css.size());
    const string_view name = css.substr(i, end - i);
    const string_view value = trim(css.substr(colon + 1, value_end - colon - 1));
    const auto [entry, is_new] = first_values.emplace(name, value);
    if (!is_new && entry->second != value) {
      ambiguous.insert(name);
    }
  }
  return ambiguous;
}

void ThemeValues::collect(string_view css) {
  const auto ambiguous = find_ambiguous_names(css);
  const string_view ROOT = ":root";
  for (size_t i = css.find(ROOT); i != string_view::npos; i = css.find(ROOT, i + ROOT.size())) {
    const size_t block = css.find_first_of("{};", i);
    if (block == string_view::npos || css[block] != '{') {
      continue;
    }
    // ":root" alone or in a list, but not ":root[data-theme=dark]": that is not for every page.
    const string_view rest = trim(css.substr(i + ROOT.size(), block - i - ROOT.size()));
    if (!rest.empty() && rest[0] != ',') {
      continue;
    }
    const size_t block_end = find_closing(css, block);
    for (string_view declaration : split(css.substr(block + 1, block_end - block - 1), ';')) {
      declaration = trim(declaration);
      const size_t colon = declaration.find(':');
      if (!starts_with(declaration, "--") || colon == string_view::npos) {
        continue;
      }
      const string_view name = trim(declaration.substr(0, colon));
      if (!ambiguous.count(name)) {
        values_[name] = trim(declaration.substr(colon + 1));
      }
    }
  }
}

void ThemeValues::expand(std::string &value) const {
  // A value may contain further var(). The limits are for those that contain themselves.
  const int MAX_REPLACEMENTS = 40;
  const size_t MAX_SIZE = 4000;
  static const string_view VAR = "var(";
  int replacements = 0;
  size_t at = value.find(VAR);
  while (at != std::string::npos) {
    const size_t end = find_closing(value, at + VAR.size() - 1);
    const size_t name = skip_spaces(value, at + VAR.size());
    const size_t name_end = skip_name(value, name);
    const auto known = values_.find(string_view(value).substr(name, name_end - name));
    if (known == values_.end() || end >= value.size()) {
      at = value.find(VAR, at + VAR.size());
      continue;
    }
    value.replace(at, end + 1 - at, known->second);
    replacements++;
    if (replacements == MAX_REPLACEMENTS || value.size() > MAX_SIZE) {
      return;
    }
    at = value.find(VAR);
  }
}
