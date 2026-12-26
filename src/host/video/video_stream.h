/* SPDX-License-Identifier: MIT
 *
 * Some bytes of a video on their way from the network to the media player: a buffer that one
 * thread fills and another one empties.
 *
 * The player places an order with video_stream_open. The request queue takes it and carries it out
 * like every other request (http/request_queue.h). Both sides hold the stream: the player until
 * video_stream_close, the network until video_stream_finish. The memory goes when both have let go
 * of it.
 */
#pragma once

typedef struct VideoStream VideoStream;

/* ---- The player's thread. The functions have the meaning that abi/media_api.h describes for
 * MediaHost.stream_...; a stream may be 0. ---- */

VideoStream *video_stream_open(const char *url, const char *headers, long long from, long long end);
int video_stream_available(VideoStream *stream, int *status, const char **headers);
int video_stream_is_finished(const VideoStream *stream);
int video_stream_read(VideoStream *stream, void *to, int bytes, int wait_ms);
void video_stream_close(VideoStream *stream);

/* ---- The GUI thread ---- */

/* A stream that has been ordered and that nobody has begun to fetch, or 0. */
VideoStream *video_stream_take_order(void);

const char *video_stream_url(const VideoStream *stream);
const char *video_stream_headers(const VideoStream *stream); /* whole lines */

/* The status of the answer, 0 as long as there is none. */
int video_stream_status(const VideoStream *stream);

/* The number of pages and pictures that wait until the network is free again. */
void video_stream_set_others_waiting(int count);

/* Nothing more comes, and the network's side lets go of the stream. complete: that was all of
 * it. */
void video_stream_finish(VideoStream *stream, int complete);

/* ---- The GUI thread and the network's worker thread ---- */

/* The player does not want it any more. */
int video_stream_is_abandoned(const VideoStream *stream);

/* ---- The network's worker thread ---- */

/* The answer begins. head: the status line and the fields, `length` bytes. */
void video_stream_begin(VideoStream *stream, int status, const char *head, int length);

/* Adds bytes, and waits while the buffer is full. Returns 0 when it makes no sense to go on. */
int video_stream_write(VideoStream *stream, const char *bytes, unsigned size);
