/* SPDX-License-Identifier: MIT
 *
 * Reads the answer to a request for a video while it arrives, and passes the body on to a
 * VideoStream without ever holding it as a whole. For answers that are collected first see
 * http/response.h.
 *
 * Only the network's worker thread uses it.
 */
#pragma once

#include "host/video/video_stream.h"

typedef struct StreamResponse StreamResponse;

/* The caller releases it with ihu_free. Returns 0 when there is no memory. */
StreamResponse *stream_response_new(VideoStream *stream);

/* Takes the next bytes. This is the function that net_stream (net/net.h) wants; `response` is a
 * StreamResponse. Returns 0 when more is wanted, 1 when that was all of it, 2 when it makes no
 * sense to go on. */
int stream_response_receive(void *response, const char *bytes, unsigned size);

/* The bytes of the head that have arrived. 0: there was no answer at all. */
unsigned stream_response_head_size(const StreamResponse *response);

/* Whether the answer is complete and the connection may be used for another request. */
int stream_response_keeps_connection(const StreamResponse *response);
