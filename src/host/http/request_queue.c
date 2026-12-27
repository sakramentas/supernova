/* SPDX-License-Identifier: MIT */
#include "host/http/request_queue.h"
#include "host/app/engine_thread.h"
#include "host/host.h"
#include "host/http/client.h"
#include "host/http/connection.h"
#include "host/http/url.h"
#include "host/util/queue.h"
#include "host/util/strings.h"

static Queue submitted; /* from the engine's thread to the GUI thread */
static Queue answered;  /* from the GUI thread to the engine's thread */

static volatile unsigned page_number; /* written by the engine's thread */

/* The GUI thread's */
static HttpRequest *waiting;
static HttpRequest *current;      /* a worker thread is carrying it out */
static volatile int current_done; /* set by the worker thread when it lets go of it */

int requests_submit(HttpRequest *request) {
  return queue_push(&submitted, request);
}

HttpRequest *requests_take_answered(void) {
  return queue_pop(&answered);
}

unsigned requests_page_number(void) {
  return page_number;
}

void requests_begin_page(void) {
  page_number++;
}

static void append_to_waiting(HttpRequest *request) {
  HttpRequest **end = &waiting;
  while (*end) {
    end = &(*end)->next;
  }
  request->next = 0;
  *end = request;
}

static void hand_over_answer(HttpRequest *request) {
  if (!queue_push(&answered, request)) {
    http_request_free(request);
  }
  engine_thread_wake();
}

static void finish_current(void) {
  if (!current || !__atomic_load_n(&current_done, __ATOMIC_ACQUIRE)) {
    return;
  }
  HttpRequest *request = current;
  VideoStream *stream = request->stream;
  ihu_log(L"[net] %sstatus %d, %u bytes, error %d, %s", stream ? L"video, " : L"",
          stream ? video_stream_status(stream) : request->status, request->response_size,
          request->error, connection_tls() ? L"connection stays" : L"connection closed");
  connection_after_request();
  current = 0;
  current_done = 0;
  if (!stream) {
    hand_over_answer(request);
    return;
  }
  request->stream = 0;
  video_stream_finish(stream, !request->error);
  http_request_free(request);
}

static HttpRequest *request_for_video(VideoStream *stream) {
  HttpRequest *request = ihu_alloc(sizeof *request);
  if (!request) {
    video_stream_finish(stream, 0);
    return 0;
  }
  request->id = REQUEST_FOR_VIDEO;
  request->stream = stream;
  request->url = str_dup(video_stream_url(stream));
  request->method = str_dup("GET");
  request->headers = str_dup(video_stream_headers(stream));
  if (!request->url || !request->method || !request->headers) {
    http_request_free(request);
    return 0;
  }
  return request;
}

static void take_in_new_requests(void) {
  HttpRequest *request;
  while ((request = queue_pop(&submitted))) {
    append_to_waiting(request);
  }
  VideoStream *stream;
  while ((stream = video_stream_take_order())) {
    request = request_for_video(stream);
    if (request) {
      append_to_waiting(request);
    }
  }
  int for_pages = 0;
  for (request = waiting; request; request = request->next) {
    for_pages += !request->stream;
  }
  video_stream_set_others_waiting(for_pages);
}

static int is_abandoned(const HttpRequest *request) {
  if (request->stream) {
    return video_stream_is_abandoned(request->stream);
  }
  return request->id != REQUEST_FOR_PAGE && request->page_number != page_number;
}

static void remove_abandoned(void) {
  HttpRequest **at = &waiting;
  while (*at) {
    HttpRequest *request = *at;
    if (is_abandoned(request)) {
      *at = request->next;
      http_request_free(request);
    } else {
      at = &request->next;
    }
  }
}

/* The unit lets us out to port 443 only. */
static void use_https(HttpRequest *request) {
  if (!str_starts_with(request->url, "http://")) {
    return;
  }
  char *url = url_with_https(request->url);
  if (url) {
    ihu_free(request->url);
    request->url = url;
  }
}

/* A page goes first, then a video, then everything else. Within these, what comes from the host
 * that the connection leads to goes first. Otherwise they go in turn. */
static int priority_of(const HttpRequest *request) {
  char host[URL_HOST_SIZE];
  int priority = 0;
  if (request->stream) {
    priority = 2;
  } else if (request->id == REQUEST_FOR_PAGE) {
    priority = 4;
  }
  url_host(request->url, host);
  return priority + (host[0] && connection_leads_to(host));
}

static HttpRequest *take_most_important(void) {
  HttpRequest **best = 0;
  int best_priority = -1;
  for (HttpRequest **at = &waiting; *at; at = &(*at)->next) {
    use_https(*at);
    int priority = priority_of(*at);
    if (priority > best_priority) {
      best_priority = priority;
      best = at;
    }
  }
  if (!best) {
    return 0;
  }
  HttpRequest *request = *best;
  *best = request->next;
  request->next = 0;
  return request;
}

static DWORD carry_out(void *request) {
  http_client_run(request);
  __atomic_store_n(&current_done, 1, __ATOMIC_RELEASE);
  return 0;
}

static void start(HttpRequest *request) {
  char host[URL_HOST_SIZE];
  if (!url_host(request->url, host)) {
    connection_drop();
    request->error = REQUEST_ERROR_BAD_ADDRESS;
    if (request->stream) {
      http_request_free(request);
    } else {
      hand_over_answer(request);
    }
    return;
  }
  if (!connection_leads_to(host)) {
    connection_switch_to(host);
  }
  current = request;
  if (!host_thread_start(carry_out, request)) {
    request->error = NET_ERROR_NO_MEMORY;
    current_done = 1;
  }
}

void requests_poll(int may_begin) {
  finish_current();
  take_in_new_requests();
  if (current || !may_begin) {
    return;
  }
  if (!waiting) {
    connection_drop_if_idle();
    return;
  }
  remove_abandoned();
  HttpRequest *next = take_most_important();
  if (next) {
    start(next);
  }
}
