// SPDX-License-Identifier: MIT
#include "engine/text/fold.h"

// A letter for each code point from U+00C0 on; a dot for those that stay as they are.
static const char LATIN_1[] = "aaaaaa.ceeeeiiii.nooooo.ouuuuy.."
                              "aaaaaa.ceeeeiiii.nooooo.ouuuuy.y";

// The same from U+0100 on.
static const char LATIN_EXTENDED_A[] = "aaaaaaccccccccddddeeeeeeeeeegggggggghhhhiiiiiiiiii..jjkkk"
                                       "llllllllllnnnnnnnnnoooooo..rrrrrrssssssssttttttuuuuuuuuuuuu"
                                       "wwyyyzzzzzzs";

static_assert(sizeof LATIN_1 == 0x40 + 1, "one letter for each code point");
static_assert(sizeof LATIN_EXTENDED_A == 0x80 + 1, "one letter for each code point");

// æ, œ, ð... are letters of their own. Their capitals come just before them, except in Latin-1.
static unsigned fold_own_letter(unsigned c) {
  const bool is_latin_1_capital = c >= 0xc0 && c <= 0xde && c != 0xd7;
  if (is_latin_1_capital) {
    return c + 0x20;
  }
  return c == 0x132 || c == 0x152 ? c + 1 : c;
}

static unsigned fold_greek(unsigned c) {
  static const struct {
    unsigned accented, plain;
  } LETTERS[] = {{0x386, 0x3b1}, {0x388, 0x3b5}, {0x389, 0x3b7}, {0x38a, 0x3b9}, {0x38c, 0x3bf},
                 {0x38e, 0x3c5}, {0x38f, 0x3c9}, {0x3ac, 0x3b1}, {0x3ad, 0x3b5}, {0x3ae, 0x3b7},
                 {0x3af, 0x3b9}, {0x3cc, 0x3bf}, {0x3cd, 0x3c5}, {0x3ce, 0x3c9}, {0x3c2, 0x3c3}};

  for (const auto &letter : LETTERS) {
    if (c == letter.accented) {
      return letter.plain;
    }
  }
  return c >= 0x391 && c <= 0x3a9 ? c + 0x20 : c;
}

static unsigned fold_cyrillic(unsigned c) {
  if (c >= 0x400 && c <= 0x40f) {
    c += 0x50;
  } else if (c >= 0x410 && c <= 0x42f) {
    c += 0x20;
  }
  return c == 0x451 ? 0x435 : c; // ё is often written as е
}

unsigned fold_letter(unsigned c) {
  if (c < 0x80) {
    return c >= 'A' && c <= 'Z' ? c + 0x20 : c;
  }
  const bool is_accent = c >= 0x300 && c <= 0x36f;
  const bool is_invisible = c == 0xad || (c >= 0x200b && c <= 0x200d) || c == 0xfeff;
  if (is_accent || is_invisible) {
    return 0;
  }
  if (c == 0xa0 || (c >= 0x2000 && c <= 0x200a) || c == 0x202f) {
    return ' ';
  }
  if (c >= 0xc0 && c < 0x180) {
    const char plain = c < 0x100 ? LATIN_1[c - 0xc0] : LATIN_EXTENDED_A[c - 0x100];
    return plain == '.' ? fold_own_letter(c) : (unsigned char)plain;
  }
  if (c >= 0x370 && c < 0x400) {
    return fold_greek(c);
  }
  return c >= 0x400 && c < 0x460 ? fold_cyrillic(c) : c;
}
