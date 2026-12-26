// SPDX-License-Identifier: MIT
#include "engine/css/properties.h"

#include <algorithm>
#include <unordered_map>
#include <vector>

#include "engine/css/scanner.h"

using std::string_view;

// The old properties for each new one. Two of them get one value each, or both the same if there
// is only one. Logical sides depend on the direction of the text; here it always runs from left
// to right and from top to bottom.
static const std::unordered_map<string_view, std::vector<string_view>> REPLACEMENTS = {
    {"margin-inline", {"margin-left", "margin-right"}},
    {"margin-inline-start", {"margin-left"}},
    {"margin-inline-end", {"margin-right"}},
    {"margin-block", {"margin-top", "margin-bottom"}},
    {"margin-block-start", {"margin-top"}},
    {"margin-block-end", {"margin-bottom"}},

    {"padding-inline", {"padding-left", "padding-right"}},
    {"padding-inline-start", {"padding-left"}},
    {"padding-inline-end", {"padding-right"}},
    {"padding-block", {"padding-top", "padding-bottom"}},
    {"padding-block-start", {"padding-top"}},
    {"padding-block-end", {"padding-bottom"}},

    {"inset-inline", {"left", "right"}},
    {"inset-inline-start", {"left"}},
    {"inset-inline-end", {"right"}},
    {"inset-block", {"top", "bottom"}},
    {"inset-block-start", {"top"}},
    {"inset-block-end", {"bottom"}},

    {"border-inline", {"border-left", "border-right"}},
    {"border-inline-start", {"border-left"}},
    {"border-inline-end", {"border-right"}},
    {"border-inline-width", {"border-left-width", "border-right-width"}},
    {"border-block", {"border-top", "border-bottom"}},
    {"border-block-start", {"border-top"}},
    {"border-block-end", {"border-bottom"}},
    {"border-block-width", {"border-top-width", "border-bottom-width"}},
    {"border-start-start-radius", {"border-top-left-radius"}},
    {"border-start-end-radius", {"border-top-right-radius"}},
    {"border-end-start-radius", {"border-bottom-left-radius"}},
    {"border-end-end-radius", {"border-bottom-right-radius"}},

    {"inline-size", {"width"}},
    {"min-inline-size", {"min-width"}},
    {"max-inline-size", {"max-width"}},
    {"block-size", {"height"}},
    {"min-block-size", {"min-height"}},
    {"max-block-size", {"max-height"}},
    {"size", {"width", "height"}},

    {"place-items", {"align-items", "justify-items"}},
    {"place-content", {"align-content", "justify-content"}},
    {"place-self", {"align-self", "justify-self"}},
};

bool has_new_property(string_view declarations) {
  static const string_view SIGNS[] = {"-inline",      "-block",     "inline-size", "block-size",
                                      "border-start", "border-end", "size:",       "place-"};
  for (string_view sign : SIGNS) {
    if (contains(declarations, sign)) {
      return true;
    }
  }
  return false;
}

static void append(std::string &css, string_view property, string_view value,
                   string_view important) {
  css += property;
  css += ':';
  css += value;
  css += important;
  css += ';';
}

// True if the value of this property is one for both sides, as "1px solid red" for border-inline.
static bool is_border_shorthand(string_view property, string_view replacement) {
  const string_view WIDTH = "-width";
  return starts_with(property, "border-") &&
         (replacement.size() < WIDTH.size() ||
          replacement.substr(replacement.size() - WIDTH.size()) != WIDTH);
}

void append_declaration(std::string &css, string_view property, string_view value) {
  const bool is_custom_property = starts_with(property, "--");
  const auto entry = is_custom_property ? REPLACEMENTS.end() : REPLACEMENTS.find(property);
  if (entry == REPLACEMENTS.end()) {
    append(css, property, value, "");
    return;
  }

  // "!important" counts for every part.
  const size_t important_at = std::min(value.rfind('!'), value.size());
  const string_view important = trim(value.substr(important_at));
  value = trim(value.substr(0, important_at));
  if (value.empty()) {
    return;
  }

  const std::vector<string_view> &replacements = entry->second;
  if (replacements.size() == 1) {
    append(css, replacements[0], value, important);
    return;
  }
  std::vector<string_view> parts;
  if (is_border_shorthand(property, replacements[0])) {
    parts.push_back(value);
  } else {
    parts = split(value, ' ');
  }
  for (size_t i = 0; i < replacements.size(); i++) {
    append(css, replacements[i], i < parts.size() ? parts[i] : parts[0], important);
  }
}
