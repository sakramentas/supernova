/* SPDX-License-Identifier: MIT
 *
 * UTF-16 text for the functions of Windows CE.
 */
#pragma once

#include <ihu/ihu.h>

/* Converts UTF-8 up to the first control character. Characters that need more than 16 bits become
 * '?'. `capacity` counts the units in `to`, with the zero at the end. Returns the length. */
unsigned wide_from_utf8(wchar_t *to, const char *utf8, unsigned capacity);

/* Writes the path of a file whose name uses '/', such as "qml/main.qml". `folder` comes first and
 * ends with a backslash, or is empty. The name is ASCII. */
void wide_path(wchar_t *to, const wchar_t *folder, const char *name, unsigned capacity);
