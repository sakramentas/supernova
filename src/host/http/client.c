/* SPDX-License-Identifier: MIT */
#include "host/http/client.h"
#include "abi/user_agent.h"
#include "host/app/language.h"
#include "host/http/connection.h"
#include "host/http/response.h"
#include "host/http/url.h"
#include "host/util/string_builder.h"
#include "host/video/stream_response.h"

enum {
  LARGEST_ANSWER = 16 << 20,
  /* Seconds of silence, not for the whole answer. */
  ANSWER_SECONDS = 25,
  VIDEO_SECONDS = 15,
  FIXED_TEXT_SIZE = 400, /* more than everything that is not counted one by one */
};

/* The path as the server gets it: the part after '#' is a place in the page and not its
 * business. */
static void append_path(StringBuilder *text, const char *path) {
  int length = 0;
  while (path[length] && path[length] != '#') {
    length++;
  }
  if (*path != '/') {
    append(text, "/");
  }
  append_bytes(text, path, (unsigned)length);
}

/* The bytes of the request, from ihu_alloc. */
static char *write_request(const HttpRequest *request, unsigned *size) {
  const char *host = connection_host();
  const char *path = url_path(request->url);
  const char *cookies = request->cookies;
  const char *languages = language_accept_value();
  unsigned room = (unsigned)(str_len(request->method) + str_len(path) + str_len(host) +
                             str_len(request->headers) + (cookies ? str_len(cookies) : 0)) +
                  request->body_size + FIXED_TEXT_SIZE;
  char *buffer = ihu_alloc(room);
  if (!buffer) {
    return 0;
  }
  StringBuilder text = string_builder(buffer, room);
  append(&text, request->method);
  append(&text, " ");
  append_path(&text, path);
  append(&text, " HTTP/1.1\r\nHost: ");
  append(&text, host);
  append(&text, "\r\nUser-Agent: ");
  append(&text, request->is_for_desktop_site ? USER_AGENT_DESKTOP : USER_AGENT_MOBILE);
  append(&text, "\r\nAccept: */*\r\n");
  append(&text, "Accept-Language: ");
  append(&text, languages);
  append(&text, "\r\n");
  if (!request->stream) {
    append(&text, "Accept-Encoding: gzip\r\n");
  }
  if (cookies) {
    append(&text, "Cookie: ");
    append(&text, cookies);
    append(&text, "\r\n");
  }
  append(&text, request->headers);
  if (request->body) {
    append(&text, "Content-Length: ");
    append_int(&text, request->body_size);
    append(&text, "\r\n");
  }
  append(&text, "\r\n");
  if (request->body) {
    append_bytes(&text, request->body, request->body_size);
  }
  *size = text.length;
  return buffer;
}

/* Sends the request and hands the answer on to the media player while it comes. */
static int receive_video(HttpRequest *request, const char *text, unsigned size) {
  StreamResponse *response = stream_response_new(request->stream);
  if (!response) {
    return NET_ERROR_NO_MEMORY;
  }
  int error =
      net_stream(connection_tls(), text, size, VIDEO_SECONDS, stream_response_receive, response);
  request->response_size = stream_response_head_size(response);
  if (error || !stream_response_keeps_connection(response)) {
    connection_close();
  }
  ihu_free(response);
  return error;
}

/* Sends the request and collects the whole answer. */
static int receive_answer(HttpRequest *request, const char *text, unsigned size) {
  HttpProgress progress = {
      .is_head_request = str_eq(request->method, "HEAD"),
      .stops_at_media = request->id == REQUEST_FOR_PAGE,
  };
  ihu_free(request->response);
  request->response = 0;
  int error =
      net_exchange(connection_tls(), text, size, ANSWER_SECONDS, LARGEST_ANSWER, http_is_complete,
                   &progress, &request->response, &request->response_size);
  request->status = progress.head.status;
  request->head_size = request->status ? progress.head_size : 0;
  request->is_media = progress.is_media;
  if (error || progress.is_media || !progress.head.keeps_connection) {
    connection_close();
  }
  return error;
}

static int exchange(HttpRequest *request, const char *text, unsigned size) {
  for (int attempt = 0;; attempt++) {
    int was_open = connection_tls() != 0;
    if (!was_open) {
      int error = connection_open(&request->failed_step);
      if (error) {
        return error;
      }
    }
    request->failed_step = STEP_TALK;
    int error =
        request->stream ? receive_video(request, text, size) : receive_answer(request, text, size);
    /* The server may have closed a connection that was open for long. Then it is worth another
     * try. */
    if (request->response_size || !was_open || attempt) {
      return error;
    }
    ihu_log(L"[net] the connection was closed, opening a new one");
  }
}

void http_client_run(HttpRequest *request) {
  unsigned size = 0;
  char *text = write_request(request, &size);
  request->error = text ? exchange(request, text, size) : NET_ERROR_NO_MEMORY;
  ihu_free(text);
  if (request->error && !request->response_size) {
    connection_give_up();
  }
  connection_used();
}
