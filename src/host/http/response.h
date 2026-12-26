/* SPDX-License-Identifier: MIT
 *
 * Reads HTTP/1.1 answers: what the head says, whether everything has arrived, and the parts
 * ("chunks") in which a server may send a body whose length it does not know yet.
 */
#pragma once

/* What the head of an answer says about the rest. */
typedef struct HttpHead {
  int status; /* 0: this is not HTTP/1 */
  int chunked;
  long long content_length; /* -1: not given; the body goes on until the server closes */
  int keeps_connection;     /* the connection may be used for another request afterwards */
} HttpHead;

/* `head` begins with the status line. The answer to a HEAD request never has a body. */
HttpHead http_parse_head(const char *head, int is_head_request);

/* Follows one answer while it arrives. Set the first two members, the others to 0. */
typedef struct HttpProgress {
  int is_head_request;
  /* Stop after the head when the answer is a video or sound: the media player asks for it again by
   * itself, in portions. */
  int stops_at_media;

  int is_media; /* it was a video or sound, and the rest was not read */
  int head_size;
  HttpHead head;
  unsigned checked; /* the head: bytes without its end; chunks: where the next one begins */
} HttpProgress;

/* Whether the answer has arrived completely. bytes: everything so far, with a zero byte behind it.
 * This is the function that net_exchange (net/net.h) wants; `progress` is an HttpProgress. */
int http_is_complete(char *bytes, unsigned size, void *progress);

/* Joins the chunks of a body in place. Returns the length of the result. A chunk that is not
 * complete is left out. */
unsigned http_join_chunks(char *body, unsigned size);
