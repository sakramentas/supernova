/* SPDX-License-Identifier: MIT
 *
 * Known cases for the cookies, and then noise. This file includes cookies.c instead of being linked
 * with it, so that it can forget the cookies in memory as if the app had been closed.
 */
#include "test.h"
#include "fake_unit.h"
#include "host/http/cookies.c" /* NOLINT(bugprone-suspicious-include) */

#include <stdio.h>

static const char PAGE[] = "https://www.example.com/a/b?x";

/* The site of this address sends a cookie when a person goes there. */
static void site_sets(const char *url, const char *line) {
  cookies_store(url, 0, line, 0);
}

/* A script of the page sets a cookie. */
static void script_sets(const char *url, const char *line) {
  cookies_store(url, url, line, 1);
}

static void expect_cookies(const char *url, const char *page, int for_script,
                           const char *expected) {
  char *header = cookies_header(url, page, for_script);
  expect_text(header, expected);
  ihu_free(header);
}

/* What the site gets when a person goes to this address. */
static void expect_sent(const char *url, const char *expected) {
  expect_cookies(url, 0, 0, expected);
}

static void expect_sent_from(const char *page, const char *url, const char *expected) {
  expect_cookies(url, page, 0, expected);
}

static void expect_script_sees(const char *url, const char *expected) {
  expect_cookies(url, 0, 1, expected);
}

/* The memory is empty afterwards; the file is read again at the next use. */
static void close_app(void) {
  cookies_save(1);
  while (cookies) {
    remove_at(&cookies);
  }
  is_loaded = 0;
}

static void test_scope(void) {
  site_sets(PAGE, "one=1");
  site_sets(PAGE, "two=2; Path=/");
  site_sets(PAGE, "three=3; Domain=example.com; Path=/; HttpOnly\r\nnot this");
  site_sets(PAGE, "four=4; Domain=com; Path=/");
  site_sets(PAGE, "five=5; Domain=other.com; Path=/");
  site_sets(PAGE, "=6");
  site_sets(PAGE, "seven");
  site_sets(PAGE, "wide=x; Path=/a/b/");

  test_case("a page gets back what it has set, but not what it may not set");
  expect_sent(PAGE, "one=1; two=2; three=3");

  test_case("cookies with longer paths come first");
  expect_sent("https://www.example.com/a/b/c", "wide=x; one=1; two=2; three=3");

  test_case("the path /a does not include /ab");
  expect_sent("https://www.example.com/ab", "two=2; three=3");

  test_case("another host of the same domain gets only what is for the whole domain");
  expect_sent("https://api.example.com/", "three=3");

  test_case("the domain itself gets what is for the whole domain");
  expect_sent_from(PAGE, "https://example.com/", "three=3");

  test_case("a host that only ends in the same letters gets nothing");
  expect_sent("https://badexample.com/", "");

  test_case("a script does not see HttpOnly cookies");
  expect_script_sees(PAGE, "one=1; two=2");
}

static void test_other_sites(void) {
  test_case("a request from the page of another site goes without cookies");
  expect_sent_from("https://evil.org/", PAGE, "");

  test_case("a request from another host of the same site goes with cookies");
  expect_sent_from("https://api.example.com/x", PAGE, "one=1; two=2; three=3");

  test_case("http:// gets no cookies");
  expect_sent("http://www.example.com/", "");

  test_case("the port makes no difference");
  expect_sent("https://www.example.com:8443/a", "one=1; two=2; three=3");

  test_case("a request from a page of the browser itself goes without cookies");
  expect_sent_from("app://local/save-site.html", PAGE, "");
}

static void test_country_domains(void) {
  site_sets("https://loja.com.br/", "a=1; Domain=com.br");
  site_sets("https://loja.com.br/", "b=1; Domain=.loja.com.br");

  test_case("nobody can set a cookie for all of com.br");
  expect_sent("https://outra.com.br/", "");

  test_case("a domain below com.br can share cookies with its hosts");
  expect_sent("https://www.loja.com.br/", "b=1");

  test_case("two domains below com.br are two sites");
  expect_sent_from("https://outra.com.br/", "https://www.loja.com.br/", "");
}

static void test_expiry(void) {
  static const char url[] = "https://shop.test/admin";
  test_case("a site without cookies gets none");
  expect_sent(url, "");

  test_case("a cookie whose date has passed is not kept");
  site_sets(url, "s=1; Max-Age=60; Path=/");
  site_sets(url, "e=2; Expires=Sat, 26 Dec 2026 23:59:59 GMT; Path=/");
  site_sets(url, "old=2; Expires=Wed, 21-Oct-15 07:28:00 GMT; Path=/");
  expect_sent("https://shop.test/", "s=1; e=2");

  test_case("a cookie is gone when its time is over");
  fake_unit_advance_clock(61000);
  expect_sent("https://shop.test/", "e=2");

  test_case("a site deletes a cookie with Max-Age=0");
  site_sets("https://shop.test/", "e=; Max-Age=0; Path=/");
  expect_sent("https://shop.test/", "");
}

