// SPDX-License-Identifier: MIT
//
// UTF-8, one code point at a time. In the header because measuring a page calls it for every
// character.
#pragma once
#include <cstdint>
#include <string>

// Returns the code point at `text` and moves `text` behind it. `text` must not stand at the final
// zero byte. A broken sequence gives a wrong code point, but the zero byte is never passed.
inline unsigned utf8_next(const char *&text) {
  auto byte = (const uint8_t *)text;
  unsigned code_point = *byte++;
  if (code_point >= 0x80) {
    int following = 1;
    if (code_point >= 0xf0) {
      following = 3;
    } else if (code_point >= 0xe0) {
      following = 2;
    }
    code_point &= 0x3f >> following;
    while (following > 0 && (*byte & 0xc0) == 0x80) {
      code_point = code_point << 6 | (*byte++ & 0x3f);
      following--;
    }
  }
  text = (const char *)byte;
  return code_point;
}

inline void utf8_append(std::string &text, unsigned code_point) {
  if (code_point < 0x80) {
    text += (char)code_point;
    return;
  }
  if (code_point < 0x800) {
    text += (char)(0xc0 | code_point >> 6);
  } else {
    if (code_point < 0x10000) {
      text += (char)(0xe0 | code_point >> 12);
    } else {
      text += (char)(0xf0 | code_point >> 18);
      text += (char)(0x80 | (code_point >> 12 & 0x3f));
    }
    text += (char)(0x80 | (code_point >> 6 & 0x3f));
  }
  text += (char)(0x80 | (code_point & 0x3f));
}
