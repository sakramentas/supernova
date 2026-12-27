/* SPDX-License-Identifier: MIT
 *
 * One request to a web site, on its way through three threads: the engine's thread makes it, the
 * GUI thread puts it into the queue (request_queue.h), a worker thread carries it out (client.h)
 * and the engine's thread gets it back with the answer. At any time it belongs to one of them.
 */
#pragma once

#include "host/video/video_stream.h"

/* HttpRequest.id. Positive numbers come from the engine. */
enum {
  REQUEST_FOR_VIDEO = -1, /* bytes for the media player; they go to `stream` */
  REQUEST_FOR_PAGE = 0,   /* a new page; the engine knows it by its serial */
};

/* HttpRequest.failed_step: how far it came. These numbers are on the error page (error_page.h) and
 * in docs/contributing/troubleshooting.md, so they must keep their meaning. */
enum {
  STEP_START = 0,   /* nothing was sent: no memory, or the address is none */
  STEP_SOCKETS = 1, /* the unit has no sockets for us */
  STEP_NAME = 2,    /* looking up the address of the host */
  STEP_CONNECT = 3, /* connecting to that address */
  STEP_TALK = 4,    /* the greeting of TLS, the request and the answer */
};

/* HttpRequest.error, besides the errors of net/net.h and BearSSL. */
enum { REQUEST_ERROR_BAD_ADDRESS = -2 };

typedef struct HttpRequest {
  struct HttpRequest *next; /* in the list of the waiting ones */

  int id;               /* the engine's number for it, or REQUEST_FOR_... */
  int serial;           /* of a page */
  unsigned page_number; /* the page that asks: requests_page_number() */
  int is_for_desktop_site;
  int store_in_cache; /* the answer may be kept for the next time */
  int redirects;      /* how many have been followed */

  /* Texts are never 0, except body and cookies. `headers` are whole lines. */
  char *url;
  char *original_url; /* before redirects: the name under which the cache keeps the answer */
  char *method;
  char *headers;
  char *cookies;
  char *body;
  unsigned body_size;
  VideoStream *stream; /* of a request for a video */

  /* The answer. */
  char *response;         /* the head and the body as they came, with a zero byte behind them */
  unsigned response_size; /* for a video the size of the head */
  int head_size;          /* the part of `response` before the body; 0: the head is not complete */
  int status;             /* 0: there was no answer, or no complete head */
  int is_media;           /* it is a video or sound; only the head was read */
  int error; /* 0, or why it is not complete: negative before TLS began, positive after that */
  int failed_step;
} HttpRequest;

/* Releases the request with everything that it holds. 0 is allowed. */
void http_request_free(HttpRequest *request);

/* GET or HEAD: the request changes nothing at the server and carries no data. */
int http_request_only_reads(const HttpRequest *request);
