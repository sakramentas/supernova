/* SPDX-License-Identifier: MIT
 *
 * The log of the program. The fake unit has an ihu_log of its own for all other tests, so this file
 * includes log.c under another name instead of being linked with it.
 */
#include "test.h"
#include "fake_unit.h"

#include <ihu/ihu.h>
#include <stdlib.h>
#include <string.h>

#define ihu_log log_line
#define ihu_log_to_file log_to_file
#include "host/system/log.c" /* NOLINT(bugprone-suspicious-include) */

static const char LOG_FILE[] = "\\HDD3\\log-test.txt";

static char *contents_of(const char *path) {
  unsigned size;
  return fake_unit_get(path, &size);
}

static void expect_log(const char *expected) {
  char *contents = contents_of(LOG_FILE);
  expect_text(contents, expected);
  free(contents);
}

void test_log(void) {
  fake_unit_put(LOG_FILE, "before\r\n", 8);
  log_to_file(L"\\HDD3\\log-test.txt");

  test_case("a line comes into the file when the housekeeper writes, not before");
  log_line(L"[net] %s: %d, %u and %x, 100%%", L"answer", -12, 4000000000u, 0xe3);
  expect_log("before\r\n");
  log_write();
  expect_log("before\r\n[net] answer: -12, 4000000000 and e3, 100%\r\n");

  test_case("a line may be longer than its place, and have letters that the file does not");
  wchar_t endless[LINE_CAPACITY * 2];
  for (int i = 0; i < LINE_CAPACITY * 2 - 1; i++) {
    endless[i] = L'x';
  }
  endless[LINE_CAPACITY * 2 - 1] = 0;
  log_to_file(L"\\HDD3\\log-test-2.txt");
  log_line(L"é%s", endless);
  log_write();
  char *contents = contents_of("\\HDD3\\log-test-2.txt");
  expect_int(strlen(contents), LINE_CAPACITY);
  expect_int(contents[0], '?');
  expect_text(contents + LINE_CAPACITY - 3, "x\r\n");
  free(contents);

  test_case("too many lines at once are counted and do not disturb those that have a place");
  log_to_file(L"\\HDD3\\log-test-3.txt");
  for (int i = 0; i < LINES + 5; i++) {
    log_line(L"%d", i);
  }
  log_write();
  log_write();
  contents = contents_of("\\HDD3\\log-test-3.txt");
  expect(strstr(contents, "0\r\n1\r\n2\r\n") == contents);
  expect(strstr(contents, "\r\n127\r\n[log] 5 lines were lost") != 0);
  expect(strstr(contents, "128\r\n") == 0);
  free(contents);

  test_case("whoever waits for the file comes back when everything is written");
  log_wait_until_written();
  expect_int(written, begun);
}
