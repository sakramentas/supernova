/* SPDX-License-Identifier: MIT
 *
 * Functions of coredll.dll, the system library of Windows CE, that the program looks up by name
 * while it runs. If the unit does not have one, the program still starts.
 */
#pragma once

#include <ihu/ihu.h>

/* Any thread. Returns 0 when there is no such function. */
void *coredll_function(const wchar_t *name);
