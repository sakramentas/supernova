// SPDX-License-Identifier: MIT
//
// Selectors: writing nested ones out, and leaving out those that litehtml does not know.
#pragma once
#include <string>
#include <string_view>

// The selector list of a rule that stands within a rule for `parent`. Without a parent, which is
// an empty text, `selectors` stays as it is.
std::string nest_selectors(std::string_view selectors, const std::string &parent);

// Leaves out the selectors of a list that mean nothing here, such as those of other browsers.
// litehtml skips a whole rule because of a single selector that it cannot read.
std::string drop_unknown_selectors(std::string selectors);
