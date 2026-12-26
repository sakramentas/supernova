/* SPDX-License-Identifier: MIT */
#include "host/app/services.h"
#include "host/net/net.h"
#include "host/util/calendar.h"
#include "host/util/coredll.h"

#include <ihu/ihu.h>

void *service_alloc(unsigned bytes) {
  return ihu_alloc(bytes);
}

void service_release(void *memory) {
  ihu_free(memory);
}

/* Texts are ASCII. ihu_log cuts lines at 500 characters. */
void service_log(const char *text) {
  wchar_t line[400];
  int length = 0;
  for (; text[length] && length < (int)(sizeof line / sizeof *line) - 1; length++) {
    line[length] = (unsigned char)text[length];
  }
  line[length] = 0;
  ihu_log(L"%s", line);
}

unsigned service_ticks(void) {
  return GetTickCount();
}

void service_utc(long long *ms_since_1970) {
  /* year, month, weekday, day, hour, minute, second, millisecond; as it is without a clock */
  unsigned short now[8] = {1970, 1, 4, 1};
  net_utc_clock(now);
  long long seconds = now[4] * 3600 + now[5] * 60 + now[6];
  *ms_since_1970 = calendar_ms_since_1970(now[0], now[1], now[3], seconds) + now[7];
}

void service_random(void *to, unsigned bytes) {
  static BOOL (*generate)(DWORD size, BYTE *to);
  if (!generate) {
    *(void **)&generate = coredll_function(L"CeGenRandom");
  }
  if (generate) {
    generate(bytes, to);
  }
}
