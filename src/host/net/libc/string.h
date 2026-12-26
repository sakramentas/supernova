/* SPDX-License-Identifier: MIT
 *
 * What BearSSL needs of a C library's <string.h>. The functions are in crt/memory.c.
 */
#pragma once

#include <stddef.h>

void *memcpy(void *, const void *, size_t);
void *memmove(void *, const void *, size_t);
void *memset(void *, int, size_t);
int memcmp(const void *, const void *, size_t);
size_t strlen(const char *);
