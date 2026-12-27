/* SPDX-License-Identifier: MIT
 *
 * Runs the tests of those parts of the host that need no head unit. The only argument is an empty
 * folder, in which they make the drives of a unit.
 */
#include "test.h"
#include "fake_unit.h"

#include <stdio.h>
#include <string.h>

/* 26 December 2026, 14:26:40 UTC */
static const long long NOW = 1798295200000LL;

static const char *current_case;
static int cases;
static int failures;

void test_case(const char *name) {
  current_case = name;
  cases++;
}

static void report(const char *file, int line) {
  failures++;
  printf("FAILED: %s (%s:%d)\n", current_case, file, line);
}

void test_expect_text(const char *actual, const char *expected, const char *file, int line) {
  if (!strcmp(actual ? actual : "", expected)) {
    return;
  }
  report(file, line);
  printf("  expected: [%s]\n  actual:   [%s]\n", expected, actual ? actual : "");
}

void test_expect_int(long long actual, long long expected, const char *file, int line) {
  if (actual == expected) {
    return;
  }
  report(file, line);
  printf("  expected: %lld\n  actual:   %lld\n", expected, actual);
}

int main(int count, char **arguments) {
  if (count != 2) {
    printf("usage: %s FOLDER\n", arguments[0]);
    return 2;
  }
  fake_unit_start(arguments[1]);
  fake_unit_set_clock(NOW);
  fake_unit_put("\\HDD3\\Qt\\0x000000E3\\data\\.keep", "", 0);
  test_strings();
  test_url();
  test_response();
  test_stream_response();
  test_cookies();
  test_language();
  test_log();
  test_error_page();
  test_launcher_icons();
  test_site_apps();
  test_pages();
  printf("host: %d cases, %d failures\n", cases, failures);
  return failures != 0;
}
