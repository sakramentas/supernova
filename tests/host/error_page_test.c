/* SPDX-License-Identifier: MIT */
#include "test.h"
#include "fake_unit.h"
#include "host/app/error_page.h"
#include "host/version.h"

#include <string.h>

static char page[ERROR_PAGE_SIZE];

static const NetTrace TRACE = {
    .asked = 111,
    .answer = 0,
    .own = 0,
    .all = NET_UNTRIED,
    .sockets = 0,
    .lookup = 0,
    .found = 2,
    .tried = 2,
    .connect = 10060,
};

static void write_page(char *url, int step, int error) {
  HttpRequest request = {.url = url, .failed_step = step, .error = error};
  unsigned length = error_page_write(&request, &TRACE, page);
  expect_int(length, (long long)strlen(page));
}

static void expect_on_page(const char *text) {
  expect(strstr(page, text) != 0);
}

void test_error_page(void) {
  test_case("the error page has every number that is needed to find the reason");
  write_page("https://a.example/", STEP_CONNECT, -10060);
  /* build/tests/unit/HDD3/error-page.html, to look at it in a browser */
  fake_unit_put("\\HDD3\\error-page.html", page, (unsigned)strlen(page));
  expect_on_page(SUPERNOVA_VERSION " | step 3 error -10060 | car 111 answer 0 | rule 0 / -99 | "
                                   "sockets 0 | name 0, 2 addresses | tried 2: 10060</p>");
  expect_on_page("the site did not answer");

  test_case("the error page tells a wrong date from a certificate that is not trusted");
  write_page("https://a.example/", STEP_TALK, 54);
  expect_on_page("The date of the car");
  write_page("https://a.example/", STEP_TALK, 62);
  expect_on_page("(certificate)");

  test_case("the error page does not ask for another try when the car is in the way");
  write_page("https://a.example/", STEP_CONNECT, -10013);
  expect_on_page("not about the signal");
  expect(!strstr(page, "try again"));

  test_case("an address cannot bring HTML into the error page");
  write_page("https://a.example/<script>'", STEP_NAME, -11001);
  expect(!strstr(page, "<script"));

  test_case("a very long address leaves room for the numbers");
  static char url[6000] = "https://a.example/";
  memset(url + 18, 'a', sizeof url - 19);
  write_page(url, STEP_NAME, -11001);
  expect_on_page("tried 2: 10060</p>");

  test_case("the page after a failure says what happened, where, and that one may try again");
  unsigned length = error_page_write_failure(ENGINE_NO_MEMORY, "https://a.example/<b>",
                                             "0.0.0 | out of memory", page);
  expect_int(length, (long long)strlen(page));
  fake_unit_put("\\HDD3\\failure-page.html", page, length);
  expect_on_page("https://a.example/b>");
  expect_on_page("more memory");
  expect_on_page("round arrow");
  expect_on_page("0.0.0 | out of memory</p>");

  test_case("a page of our own has no address that means something to a person");
  error_page_write_failure(ENGINE_ERROR, "app://local/home.html", "", page);
  expect(!strstr(page, "app://"));
}
