// SPDX-License-Identifier: MIT
#include "check.h"
#include "media/http_headers.h"
#include "media/url.h"
#include "tests.h"

void test_join_url() {
  const std::string base = "https://a.test/tv/list/main.m3u8?token=1/2#top";
  CHECK_EQUAL(join_url(base, "https://b.test/x"), "https://b.test/x");
  CHECK_EQUAL(join_url(base, "//b.test/x"), "https://b.test/x");
  CHECK_EQUAL(join_url(base, "/x/y"), "https://a.test/x/y");
  CHECK_EQUAL(join_url(base, "part1.ts"), "https://a.test/tv/list/part1.ts");
  CHECK_EQUAL(join_url(base, "part1.ts?a=../b"), "https://a.test/tv/list/part1.ts?a=../b");
  CHECK_EQUAL(join_url(base, "?token=3"), "https://a.test/tv/list/main.m3u8?token=3");
  CHECK_EQUAL(join_url(base, "./part1.ts"), "https://a.test/tv/list/part1.ts");
  CHECK_EQUAL(join_url(base, "../part1.ts"), "https://a.test/tv/part1.ts");
  CHECK_EQUAL(join_url(base, "../../../../part1.ts"), "https://a.test/part1.ts");
  // An address without a path
  CHECK_EQUAL(join_url("https://a.test", "part1.ts"), "https://a.test/part1.ts");
  CHECK_EQUAL(join_url("https://a.test?token=1/2", "part1.ts"), "https://a.test/part1.ts");
}

void test_header_value() {
  const char *headers = "HTTP/1.1 206 Partial Content\r\n"
                        "Content-Type:video/mp4\r\n"
                        "content-range:   bytes 0-9/100\r\n"
                        "X-Location: wrong\r\n"
                        "LOCATION: /right\r\n"
                        "Empty:\r\n";
  CHECK_EQUAL(header_value(headers, "content-type"), "video/mp4");
  CHECK_EQUAL(header_value(headers, "content-range"), "bytes 0-9/100");
  CHECK_EQUAL(header_value(headers, "location"), "/right");
  CHECK_EQUAL(header_value(headers, "empty"), "");
  CHECK_EQUAL(header_value(headers, "content"), "");
}
