// SPDX-License-Identifier: MIT
#include "desktop/basic_host.h"

#include <chrono>
#include <cstdio>
#include <random>

using std::chrono::duration_cast;
using std::chrono::milliseconds;

unsigned desktop_ticks() {
  auto now = std::chrono::steady_clock::now().time_since_epoch();
  return (unsigned)duration_cast<milliseconds>(now).count();
}

void desktop_utc(long long *ms_since_1970) {
  auto now = std::chrono::system_clock::now().time_since_epoch();
  *ms_since_1970 = duration_cast<milliseconds>(now).count();
}

void desktop_random(void *to, unsigned bytes) {
  std::random_device device;
  for (unsigned i = 0; i < bytes; i++) {
    static_cast<unsigned char *>(to)[i] = (unsigned char)device();
  }
}

void desktop_log(const char *text) {
  fprintf(stderr, "%s\n", text);
}
