/* SPDX-License-Identifier: MIT
 *
 * Keeps answers in memory for the next time, so that the way back to a page needs no network and
 * the pages of a site share their scripts. Nothing of it is written to the disk. Only the engine's
 * thread uses it.
 */
#pragma once

typedef struct CachedAnswer {
  struct CachedAnswer *next;
  int holders; /* the cache, and everybody who has called page_cache_hold */
  char *url;
  int is_desktop_site; /* the site's page for computers, not the one for telephones */
  int status;
  char *head; /* status line and fields, with a zero byte behind them */
  char *body; /* memory of its own or, if `body_is_in_head`, a part of `head` */
  unsigned body_size;
  int body_is_in_head;
  unsigned head_memory; /* the bytes that `head` takes, with the body if that is in it */
} CachedAnswer;

/* Answers with larger bodies are not worth their place. */
enum { PAGE_CACHE_LARGEST_BODY = 1 << 20 };

/* The answer that is kept for this address and this view of the site, or 0. It stays valid until
 * the next page_cache_store or page_cache_clear, or longer with page_cache_hold. */
CachedAnswer *page_cache_find(const char *url, int is_desktop_site);

/* Whoever wants to use an answer later holds it and releases it afterwards. */
void page_cache_hold(CachedAnswer *answer);
void page_cache_release(CachedAnswer *answer);

/* Keeps an answer in the place of an older one with the same address and view. `url`, `head` and,
 * if it is separate, `body` become the cache's; the other members are copied. */
void page_cache_store(const CachedAnswer *answer);

/* Forgets everything that nobody holds. */
void page_cache_clear(void);
