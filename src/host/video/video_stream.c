/* SPDX-License-Identifier: MIT */
#include "host/video/video_stream.h"
#include "abi/media_api.h"
#include "host/app/files.h"
#include "host/util/queue.h"
#include "host/util/string_builder.h"
#include "host/video/player.h"

/* A stream holds about 3 MB; then the server has to wait. */
enum { BLOCK_SIZE = 64 << 10, BLOCKS = 48, CAPACITY = (BLOCKS - 1) * BLOCK_SIZE };

enum {
  FULL_PAUSE_MS = 20,
  /* How long pages and pictures wait while the buffer of a video is full. */
  OTHERS_WAIT_MS = 1000,
};

enum { STILL_COMING, FINISHED_COMPLETE, FINISHED_CUT };

struct VideoStream {
  int holders; /* 2: the player and the network */
  volatile int is_abandoned;
  volatile int status;
  volatile int finished;   /* STILL_COMING... */
  volatile int can_resume; /* the server gives any part of the file, so we may stop at any time */
  char *url;
  char *request_headers;
  char *volatile response_head; /* there before `status` is set */

  /* The blocks form a ring. A block is allocated when the first byte is written to it and
   * released when the last one has been read. */
  char *volatile blocks[BLOCKS];
  volatile unsigned written;         /* bytes so far */
  volatile unsigned read;            /* bytes so far */
  volatile unsigned blocks_released; /* so far */
};

static Queue orders;

static volatile int others_waiting;

/* One side lets go of the stream. */
static void release(VideoStream *stream) {
  if (__atomic_sub_fetch(&stream->holders, 1, __ATOMIC_ACQ_REL)) {
    return;
  }
  for (int i = 0; i < BLOCKS; i++) {
    ihu_free(stream->blocks[i]);
  }
  ihu_free(stream->url);
  ihu_free(stream->request_headers);
  ihu_free(stream->response_head);
  ihu_free(stream);
}

/* ---- The network's side ---- */

VideoStream *video_stream_take_order(void) {
  return queue_pop(&orders);
}

const char *video_stream_url(const VideoStream *stream) {
  return stream->url;
}

const char *video_stream_headers(const VideoStream *stream) {
  return stream->request_headers;
}

int video_stream_status(const VideoStream *stream) {
  return stream->status;
}

int video_stream_is_abandoned(const VideoStream *stream) {
  return stream->is_abandoned;
}

void video_stream_set_others_waiting(int count) {
  others_waiting = count;
}

void video_stream_finish(VideoStream *stream, int complete) {
  __atomic_store_n(&stream->finished, complete ? FINISHED_COMPLETE : FINISHED_CUT,
                   __ATOMIC_RELEASE);
  player_wake();
  release(stream);
}

void video_stream_begin(VideoStream *stream, int status, const char *head, int length) {
  stream->can_resume = status == 206;
  stream->response_head = str_dup_n(head, length);
  __atomic_store_n(&stream->status, status, __ATOMIC_RELEASE);
  player_wake();
}

/* Makes the next block ready to be written. Waits until the player has read enough. Returns 0 when
 * it makes no sense to go on. */
static int add_block(VideoStream *stream, unsigned number) {
  DWORD start = GetTickCount();
  while (number - __atomic_load_n(&stream->blocks_released, __ATOMIC_ACQUIRE) >= BLOCKS - 1) {
    /* The page has waited long enough. The player asks for the rest again. */
    int must_give_way =
        stream->can_resume && others_waiting && GetTickCount() - start > OTHERS_WAIT_MS;
    if (stream->is_abandoned || must_give_way) {
      return 0;
    }
    Sleep(FULL_PAUSE_MS);
  }
  if (stream->is_abandoned) {
    return 0;
  }
  char *block = ihu_alloc(BLOCK_SIZE);
  stream->blocks[number % BLOCKS] = block;
  return block != 0;
}

int video_stream_write(VideoStream *stream, const char *bytes, unsigned size) {
  while (size) {
    unsigned number = stream->written / BLOCK_SIZE;
    unsigned at = stream->written % BLOCK_SIZE;
    if (!at && !add_block(stream, number)) {
      return 0;
    }
    unsigned part = BLOCK_SIZE - at < size ? BLOCK_SIZE - at : size;
    memcpy(stream->blocks[number % BLOCKS] + at, bytes, part);
    __atomic_store_n(&stream->written, stream->written + part, __ATOMIC_RELEASE);
    bytes += part;
    size -= part;
  }
  player_wake();
  return !stream->is_abandoned;
}

/* ---- The player's side ---- */

/* The fields of the request, with the part of the file that is wanted. */
static char *write_headers(const char *headers, long long from, long long end) {
  unsigned room = (unsigned)str_len(headers) + sizeof "Range: bytes=-\r\n" + 2 * INT64_DIGITS;
  char *buffer = ihu_alloc(room);
  if (!buffer) {
    return 0;
  }
  StringBuilder text = string_builder(buffer, room);
  append(&text, headers);
  if (from || end >= 0) {
    append(&text, "Range: bytes=");
    append_int(&text, from);
    append(&text, "-");
    if (end >= 0) {
      append_int(&text, end - 1);
    }
    append(&text, "\r\n");
  }
  return buffer;
}

