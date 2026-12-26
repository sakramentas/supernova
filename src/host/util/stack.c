/* SPDX-License-Identifier: MIT */
#include "host/util/stack.h"

enum { STEP = 2048 }; /* less than a page, 4096 bytes */

/* Every call takes a step further down, so the pages are touched in order. The second write keeps
 * the compiler from turning the recursion into a loop that would reuse the same stack. */
__attribute__((noinline)) void stack_grow(unsigned bytes) {
  volatile char step[STEP];
  step[0] = 0;
  if (bytes > STEP) {
    stack_grow(bytes - STEP);
  }
  step[1] = 0;
}
