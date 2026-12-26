/* SPDX-License-Identifier: MIT */
#include "test.h"
#include "host/http/response.h"
#include "host/util/strings.h"

#include <stdlib.h>

/* Gives an answer to http_is_complete byte by byte, each time in memory of exactly the right size,
 * so that a read beyond the end is noticed. Returns after how many bytes it is complete, or -1. */
static int complete_after(const char *answer, HttpProgress *progress) {
  int length = str_len(answer);
  for (int size = 1; size <= length; size++) {
    char *bytes = calloc(1, (size_t)size + 1);
    memcpy(bytes, answer, (size_t)size);
    int is_complete = http_is_complete(bytes, (unsigned)size, progress);
    expect(!memcmp(bytes, answer, (size_t)size));
    free(bytes);
    if (is_complete) {
      return size;
    }
  }
  return -1;
}

static void expect_complete_after(const char *head, const char *body, int body_size) {
  char answer[1000];
  HttpProgress progress = {0};
  strcpy(answer, head);
  strcat(answer, body);
  int size = complete_after(answer, &progress);
  expect_int(size, body_size < 0 ? -1 : str_len(head) + body_size);
}

static const char *joined(const char *chunks) {
  static char body[200];
  strcpy(body, chunks);
  body[http_join_chunks(body, (unsigned)strlen(chunks))] = 0;
  return body;
}

static void test_head(void) {
  test_case("a head says how the body ends and whether the connection stays");
  HttpHead head = http_parse_head("HTTP/1.1 200 OK\r\nContent-Length: 12\r\n", 0);
  expect_int(head.status, 200);
  expect_int(head.content_length, 12);
  expect(head.keeps_connection);
  expect(!http_parse_head("HTTP/1.1 200 OK\r\nContent-Length: 1\r\nConnection: Close\r\n", 0)
              .keeps_connection);
  expect(!http_parse_head("HTTP/1.0 200 OK\r\nContent-Length: 1\r\n", 0).keeps_connection);
  expect(!http_parse_head("HTTP/1.1 200 OK\r\n", 0).keeps_connection);

  test_case("something else than HTTP/1 has no status");
  expect_int(http_parse_head("SSH-2.0-OpenSSH\r\n", 0).status, 0);
  expect_int(http_parse_head("HTTP/1.1\r\n", 0).status, 0);
}

static void test_completeness(void) {
  test_case("an answer is complete when its length has arrived");
  expect_complete_after("HTTP/1.1 200 OK\r\nContent-Length: 3\r\n\r\n", "abcd", 3);

  test_case("an answer without a length ends with the connection");
  expect_complete_after("HTTP/1.1 200 OK\r\n\r\n", "abc", -1);

  test_case("chunks end with a chunk of size zero");
  expect_complete_after("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n",
                        "3\r\nabc\r\nA;x=y\r\n0123456789\r\n0\r\n\r\n", 32);

  test_case("fields behind the last chunk belong to the answer");
  expect_complete_after("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n",
                        "1\r\na\r\n0\r\nExpires: 0\r\n\r\n", 23);

  test_case("the answers 204 and 304 have no body, whatever their head says");
  expect_complete_after("HTTP/1.1 304 Not Modified\r\nTransfer-Encoding: chunked\r\n\r\n", "", 0);
  expect_complete_after("HTTP/1.1 204 No Content\r\nContent-Length: 5\r\n\r\n", "", 0);

  test_case("the answer to HEAD has no body");
  HttpProgress head_request = {.is_head_request = 1};
  expect(complete_after("HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\n", &head_request) > 0);

  test_case("the body of a video is not read when a page is wanted");
  HttpProgress video = {.stops_at_media = 1};
  expect(complete_after("HTTP/1.1 200 OK\r\nContent-Type: Video/MP4\r\n\r\n", &video) > 0);
  expect(video.is_media);
  HttpProgress playlist = {.stops_at_media = 1};
  complete_after("HTTP/1.1 200 OK\r\nContent-Type: application/x-mpegURL; charset=UTF-8\r\n\r\n",
                 &playlist);
  expect(playlist.is_media);
}

static void test_chunks(void) {
  test_case("chunks are joined in place");
  expect_text(joined("3\r\nabc\r\na\r\n0123456789\r\n0\r\n\r\n"), "abc0123456789");

  test_case("a size may have spaces and extensions behind it");
  expect_text(joined("3  \r\nabc\r\n1;name=1f\r\nd\r\n0\r\n\r\n"), "abcd");

  test_case("a chunk that has not arrived completely is left out");
  expect_text(joined("3\r\nabc\r\n5\r\nde"), "abc");
  expect_text(joined("FFFFFFFFFF\r\nabc"), "");
}

void test_response(void) {
  test_head();
  test_completeness();
  test_chunks();
}