static void test_protection(void) {
  static const char url[] = "https://h.com/";
  test_case("a script cannot replace an HttpOnly cookie");
  site_sets(url, "h=1; HttpOnly; Path=/");
  script_sets(url, "h=2; Path=/");
  expect_sent(url, "h=1");

  test_case("a script cannot make an HttpOnly cookie");
  script_sets(url, "z=2; HttpOnly");
  expect_script_sees(url, "");

  test_case("names that promise something are taken only if it is true");
  site_sets(url, "__Host-a=1; Path=/");
  site_sets(url, "__Host-b=1; Path=/; Secure");
  site_sets(url, "__Secure-c=1");
  expect_script_sees(url, "__Host-b=1");

  test_case("quotes stay in a value, but do not matter in an attribute");
  site_sets(url, "q=\"a b\"; Path=/; Max-Age=\"100\"");
  expect_script_sees(url, "__Host-b=1; q=\"a b\"");
}

/* The time at which a cookie with this date ends. */
static void expect_date(const char *date, long long expected) {
  char line[100];
  int is_expired = 0;
  snprintf(line, sizeof line, "a=1; Expires=%s", date);
  Cookie *cookie = cookie_parse(line, PAGE, 0, &is_expired);
  expect_int(cookie->expires, expected);
  cookie_free(cookie);
}

static void test_dates(void) {
  test_case("dates are understood in the forms that sites use");
  expect_date("Wed, 21 Oct 2026 07:28:00 GMT", 1792567680000LL);
  expect_date("Thu, 01-Jan-70 00:00:01 GMT", 1000);
  expect_date("Wednesday, 21-oct-26 07:28 GMT", 1792567680000LL);

  test_case("what is not a date does not count");
  expect_date("tomorrow", 0);
  expect_date("99999999999999999999 Jan 99999999999999999999", 0);
}

static void test_file(void) {
  test_case("cookies with a date are there after the app was closed, the others are not");
  cookies_clear();
  site_sets(PAGE, "keep=1; Max-Age=1000; Path=/");
  site_sets(PAGE, "with=app; Path=/");
  close_app();
  expect_sent(PAGE, "keep=1");

  test_case("everything about a cookie survives in the file");
  site_sets(PAGE, "all=1; Max-Age=1000; Path=/a; Domain=example.com; HttpOnly; Secure");
  close_app();
  expect_sent("https://api.example.com/a", "all=1");
  expect_script_sees(PAGE, "keep=1");

  test_case("a file that was damaged does no harm");
  cookies_clear();
  static const char damaged[] = "9999999999999\twww.example.com\t1\n\n\t\t\t\t\t\t\t\n"
                                "9999999999999\twww.example.com\t1\t0\t0\t/\tn\tv";
  files_write(COOKIE_FILE, damaged, sizeof damaged - 1);
  is_loaded = 0;
  expect_sent(PAGE, "n=v");
}

static void test_limit(void) {
  test_case("there are never more than 200 cookies, and those that end first have to go");
  for (int i = 0; i < 400; i++) {
    char line[60];
    snprintf(line, sizeof line, "n%d=1; Max-Age=%d", i, 1000 + i);
    site_sets(PAGE, line);
  }
  expect_int(cookie_count, MAX_COOKIES);
  char *header = cookies_header(PAGE, 0, 0);
  expect(strstr(header, "n399=1") != 0);
  expect(!strstr(header, "n100=1"));
  ihu_free(header);
}

/* Appends some of the parts that lines and addresses consist of. */
static void append_noise(char *text, int parts) {
  static const char *const pieces[] = {
      "a",         "=",          ";",          " ",    "; Path=",
      "; Domain=", "; Expires=", "; Max-Age=", "/",    ".",
      "com",       "example",    "www",        "-",    "99999999999999999999",
      ":",         "Jan",        "\t",         "\r\n", "\"",
      "HttpOnly",  "Secure",     "https://",   "?",    "\xc3\xa9"};
  while (parts--) {
    strcat(text, pieces[rand() % (int)(sizeof pieces / sizeof *pieces)]);
  }
}

/* The address sanitizer watches the ends of all texts, so they are in memory of the right size. */
static void test_noise(void) {
  test_case("no line and no address does any harm");
  srand(7);
  for (int i = 0; i < 200000; i++) {
    char line[320] = "";
    char address[320] = "";
    append_noise(line, rand() % 14);
    strcpy(address, rand() % 4 ? "https://" : "");
    append_noise(address, rand() % 9);
    char *exact_line = strdup(line);
    char *exact_address = strdup(address);
    cookies_store(exact_address, rand() % 3 ? 0 : PAGE, exact_line, rand() % 5 == 0);
    free(cookies_header(exact_address, rand() % 3 ? 0 : PAGE, rand() % 2));
    if (rand() % 997 == 0) {
      close_app();
    }
    free(exact_line);
    free(exact_address);
  }
  cookies_clear();
  expect_int(cookie_count, 0);
}

void test_cookies(void) {
  test_scope();
  test_other_sites();
  test_country_domains();
  test_expiry();
  test_protection();
  test_dates();
  test_file();
  test_limit();
  test_noise();
}
