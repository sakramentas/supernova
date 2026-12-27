/* SPDX-License-Identifier: MIT
 *
 * The memory of a Linux program that has none.
 *
 * musl's malloc asks for memory with mmap, in whole pages, and gives it back with munmap, sometimes
 * only a part of it. The host only knows alloc and release. So we take chunks of at least 1 MB from
 * the host and keep a map of the pages in use in each. A chunk without used pages goes back.
 */
#pragma once

#include <stddef.h>

enum { PAGE_SIZE = 4096 };

/* So much a program may take. A page of the web that wants more is not worth the trouble that the
 * unit would get. The host may refuse earlier, when the unit itself has little left. */
enum { PAGES_LIMIT_MB = 256 };

/* Where the chunks come from: EngineHost.alloc and .release. */
typedef struct PageSource {
  void *(*alloc)(unsigned bytes); /* zeroed, or 0 */
  void (*release)(void *memory);
} PageSource;

/* To be called first. */
void pages_init(PageSource source);

/* Returns zeroed pages, as Linux does, or 0 when there is no memory left. */
void *pages_allocate(size_t bytes);
void pages_free(char *address, size_t bytes);

/* Gives everything back, whoever uses it. */
void pages_free_all(void);

/* What has been taken from the host, in MB. */
unsigned pages_taken_mb(void);
