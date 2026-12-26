/* SPDX-License-Identifier: MIT
 *
 * Sends requests over a safe connection and receives the answers; see net.h.
 */
#include "host/net/tls.h"

enum { FIRST_BUFFER = 32 << 10, STREAM_BUFFER = 16 << 10 };

static void send_request(NetConnection *connection, const char *request, unsigned bytes,
                         unsigned silence_s) {
  tls_allow_silence(connection, silence_s);
  connection->wire.timed_out = 0;
  /* Errors need no look here: BearSSL keeps them, and the first read fails. */
  br_sslio_write_all(&connection->stream, request, bytes);
  br_sslio_flush(&connection->stream);
}

/* Moves the answer to a buffer of twice the size. Returns 0 if there is no memory. */
static int grow_buffer(char **buffer, unsigned *capacity) {
  char *larger = ihu_alloc(*capacity * 2 + 1);
  if (!larger) {
    return 0;
  }
  memcpy(larger, *buffer, *capacity);
  ihu_free(*buffer);
  *buffer = larger;
  *capacity *= 2;
  return 1;
}

int net_exchange(NetConnection *connection, const char *request, unsigned request_bytes,
                 unsigned silence_s, unsigned max_bytes,
                 int (*is_complete)(char *answer, unsigned bytes, void *arg), void *arg,
                 char **answer, unsigned *answer_bytes) {
  unsigned capacity = FIRST_BUFFER;
  unsigned bytes = 0;
  int complete = 0;
  int out_of_memory = 0;
  *answer_bytes = 0;
  *answer = 0;
  char *buffer = ihu_alloc(capacity + 1); /* one more for the 0 at the end */
  if (!buffer) {
    return NET_ERROR_NO_MEMORY;
  }

  send_request(connection, request, request_bytes, silence_s);
  while (!complete) {
    if (bytes == capacity && (capacity >= max_bytes || !grow_buffer(&buffer, &capacity))) {
      out_of_memory = 1;
      break;
    }
    int received = br_sslio_read(&connection->stream, buffer + bytes, capacity - bytes);
    if (received <= 0) {
      break;
    }
    if (bytes == 0) {
      tls_remember_session(connection);
    }
    bytes += (unsigned)received;
    buffer[bytes] = 0;
    /* The limit is for silence: a big script over a weak signal takes long. */
    tls_allow_silence(connection, silence_s);
    complete = is_complete(buffer, bytes, arg);
  }

  *answer = buffer;
  *answer_bytes = bytes;
  if (complete) {
    return 0;
  }
  if (connection->wire.timed_out) {
    return NET_ERROR_TIMEOUT;
  }
  if (out_of_memory) {
    return NET_ERROR_NO_MEMORY;
  }
  return br_ssl_engine_last_error(&connection->client.eng);
}

int net_stream(NetConnection *connection, const char *request, unsigned request_bytes,
               unsigned silence_s, int (*take)(void *arg, const char *bytes, unsigned count),
               void *arg) {
  static char buffer[STREAM_BUFFER]; /* only one thread at a time is here, see net.h */

  enum { MORE, WAS_ALL, STOP } verdict = MORE;

  int is_first = 1;
  send_request(connection, request, request_bytes, silence_s);
  while (verdict == MORE) {
    int received = br_sslio_read(&connection->stream, buffer, sizeof buffer);
    if (received <= 0) {
      break;
    }
    if (is_first) {
      is_first = 0;
      tls_remember_session(connection);
    }
    verdict = take(arg, buffer, (unsigned)received);
    /* Only now, because take waits when the player has enough for the moment. */
    tls_allow_silence(connection, silence_s);
  }

  if (verdict == WAS_ALL) {
    return 0;
  }
  if (verdict != MORE) {
    return NET_ERROR_STOPPED;
  }
  if (connection->wire.timed_out) {
    return NET_ERROR_TIMEOUT;
  }
  int error = br_ssl_engine_last_error(&connection->client.eng);
  return error ? error : NET_ERROR_CLOSED;
}
