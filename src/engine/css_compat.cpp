// SPDX-License-Identifier: MIT
#include "engine/css_compat.h"

#include <algorithm>
#include <string_view>

#include "engine/css/properties.h"
#include "engine/css/scanner.h"
#include "engine/css/selectors.h"
#include "engine/css/theme.h"
#include "engine/css/values.h"

using std::string;
using std::string_view;

namespace {

// Reads the sheet once from the beginning to the end and writes the translation behind itself.
class SheetTranslator {
public:
  string translate(string_view source);

private:
  // A rule for the declarations that stand directly within a parent rule. Nested rules may come
  // between them, so it is opened only when there is something for it, closed before a nested
  // rule, and perhaps opened again.
  struct OwnRule {
    const string &selector; // empty at the top level, where declarations make no sense
    bool is_open = false;
    size_t begin = 0; // where it begins in output_
  };

  void open(OwnRule &rule);
  void close(OwnRule &rule);

  void translate_block(string_view block, const string &parent);
  void translate_statement(string_view statement, OwnRule &own);
  void translate_rule(string_view head, string_view body, const string &parent);

  void translate_at_rule(string_view head, string_view body, const string &parent);
  void translate_supports(string_view head, string_view body, const string &parent);
  void translate_container(string_view head, string_view body, const string &parent);
  void translate_property(string_view head, string_view body);
  void append_conditional(string_view condition, string_view body, const string &parent);

  void append_declarations(string_view declarations);
  void append_translated_declaration(string_view declaration);

