/* SPDX-License-Identifier: MIT */
#include "test.h"
#include "host/util/strings.h"
#include "host/video/stream_response.h"

/* What the answers write to, in the place of host/video/video_stream.c. */
struct VideoStream {
  int status;
  int size;
  char bytes[200];
};

static struct VideoStream stream;

void video_stream_begin(VideoStream *to, int status, const char *head, int head_size) {
  (void)head;
  (void)head_size;
  to->status = status;
}

int video_stream_write(VideoStream *to, const char *bytes, unsigned size) {
  memcpy(to->bytes + to->size, bytes, size);
  to->size += (int)size;
  return 1;
}

typedef struct Result {
  int last; /* what stream_response_receive returned at last */
  int keeps_connection;
} Result;

/* Receives an answer in portions of `portion` bytes. */
static Result receive(const char *answer, unsigned portion) {
  StreamResponse *response = stream_response_new(&stream);
  unsigned length = (unsigned)str_len(answer);
  Result result = {0, 0};
  memset(&stream, 0, sizeof stream);
  for (unsigned at = 0; at < length && !result.last; at += portion) {
    unsigned size = portion < length - at ? portion : length - at;
    result.last = stream_response_receive(response, answer + at, size);
  }
  result.keeps_connection = stream_response_keeps_connection(response);
  ihu_free(response);
  return result;
}

static void expect_body(const char *answer, const char *body, int result, int keeps_connection) {
  for (unsigned portion = 1; portion <= 64; portion++) {
    Result received = receive(answer, portion);
    expect_text(stream.bytes, body);
    expect_int(received.last, result);
    expect_int(received.keeps_connection, keeps_connection);
  }
}

void test_stream_response(void) {
  test_case("a video arrives in the same way, however it is cut on the way");
  expect_body("HTTP/1.1 206 Partial Content\r\nContent-Length: 6\r\n\r\nabcdef", "abcdef", 1, 1);
  expect_int(stream.status, 206);

  test_case("a video may come in chunks");
  expect_body("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n"
              "3\r\nabc\r\nA ;x\r\n0123456789\r\n0\r\n\r\n",
              "abc0123456789", 1, 1);

  test_case("a video without a length ends with the connection");
  expect_body("HTTP/1.1 200 OK\r\n\r\nabc", "abc", 0, 0);

  test_case("a head that only announces the answer is skipped");
  expect_body("HTTP/1.1 100 Continue\r\nX: a longer head than the next\r\n\r\n"
              "HTTP/1.1 200 OK\r\nContent-Length: 1\r\n\r\na",
              "a", 1, 1);
  expect_int(stream.status, 200);

  test_case("an answer that is not HTTP is given up");
  expect_body("SSH-2.0-x\r\n\r\n\r\n", "", 2, 0);
}
