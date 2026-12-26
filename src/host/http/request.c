/* SPDX-License-Identifier: MIT */
#include "host/http/request.h"
#include "host/util/strings.h"

void http_request_free(HttpRequest *request) {
  if (!request) {
    return;
  }
  if (request->stream) {
    video_stream_finish(request->stream, 0);
  }
  ihu_free(request->url);
  ihu_free(request->original_url);
  ihu_free(request->method);
  ihu_free(request->headers);
  ihu_free(request->cookies);
  ihu_free(request->body);
  ihu_free(request->response);
  ihu_free(request);
}

int http_request_only_reads(const HttpRequest *request) {
  return str_eq(request->method, "GET") || str_eq(request->method, "HEAD");
}
