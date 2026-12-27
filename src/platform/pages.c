/* SPDX-License-Identifier: MIT */
#include "platform/pages.h"

#include <stdint.h>
#include <string.h>

/* Every chunk has 1 MB or more, so the limit comes before the end of the table. */
enum { PAGES_PER_CHUNK = 256, LIMIT = PAGES_LIMIT_MB * 256, MAX_CHUNKS = LIMIT / PAGES_PER_CHUNK };

typedef struct Chunk {
  char *allocation; /* what the host gave; 0: this entry is free */
  char *pages;      /* the first whole page in it */
  int page_count;
  int used_count;
  unsigned char *is_used; /* one byte for each page; lies behind the pages */
} Chunk;

static PageSource source;
static Chunk chunks[MAX_CHUNKS];
static int taken_count; /* pages in all chunks */

void pages_init(PageSource new_source) {
  source = new_source;
}

unsigned pages_taken_mb(void) {
  return (unsigned)taken_count / 256;
}

static void mark_used(Chunk *chunk, int first, int count) {
  memset(chunk->is_used + first, 1, (size_t)count);
  chunk->used_count += count;
}

/* Returns the first page of so many free ones in a row, or -1. */
static int find_free_pages(const Chunk *chunk, int count) {
  if (chunk->page_count - chunk->used_count < count) {
    return -1;
  }
  int free_in_a_row = 0;
  for (int i = 0; i < chunk->page_count; i++) {
    free_in_a_row = chunk->is_used[i] ? 0 : free_in_a_row + 1;
    if (free_in_a_row == count) {
      return i + 1 - count;
    }
  }
  return -1;
}

static int chunk_create(Chunk *chunk, int page_count) {
  if (page_count > LIMIT - taken_count) {
    return 0;
  }
  /* One page more, because the host's memory need not begin at a page, and a byte for each page. */
  char *allocation = source.alloc((unsigned)((page_count + 1) * PAGE_SIZE + page_count));
  if (!allocation) {
    return 0;
  }
  chunk->allocation = allocation;
  chunk->pages = (char *)(((uintptr_t)allocation + PAGE_SIZE - 1) & -(uintptr_t)PAGE_SIZE);
  chunk->page_count = page_count;
  chunk->used_count = 0;
  chunk->is_used = (unsigned char *)chunk->pages + page_count * PAGE_SIZE;
  taken_count += page_count;
  return 1;
}

static void chunk_release(Chunk *chunk) {
  taken_count -= chunk->page_count;
  source.release(chunk->allocation);
  chunk->allocation = 0;
}

void *pages_allocate(size_t bytes) {
  if (bytes == 0 || bytes > (size_t)LIMIT * PAGE_SIZE) {
    return 0;
  }
  const int count = (int)((bytes + PAGE_SIZE - 1) / PAGE_SIZE);
  Chunk *unused = 0;
  for (int i = 0; i < MAX_CHUNKS; i++) {
    Chunk *chunk = &chunks[i];
    if (!chunk->allocation) {
      unused = unused ? unused : chunk;
      continue;
    }
    const int first = find_free_pages(chunk, count);
    if (first >= 0) {
      char *pages = chunk->pages + first * PAGE_SIZE;
      mark_used(chunk, first, count);
      memset(pages, 0, (size_t)count * PAGE_SIZE);
      return pages;
    }
  }
  if (!unused || !chunk_create(unused, count > PAGES_PER_CHUNK ? count : PAGES_PER_CHUNK)) {
    return 0;
  }
  mark_used(unused, 0, count);
  return unused->pages; /* new memory from the host is zero already */
}

void pages_free(char *address, size_t bytes) {
  for (int i = 0; i < MAX_CHUNKS; i++) {
    Chunk *chunk = &chunks[i];
    if (!chunk->allocation || address < chunk->pages ||
        address >= chunk->pages + chunk->page_count * PAGE_SIZE) {
      continue;
    }
    const int first = (int)((address - chunk->pages) / PAGE_SIZE);
    const int count = (int)((bytes + PAGE_SIZE - 1) / PAGE_SIZE);
    for (int page = first; page < first + count && page < chunk->page_count; page++) {
      chunk->used_count -= chunk->is_used[page];
      chunk->is_used[page] = 0;
    }
    if (!chunk->used_count) {
      chunk_release(chunk);
    }
    return;
  }
}

void pages_free_all(void) {
  for (int i = 0; i < MAX_CHUNKS; i++) {
    if (chunks[i].allocation) {
      chunk_release(&chunks[i]);
    }
  }
}
