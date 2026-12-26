/* SPDX-License-Identifier: MIT */
#include "host/video/stream_response.h"
#include "host/http/response.h"
#include "host/util/strings.h"

enum { MORE_IS_WANTED = 0, IS_COMPLETE = 1, STOP = 2 };

enum { LARGEST_CHUNK = 1 << 30 };

typedef enum {
  IN_HEAD,
  IN_BODY,          /* a body with a known length, or one that ends with the connection */
  IN_CHUNK_SIZE,    /* the hexadecimal number before a chunk */
  AFTER_CHUNK_SIZE, /* the rest of that line */
  IN_CHUNK,         /* the bytes of a chunk */
  AFTER_CHUNK,      /* the line break behind a chunk */
  AFTER_LAST_CHUNK, /* the empty line at the very end */
  COMPLETE,
} State;

struct StreamResponse {
  VideoStream *stream;
  State state;
  int keeps_connection;
  long long left; /* of the body or the chunk; -1: until the server closes */
  unsigned head_size;
  char head[8 << 10]; /* always with a zero byte behind it */
};

StreamResponse *stream_response_new(VideoStream *stream) {
  StreamResponse *response = ihu_alloc(sizeof *response);
  if (response) {
    response->stream = stream;
  }
  return response;
}

unsigned stream_response_head_size(const StreamResponse *response) {
  return response->head_size;
}

int stream_response_keeps_connection(const StreamResponse *response) {
  return response->state == COMPLETE && response->keeps_connection;
}

static int complete(StreamResponse *response) {
  response->state = COMPLETE;
  return IS_COMPLETE;
}

/* Copies bytes to the head until it is complete. Returns how many were used. */
static unsigned collect_head(StreamResponse *response, const char *bytes, unsigned size,
                             int *is_complete) {
  unsigned used = 0;
  *is_complete = 0;
  while (used < size && response->head_size + 1 < sizeof response->head) {
    response->head[response->head_size++] = bytes[used++];
    if (response->head_size >= 4 &&
        !memcmp(response->head + response->head_size - 4, "\r\n\r\n", 4)) {
      *is_complete = 1;
      break;
    }
  }
  return used;
}

/* Finds out what follows a complete head. */
static int begin_body(StreamResponse *response) {
  HttpHead head = http_parse_head(response->head, 0);
  if (head.status < 200) {
    /* 1xx announces that the answer is still to come. */
    memset(response->head, 0, response->head_size);
    response->head_size = 0;
    return head.status ? MORE_IS_WANTED : STOP;
  }
  response->keeps_connection = head.keeps_connection;
  response->state = head.chunked ? IN_CHUNK_SIZE : IN_BODY;
  response->left = head.chunked ? 0 : head.content_length;
  video_stream_begin(response->stream, head.status, response->head, (int)response->head_size);
  return response->state == IN_BODY && !response->left ? complete(response) : MORE_IS_WANTED;
}

static int receive_head(StreamResponse *response, const char *bytes, unsigned size,
                        unsigned *used) {
  while (*used < size && response->state == IN_HEAD) {
    int is_complete;
    *used += collect_head(response, bytes + *used, size - *used, &is_complete);
    if (!is_complete) {
      int is_full = response->head_size + 1 >= sizeof response->head;
      return is_full ? STOP : MORE_IS_WANTED;
    }
    int result = begin_body(response);
    if (result != MORE_IS_WANTED) {
      return result;
    }
  }
  return MORE_IS_WANTED;
}

/* Bytes of the body or of a chunk. */
static int receive_data(StreamResponse *response, const char *bytes, unsigned size,
                        unsigned *used) {
  unsigned part = size - *used;
  if (response->left >= 0 && response->left < part) {
    part = (unsigned)response->left;
  }
  if (!video_stream_write(response->stream, bytes + *used, part)) {
    return STOP;
  }
  *used += part;
  if (response->left < 0) {
    return MORE_IS_WANTED;
  }
  response->left -= part;
  if (response->left) {
    return MORE_IS_WANTED;
  }
  if (response->state == IN_BODY) {
    return complete(response);
  }
  response->state = AFTER_CHUNK;
  return MORE_IS_WANTED;
}

/* One character of the lines around the chunks. */
static int receive_framing(StreamResponse *response, char c) {
  int is_line_end = c == '\n';
  switch (response->state) {
  case IN_CHUNK_SIZE:
    if (hex_digit(c) >= 0) {
      response->left = response->left * 16 + hex_digit(c);
      return response->left > LARGEST_CHUNK ? STOP : MORE_IS_WANTED;
    }
    response->state = AFTER_CHUNK_SIZE;
    /* fall through */
  case AFTER_CHUNK_SIZE:
    if (is_line_end) {
      response->state = response->left ? IN_CHUNK : AFTER_LAST_CHUNK;
    }
    return MORE_IS_WANTED;
  case AFTER_CHUNK:
    if (is_line_end) {
      response->state = IN_CHUNK_SIZE;
    }
    return MORE_IS_WANTED;
  default: /* AFTER_LAST_CHUNK */
    if (c == '\r') {
      return MORE_IS_WANTED;
    }
    if (!is_line_end) {
      /* More fields may follow. Nobody wants them, so the connection is not used again. */
      response->keeps_connection = 0;
    }
    return complete(response);
  }
}

int stream_response_receive(void *response_, const char *bytes, unsigned size) {
  StreamResponse *response = response_;
  unsigned used = 0;
  int result = receive_head(response, bytes, size, &used);
  while (result == MORE_IS_WANTED && used < size) {
    if (response->state == IN_BODY || response->state == IN_CHUNK) {
      result = receive_data(response, bytes, size, &used);
    } else {
      result = receive_framing(response, bytes[used++]);
    }
  }
  return result;
}
