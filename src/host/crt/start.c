/* SPDX-License-Identifier: MIT
 *
 * The start of the program, before main.cpp. From crt0.c of the OpenIHU SDK, without its memcpy
 * and memset, which copy byte by byte; ours are in memory.c.
 *
 * There is no C runtime below this program. In particular nothing runs the constructors of global
 * C++ objects, so there must not be any.
 */
#include <ihu/ihu.h>

HINSTANCE ihu_instance;
LPWSTR ihu_cmdline;

/* Called by ihu_arm_entry (crt/entry.s of the SDK), where Windows CE starts the program. */
int WinMainCRTStartup(HINSTANCE instance, HINSTANCE previous, LPWSTR command_line, int show) {
  (void)previous;
  (void)show;
  ihu_instance = instance;
  ihu_cmdline = command_line;
  return ihu_main();
}

size_t ihu_wcslen(const wchar_t *text) {
  size_t length = 0;
  while (text[length]) {
    length++;
  }
  return length;
}
