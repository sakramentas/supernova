// SPDX-License-Identifier: MIT
//
// Letters that a person takes for the same when searching: capitals and small letters, with
// accents and without.
#pragma once

// Returns the plain small letter for a code point, or 0 if it is not a letter of its own, such as
// an accent that follows its letter or a mark for hyphenation.
unsigned fold_letter(unsigned code_point);
