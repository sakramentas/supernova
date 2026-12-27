/* SPDX-License-Identifier: MIT
 *
 * The memory of the engine and the player on the head unit (src/platform/pages.h). The desktop
 * program has the memory of this computer instead, so only these tests see the limits of the car.
 */
#include "test.h"
#include "platform/pages.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { MB = 1 << 20 };

static int host_pieces; /* that the host has given and not got back */
static int host_refuses;

static void *host_alloc(unsigned bytes) {
  if (host_refuses) {
    return 0;
  }
  host_pieces++;
  return calloc(1, bytes);
}

static void host_release(void *memory) {
  host_pieces--;
  free(memory);
}

static int is_zero(const char *memory, size_t bytes) {
  for (size_t i = 0; i < bytes; i++) {
    if (memory[i]) {
      return 0;
    }
  }
  return 1;
}

void test_pages(void) {
  pages_init((PageSource){.alloc = host_alloc, .release = host_release});

  test_case("pages begin at the border of a page, are zero, and are used again");
  char *first = pages_allocate(PAGE_SIZE + 1);
  char *second = pages_allocate(PAGE_SIZE);
  expect(((uintptr_t)first & (PAGE_SIZE - 1)) == 0);
  expect(second == first + 2 * PAGE_SIZE);
  memset(first, 1, 2 * PAGE_SIZE);
  pages_free(first, 2 * PAGE_SIZE);
  char *third = pages_allocate(2 * PAGE_SIZE);
  expect(third == first);
  expect(is_zero(third, 2 * PAGE_SIZE));
  expect_int(host_pieces, 1);

  test_case("a part of what was taken can go back alone");
  pages_free(third + PAGE_SIZE, PAGE_SIZE);
  expect(pages_allocate(PAGE_SIZE) == third + PAGE_SIZE);

  test_case("memory that nobody uses goes back to the unit");
  pages_free(first, 3 * PAGE_SIZE);
  expect_int(host_pieces, 0);
  expect_int(pages_taken_mb(), 0);

  test_case("a page of the web may take more than 64 MB, in small pieces");
  int count = 0;
  while (count < 2 * PAGES_LIMIT_MB && pages_allocate(MB)) {
    count++;
  }
  expect_int(count, PAGES_LIMIT_MB);
  expect_int(pages_taken_mb(), PAGES_LIMIT_MB);
  expect(!pages_allocate(PAGE_SIZE));

  test_case("everything can be given back at once");
  pages_free_all();
  expect_int(host_pieces, 0);
  expect_int(pages_taken_mb(), 0);

  test_case("a piece that is larger than a chunk is one of its own");
  char *large = pages_allocate(3 * MB + 1);
  expect(large && is_zero(large, 3 * MB + 1));
  expect_int(host_pieces, 1);
  pages_free(large, 3 * MB + 1);
  expect_int(host_pieces, 0);

  test_case("absurd sizes and a unit without memory get a no");
  expect(!pages_allocate(0));
  expect(!pages_allocate((size_t)-1));
  expect(!pages_allocate((size_t)PAGES_LIMIT_MB * MB + 1));
  host_refuses = 1;
  expect(!pages_allocate(PAGE_SIZE));
  host_refuses = 0;
  expect_int(host_pieces, 0);
}