  ThemeValues theme_;
  string initial_values_; // from @property, as declarations
  string output_;
};

string SheetTranslator::translate(string_view source) {
  const string css = strip_comments(source);
  if (contains(css, "color-mix(")) {
    theme_.collect(css);
  }
  output_.reserve(css.size() + css.size() / 16);
  translate_block(css, "");
  if (initial_values_.empty()) {
    return std::move(output_);
  }
  // A layer that stands before all others is weaker than anything else in the sheet.
  return "@layer first-values{*,::before,::after{" + initial_values_ + "}}" + output_;
}

// ---- blocks ----

// `block` is the inside of a rule for the selector `parent`, or of a sheet or at-rule that stands
// in none. litehtml reads nested rules only if they have an "&", and no at-rules within rules. So
// each nested rule comes out as a rule of its own with the whole selector.
void SheetTranslator::translate_block(string_view block, const string &parent) {
  OwnRule own = {parent};
  size_t start = 0; // of the statement or rule that is being read
  size_t i = 0;
  while (i < block.size()) {
    switch (block[i]) {
    case ';':
      translate_statement(trim(block.substr(start, i - start)), own);
      i++;
      start = i;
      break;
    case '(':
      i = std::min(find_closing(block, i) + 1, block.size());
      break;
    case '}': // one too many
      i++;
      start = i;
      break;
    case '{': {
      const size_t end = find_closing(block, i);
      const string_view head = trim(block.substr(start, i - start));
      const string_view body = block.substr(i + 1, end - i - 1);
      i = std::min(end + 1, block.size());
      start = i;
      if (starts_with(head, "--")) {
        break; // a custom property with a block for its value, which nobody reads
      }
      close(own);
      translate_rule(head, body, parent);
      break;
    }
    default:
      i = skip_character(block, i);
    }
  }
  // The last declaration needs no semicolon.
  const string_view rest = trim(block.substr(std::min(start, block.size())));
  if (!starts_with(rest, "@")) {
    translate_statement(rest, own);
  }
  close(own);
}

void SheetTranslator::open(OwnRule &rule) {
  if (!rule.is_open) {
    rule.is_open = true;
    rule.begin = output_.size();
    output_ += rule.selector;
    output_ += '{';
  }
}

void SheetTranslator::close(OwnRule &rule) {
  if (!rule.is_open) {
    return;
  }
  rule.is_open = false;
  const bool is_empty = output_.size() == rule.begin + rule.selector.size() + 1;
  if (is_empty) {
    output_.resize(rule.begin);
  } else {
    output_ += '}';
  }
}

// A declaration, or an at-rule without a block such as "@layer base, components".
void SheetTranslator::translate_statement(string_view statement, OwnRule &own) {
  if (statement.empty()) {
    return;
  }
  if (statement[0] == '@') {
    if (!starts_with(statement, "@apply")) { // an instruction for a tool, left over
      close(own);
      output_ += statement;
      output_ += ';';
    }
    return;
  }
  if (!own.selector.empty()) {
    open(own);
    append_declarations(statement);
  }
}

void SheetTranslator::translate_rule(string_view head, string_view body, const string &parent) {
  if (head.empty()) {
    return;
  }
  if (head[0] == '@') {
    translate_at_rule(head, body, parent);
    return;
  }
  const string selectors = drop_unknown_selectors(nest_selectors(head, parent));
  if (!selectors.empty()) {
    translate_block(body, selectors);
  }
}

// ---- at-rules ----

void SheetTranslator::translate_at_rule(string_view head, string_view body, const string &parent) {
  const string_view name = head.substr(1, head.find_first_of(" (\t\n{", 1) - 1);
  if (name == "supports") {
    translate_supports(head, body, parent);
  } else if (name == "container") {
    translate_container(head, body, parent);
  } else if (name == "media" || name == "layer") {
    append_conditional(head, body, parent);
  } else if (name == "property") {
    translate_property(head, body);
  } else if (name == "starting-style" || name == "scope") {
    // Left out: there are no transitions that would need the former, and litehtml cannot limit
    // rules to a part of the page.
  } else {
    // @font-face, @keyframes and the like contain no rules for elements.
    output_ += head;
    output_ += '{';
    output_ += body;
    output_ += '}';
  }
}

// Translates a block of rules with the at-rule `head` around it.
void SheetTranslator::append_conditional(string_view head, string_view body, const string &parent) {
  output_ += head;
  output_ += '{';
  translate_block(body, parent);
  output_ += '}';
}

// litehtml answers what it can do itself. Where the translation makes something possible, the
// answer is given here and the condition disappears.
void SheetTranslator::translate_supports(string_view head, string_view body, const string &parent) {
  const bool is_translated = has_new_color(head) || contains(head, "margin-trim");
  if (!is_translated) {
    append_conditional(head, body, parent);
    return;
  }
  const string_view condition = trim(head.substr(string_view("@supports").size()));
  if (!starts_with(condition, "not")) {
    translate_block(body, parent);
  }
}

// A container query asks for the size of an element around this one. The window is the best guess.
void SheetTranslator::translate_container(string_view head, string_view body,
                                          const string &parent) {
  const size_t condition = head.find('(');
  if (condition == string_view::npos || contains(head, "style(")) {
    return;
  }
  append_conditional("@media " + string(head.substr(condition)), body, parent);
}

// @property declares a custom property. Only its initial value is of use here.
void SheetTranslator::translate_property(string_view head, string_view body) {
  const string_view INITIAL_VALUE = "initial-value:";
  const size_t at = body.find(INITIAL_VALUE);
  if (at == string_view::npos) {
    return;
  }
  const string_view value = body.substr(at + INITIAL_VALUE.size());
  initial_values_ += trim(head.substr(string_view("@property").size()));
  initial_values_ += ':';
  initial_values_ += trim(value.substr(0, value.find(';')));
  initial_values_ += ';';
}

// ---- declarations ----

void SheetTranslator::append_declarations(string_view declarations) {
  if (!needs_translation(declarations) && !has_new_property(declarations)) {
    output_ += declarations;
    output_ += ';';
    return;
  }
  for (string_view declaration : split(declarations, ';')) {
    append_translated_declaration(declaration);
  }
}

void SheetTranslator::append_translated_declaration(string_view declaration) {
  const size_t colon = declaration.find(':');
  if (colon == string_view::npos) {
    return;
  }
  const string_view property = trim(declaration.substr(0, colon));
  const string_view value = declaration.substr(colon + 1);
  if (needs_translation(value)) {
    append_declaration(output_, property, translate_value(property, value, theme_));
  } else {
    append_declaration(output_, property, value);
  }
}

} // namespace

string modern(const char *css, size_t size) {
  return SheetTranslator().translate(string_view(css, size));
}
