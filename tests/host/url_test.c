/* SPDX-License-Identifier: MIT */
#include "test.h"
#include "host/http/url.h"
#include "host/util/strings.h"

static const char *host_of(const char *url) {
  static char host[URL_HOST_SIZE];
  url_host(url, host);
  return host;
}

static void expect_follow(const char *base, const char *location, const char *expected) {
  char *url = url_follow(base, location, str_len(location));
  expect_text(url, expected);
  ihu_free(url);
}

void test_url(void) {
  test_case("the host of an address has neither its port nor its path");
  expect_text(host_of("https://a.example:8443/x?y"), "a.example");
  expect_text(host_of("https://a.example?y"), "a.example");
  expect_text(host_of("https://a.example#y"), "a.example");

  test_case("only https:// addresses have a host");
  expect_text(host_of("http://a.example/"), "");
  expect_text(host_of("app://local/x"), "");

  test_case("a host that is too long is none");
  char url[400] = "https://";
  memset(url + 8, 'a', 300);
  expect_text(host_of(url), "");

  test_case("the path begins behind the host and the port");
  expect_text(url_path("https://a.example:1/x?y"), "/x?y");
  expect_text(url_path("https://a.example?y"), "?y");
  expect_text(url_path("https://a.example"), "");

  test_case("the origin is the host and the port");
  expect(url_same_origin("https://a.example/x", "https://a.example/y"));
  expect(!url_same_origin("https://a.example/", "https://a.example:444/"));
  expect(!url_same_origin("https://a.example/", "https://a.example.org/"));

  test_case("a redirect may be a whole address, a host, a path or a file");
  expect_follow("https://a.example/x/y?z", "https://b.example/", "https://b.example/");
  expect_follow("https://a.example/x/y?z", "//b.example/n", "https://b.example/n");
  expect_follow("https://a.example/x/y?z", "/n", "https://a.example/n");
  expect_follow("https://a.example/x/y?z", "n", "https://a.example/x/n");
  expect_follow("https://a.example", "n", "https://a.example/n");

  test_case("a redirect to http:// goes to https://");
  expect_follow("https://a.example/", "http://b.example/n", "https://b.example/n");

  test_case("the part behind '#' does not belong to the base of a redirect");
  expect_follow("https://a.example#x/y", "n", "https://a.example/n");
}