/* Fills the stream from a file that came with the app, as if a server had answered. This happens on
 * the player's own thread, so there may not be more than fits: nobody would make room. The player
 * asks for the rest again. */
static void read_local_file(VideoStream *stream, const char *name, long long from, long long end) {
  unsigned size = 0;
  char *bytes = files_read_page(name, &size);
  if (end < 0 || end > size) {
    end = size;
  }
  int fits = end - from <= CAPACITY;
  if (!fits) {
    end = from + CAPACITY;
  }
  if (bytes && from < end) {
    char head[120];
    StringBuilder text = string_builder(head, sizeof head);
    append(&text, "HTTP/1.1 206 OK\r\nContent-Range: bytes ");
    append_int(&text, from);
    append(&text, "-");
    append_int(&text, end - 1);
    append(&text, "/");
    append_int(&text, size);
    append(&text, "\r\n");
    video_stream_begin(stream, 206, head, (int)text.length);
    video_stream_write(stream, bytes + from, (unsigned)(end - from));
  } else {
    static const char not_found[] = "HTTP/1.1 404 no\r\n";
    video_stream_begin(stream, 404, not_found, sizeof not_found - 1);
  }
  ihu_free(bytes);
  video_stream_finish(stream, fits);
}

VideoStream *video_stream_open(const char *url, const char *headers, long long from,
                               long long end) {
  VideoStream *stream = ihu_alloc(sizeof *stream);
  if (!stream) {
    return 0;
  }
  stream->url = str_dup(url);
  stream->request_headers = write_headers(headers, from, end);
  if (!stream->url || !stream->request_headers) {
    stream->holders = 1;
    release(stream);
    return 0;
  }
  stream->holders = 2;
  if (str_starts_with(url, LOCAL_PAGES)) {
    read_local_file(stream, url + sizeof LOCAL_PAGES - 1, from, end);
  } else if (!queue_push(&orders, stream)) {
    video_stream_finish(stream, 0);
  }
  return stream;
}

int video_stream_available(VideoStream *stream, int *status, const char **headers) {
  *status = 0;
  *headers = 0;
  if (!stream) {
    return MEDIA_STREAM_CUT;
  }
  /* `finished` first: whatever was written before it is counted below. */
  int finished = __atomic_load_n(&stream->finished, __ATOMIC_ACQUIRE);
  unsigned unread = __atomic_load_n(&stream->written, __ATOMIC_ACQUIRE) - stream->read;
  *status = __atomic_load_n(&stream->status, __ATOMIC_ACQUIRE);
  if (*status) {
    *headers = stream->response_head;
  }
  if (unread) {
    return (int)unread;
  }
  switch (finished) {
  case FINISHED_COMPLETE:
    return MEDIA_STREAM_END;
  case FINISHED_CUT:
    return MEDIA_STREAM_CUT;
  default:
    return 0;
  }
}

int video_stream_is_finished(const VideoStream *stream) {
  return !stream || __atomic_load_n(&stream->finished, __ATOMIC_ACQUIRE) != STILL_COMING;
}

/* Copies what one block has, `limit` bytes at most. */
static int read_from_block(VideoStream *stream, void *to, unsigned limit) {
  unsigned number = stream->read / BLOCK_SIZE;
  unsigned at = stream->read % BLOCK_SIZE;
  unsigned size = BLOCK_SIZE - at < limit ? BLOCK_SIZE - at : limit;
  memcpy(to, stream->blocks[number % BLOCKS] + at, size);
  stream->read += size;
  if (at + size == BLOCK_SIZE) {
    ihu_free(stream->blocks[number % BLOCKS]);
    stream->blocks[number % BLOCKS] = 0;
    __atomic_add_fetch(&stream->blocks_released, 1, __ATOMIC_RELEASE);
  }
  return (int)size;
}

int video_stream_read(VideoStream *stream, void *to, int bytes, int wait_ms) {
  if (!stream) {
    if (wait_ms) {
      player_sleep((DWORD)wait_ms);
    }
    return 0;
  }
  DWORD start = GetTickCount();
  for (;;) {
    int status;
    const char *headers;
    int available = video_stream_available(stream, &status, &headers);
    if (available > 0) {
      return bytes ? read_from_block(stream, to, (unsigned)(available < bytes ? available : bytes))
                   : 0;
    }
    if (available < 0) {
      return available;
    }
    int left = wait_ms - (int)(GetTickCount() - start);
    if (left <= 0) {
      return 0;
    }
    player_sleep((DWORD)left);
  }
}

void video_stream_close(VideoStream *stream) {
  if (stream) {
    stream->is_abandoned = 1;
    release(stream);
  }
}
