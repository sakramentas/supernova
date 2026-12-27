/* SPDX-License-Identifier: MIT
 *
 * The interface between the media player (src/media, with FFmpeg behind it) and the program
 * around it. The player has a thread of its own, so a slow page does not hold up a video and a
 * video does not hold up the page.
 *
 * All times are whole milliseconds. The clock of everything is the sound: the number of samples
 * that have left the loudspeaker.
 *
 * The order of the members is the binary interface: append, never reorder.
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* EngineHost.abort and MediaHost.abort */
enum {
  ABORT_ERROR = 1,
  ABORT_NO_MEMORY, /* it wanted more memory than there is */
};

/* What the player needs from the host. */
typedef struct MediaHost {
  /* The first seven are the same as in EngineHost: src/platform/syscalls.c serves both programs. */
  void *(*alloc)(unsigned bytes);
  void (*release)(void *memory);
  void (*log)(const char *text);
  unsigned (*ticks)(void);
  void (*utc)(long long *ms_since_1970);
  void (*random)(void *to, unsigned bytes);
  void (*abort)(int reason);

  /* Network. stream_open only places an order for the bytes from..end (end is the first byte
   * that is not wanted; -1 means everything; 0 and -1 together send no Range header). Bytes are
   * kept until they are read. There is room for a few MB, then the server has to wait. */
  void *(*stream_open)(const char *url, const char *headers, long long from, long long end);
  /* The number of bytes that can be read now, MEDIA_STREAM_END when all have been read, or
   * MEDIA_STREAM_CUT when some are missing. *status and *headers stay 0 until the answer
   * begins. */
  int (*stream_available)(void *stream, int *status, const char **headers);
  /* 1 when nothing more comes: what is there is all. */
  int (*stream_finished)(void *stream);
  /* Returns the number of bytes read, 0 if none came in wait_ms, or MEDIA_STREAM_... */
  int (*stream_read)(void *stream, void *to, int bytes, int wait_ms);
  void (*stream_close)(void *stream);
  /* 1 when a new command waits that makes the present work pointless. */
  int (*interrupted)(void);

  /* Sound: 16 bits, stereo, interleaved. audio_open resets the clock to sample 0 and leaves it
   * paused. rate 0: no sound, only the clock, at 48000 per second. */
  void (*audio_open)(int rate);
  /* The number of samples that can be written now. */
  int (*audio_space)(void);
  void (*audio_write)(const short *stereo, int samples);
  void (*audio_run)(int on);
  /* Samples that have been heard. May be called on any thread. */
  unsigned (*audio_played)(void);

  /* The language that a person has chosen, such as "pt-BR", or "". The sound of a video may come
   * in several. */
  const char *(*language)(void);
} MediaHost;

enum { MEDIA_STREAM_END = -1, MEDIA_STREAM_CUT = -2 };

/* One picture, as planar YUV 4:2:0. */
typedef struct MediaFrame {
  const unsigned char *plane[3]; /* Y, U, V; U and V have half the size */
  int stride[2];                 /* of Y; of U and V */
  int width, height;
  int chroma_width, chroma_height;
  int bt709;      /* the colours follow BT.709, not BT.601 */
  int full_range; /* luma uses 0..255, not 16..235 */
  unsigned due;   /* on the player's clock */
  unsigned number;
} MediaFrame;

/* MediaState.error, with the numbers of HTML's MediaError */
enum { MEDIA_ERROR_NETWORK = 2, MEDIA_ERROR_DECODE = 3, MEDIA_ERROR_UNSUPPORTED = 4 };

/* MediaState.ready */
enum { MEDIA_READY_NOTHING, MEDIA_READY_METADATA, MEDIA_READY_PLAYABLE };

typedef struct MediaState {
  int serial; /* the one given to open() */
  int ready;
  int playing; /* as wanted, even while it waits */
  int waiting; /* it would play, but the network is slow */
  int ended;
  int error;
  int width, height;
  int duration; /* -1: no end, a live stream */
  int time;
  int buffered;
  int has_audio, has_video;
  int seeks;      /* how many have been carried out */
  int held;       /* stands because of MEDIA_SET_HELD, and will go on by itself */
  int dropped;    /* pictures that came too late to be shown */
  int skip_level; /* how much the decoder leaves out to keep up: 0 nothing .. 3 */
} MediaState;

/* MediaApi.command */
enum {
  MEDIA_PLAY = 1,
  MEDIA_PAUSE,
  MEDIA_SEEK,        /* value: milliseconds */
  MEDIA_SET_VISIBLE, /* value 0: nobody sees the pictures */
  MEDIA_CLOSE,
  MEDIA_SET_LOOP,
  MEDIA_SET_HELD, /* value 1: pauses, because somebody else has the loudspeakers, such as a call.
                     value 0: goes on, unless it has got another order since then */
};

/* What the player offers to the host. */
typedef struct MediaApi {
  /* use_neon: the processor's vector instructions may be used. */
  void (*start)(int use_neon);
  void (*open)(const char *url, const char *headers, int serial);
  void (*command)(int command, int value);
  /* Does a little work. Returns the milliseconds until there is more to do. */
  int (*step)(void);
  void (*state)(MediaState *state);
  /* The picture that is due, or 0. One other thread may call this; the picture stays valid until
   * its next call. */
  const MediaFrame *(*frame)(void);
} MediaApi;

#ifdef __cplusplus
}
#endif
