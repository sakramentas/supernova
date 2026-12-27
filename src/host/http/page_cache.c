/* SPDX-License-Identifier: MIT */
#include "host/http/page_cache.h"
#include "host/util/strings.h"

enum { LARGEST_CACHE = 4 << 20 };

static CachedAnswer *answers; /* the one that was used last comes first */

static unsigned memory_of(const CachedAnswer *answer) {
  return answer->head_memory + (answer->body_is_in_head ? 0 : answer->body_size);
}

void page_cache_hold(CachedAnswer *answer) {
  answer->holders++;
}

void page_cache_release(CachedAnswer *answer) {
  if (--answer->holders) {
    return;
  }
  ihu_free(answer->url);
  ihu_free(answer->head);
  if (!answer->body_is_in_head) {
    ihu_free(answer->body);
  }
  ihu_free(answer);
}

static void put_first(CachedAnswer *answer) {
  answer->next = answers;
  answers = answer;
}

CachedAnswer *page_cache_find(const char *url, int is_desktop_site) {
  for (CachedAnswer **at = &answers; *at; at = &(*at)->next) {
    CachedAnswer *answer = *at;
    if (str_eq(answer->url, url) && answer->is_desktop_site == is_desktop_site) {
      *at = answer->next;
      put_first(answer);
      return answer;
    }
  }
  return 0;
}

/* Removes the answers that were not used for the longest time until the rest is small enough. The
 * first one always stays. */
static void make_room(void) {
  unsigned memory = 0;
  CachedAnswer **at = &answers;
  while (*at) {
    CachedAnswer *answer = *at;
    memory += memory_of(answer);
    if (memory > LARGEST_CACHE && answer != answers) {
      *at = answer->next;
      page_cache_release(answer);
    } else {
      at = &answer->next;
    }
  }
}

void page_cache_store(const CachedAnswer *answer) {
  CachedAnswer *old = page_cache_find(answer->url, answer->is_desktop_site);
  if (old) {
    answers = old->next;
    page_cache_release(old);
  }
  CachedAnswer *copy = ihu_alloc(sizeof *copy);
  if (!copy) {
    ihu_free(answer->url);
    ihu_free(answer->head);
    if (!answer->body_is_in_head) {
      ihu_free(answer->body);
    }
    return;
  }
  *copy = *answer;
  copy->holders = 1;
  put_first(copy);
  make_room();
}

void page_cache_clear(void) {
  while (answers) {
    CachedAnswer *answer = answers;
    answers = answer->next;
    page_cache_release(answer);
  }
}
