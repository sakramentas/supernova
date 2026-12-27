/* SPDX-License-Identifier: MIT
 *
 * How much memory the whole unit has left. All its programs share it: when it is used up, the
 * unit's own screens cannot load their pictures either. Any thread.
 */
#pragma once

/* In megabytes. Both are 0 if the unit does not tell. */
typedef struct MemoryStatus {
  unsigned total;
  unsigned free;
} MemoryStatus;

MemoryStatus memory_status(void);

/* So little is left that the program must not take any more. */
int memory_is_scarce(void);
