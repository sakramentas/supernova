// SPDX-License-Identifier: MIT
#include "engine/css/selectors.h"

#include "engine/css/scanner.h"

using std::string;
using std::string_view;

// Replaces every "&" that is not escaped.
static void append_with_parent(string &result, string_view selector, const string &parent) {
  for (size_t i = 0; i < selector.size(); i++) {
    if (selector[i] == '\\' && i + 1 < selector.size()) {
      result += selector[i];
      i++;
      result += selector[i];
    } else if (selector[i] == '&') {
      result += parent;
    } else {
      result += selector[i];
    }
  }
}

string nest_selectors(string_view selectors, const string &parent) {
  if (parent.empty()) {
    return string(selectors);
  }
  const string single_parent = contains(parent, ",") ? ":is(" + parent + ")" : parent;
  string result;
  for (string_view selector : split(selectors, ',')) {
    if (!result.empty()) {
      result += ',';
    }
    selector = trim(selector);
    if (contains(selector, "&")) {
      append_with_parent(result, selector, single_parent);
    } else {
      result += single_parent;
      result += ' ';
      result += selector;
    }
  }
  return result;
}

static bool is_unknown(string_view selector) {
  static const string_view UNKNOWN[] = {":host",  "::backdrop", "::-moz-",        "::-ms-",
                                        ":-moz-", ":-ms-",      "::file-selector"};
  for (string_view part : UNKNOWN) {
    if (contains(selector, part)) {
      return true;
    }
  }
  return false;
}

string drop_unknown_selectors(string selectors) {
  if (!is_unknown(selectors)) {
    return selectors;
  }
  string result;
  for (string_view selector : split(selectors, ',')) {
    if (is_unknown(selector)) {
      continue;
    }
    if (!result.empty()) {
      result += ',';
    }
    result += trim(selector);
  }
  return result;
}
