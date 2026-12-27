/* SPDX-License-Identifier: MIT
 *
 * What a test needs. A case has a sentence for a name, which says what must be true, and is
 * followed by its checks:
 *
 *   test_case("a cookie belongs to the folder of its page");
 *   expect_text(cookies_header(...), "one=1");
 */
#pragma once

void test_case(const char *name);

/* A text of 0 is the same as an empty one. */
#define expect_text(actual, expected) test_expect_text(actual, expected, __FILE__, __LINE__)
#define expect_int(actual, expected) test_expect_int(actual, expected, __FILE__, __LINE__)
#define expect(condition) test_expect_int(!!(condition), 1, __FILE__, __LINE__)

void test_expect_text(const char *actual, const char *expected, const char *file, int line);
void test_expect_int(long long actual, long long expected, const char *file, int line);

/* The files with tests. */
void test_strings(void);
void test_url(void);
void test_response(void);
void test_stream_response(void);
void test_cookies(void);
void test_language(void);
void test_log(void);
void test_error_page(void);
void test_launcher_icons(void);
void test_site_apps(void);
void test_pages(void);
