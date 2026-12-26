// SPDX-License-Identifier: MIT
//
// Steps through UTF-8 text by whole characters.
#pragma once
#include <string>

// The index after the character that begins at `index`.
inline size_t next_character(const std::string &text, size_t index) {
  auto is_continuation = [&](size_t i) { return (text[i] & 0xc0) == 0x80; };
  if (index < text.size()) {
    index++;
  }
  while (index < text.size() && is_continuation(index)) {
    index++;
  }
  return index;
}

// The index of the character that ends before `index`.
inline size_t previous_character(const std::string &text, size_t index) {
  auto is_continuation = [&](size_t i) { return (text[i] & 0xc0) == 0x80; };
  if (index > 0) {
    index--;
  }
  while (index > 0 && is_continuation(index)) {
    index--;
  }
  return index;
}
