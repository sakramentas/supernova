/* SPDX-License-Identifier: MIT */
#include "host/system/memory_status.h"

#include "host/util/coredll.h"

enum { SCARCE_MB = 4 };

/* MEMORYSTATUS of Windows CE */
typedef struct UnitMemory {
  DWORD size; /* of this struct */
  DWORD used_percent;
  DWORD total;
  DWORD free;
  DWORD total_page_file;
  DWORD free_page_file;
  DWORD total_virtual;
  DWORD free_virtual;
} UnitMemory;

MemoryStatus memory_status(void) {
  static void (*ask)(UnitMemory *);
  if (!ask) {
    *(void **)&ask = coredll_function(L"GlobalMemoryStatus");
  }
  UnitMemory memory = {.size = sizeof memory};
  if (ask) {
    ask(&memory);
  }
  return (MemoryStatus){.total = memory.total >> 20, .free = memory.free >> 20};
}

int memory_is_scarce(void) {
  MemoryStatus memory = memory_status();
  return memory.total && memory.free < SCARCE_MB;
}
