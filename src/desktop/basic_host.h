// SPDX-License-Identifier: MIT
//
// The functions that EngineHost and MediaHost have in common: memory, time, log.
#pragma once

#include <cstdlib>

// The clock of the desktop program, in milliseconds.
unsigned desktop_ticks();

void desktop_utc(long long *ms_since_1970);
void desktop_random(void *to, unsigned bytes);
void desktop_log(const char *text);

template <typename Host>
void set_basic_functions(Host *host) {
  host->alloc = [](unsigned bytes) { return calloc(1, bytes); };
  host->release = [](void *memory) { free(memory); };
  host->log = desktop_log;
  host->ticks = desktop_ticks;
  host->utc = desktop_utc;
  host->random = desktop_random;
  host->abort = [](int) { exit(3); };
}
