/* SPDX-License-Identifier: MIT
 *
 * See loudspeaker.h.
 */
#include "host/audio/loudspeaker.h"

#include "host/system/library.h"

/* ---- as in mmsystem.h ---- */

enum { WAVE_FORMAT_PCM = 1, WHDR_DONE = 1, WHDR_PREPARED = 2 };

typedef struct WaveHeader {
  short *data;
  DWORD bytes;
  DWORD recorded;
  DWORD samples; /* a field for the program's own use */
  DWORD flags;
  DWORD loops;
  void *next;
  DWORD reserved;
} WaveHeader;

typedef struct WaveFormat {
  unsigned short tag;
  unsigned short channels;
  DWORD samples_per_second;
  DWORD bytes_per_second;
  unsigned short bytes_per_sample;
  unsigned short bits;
  unsigned short extra_bytes;
} WaveFormat;

_Static_assert(sizeof(WaveHeader) == 32, "as in mmsystem.h");

static struct {
  int (*open)(HANDLE *device, unsigned id, const WaveFormat *, DWORD, DWORD, DWORD);
  int (*prepare)(HANDLE, WaveHeader *, unsigned size);
  int (*write)(HANDLE, WaveHeader *, unsigned size);
  int (*unprepare)(HANDLE, WaveHeader *, unsigned size);
  int (*reset)(HANDLE);
  int (*close)(HANDLE);
} wave;

/* ---- the device ---- */

enum {
  BYTES_PER_SAMPLE = 4,
  STUCK_MS = 3000,
  RETURN_TRIES = 40, /* so often we look whether the device has given its blocks back... */
  RETURN_WAIT_MS = 5 /* ...with this pause */
};

static HANDLE device;
static int device_rate;

static short samples[LOUDSPEAKER_BLOCKS][LOUDSPEAKER_BLOCK_SAMPLES * 2];
static WaveHeader headers[LOUDSPEAKER_BLOCKS];

/* These only count upwards; the block with the number n is in the place n % LOUDSPEAKER_BLOCKS. */
static unsigned first_queued;
static unsigned next_free;
static DWORD first_began_at; /* when the device began with the block first_queued */

static int load_functions(void) {
  static const LibraryFunction functions[] = {
      {&wave.open, L"waveOutOpen"},   {&wave.prepare, L"waveOutPrepareHeader"},
      {&wave.write, L"waveOutWrite"}, {&wave.unprepare, L"waveOutUnprepareHeader"},
      {&wave.reset, L"waveOutReset"}, {&wave.close, L"waveOutClose"},
  };
  static int loaded;
  if (!loaded) {
    loaded = LIBRARY_LOAD(L"sound", L"coredll.dll", functions) == LIBRARY_COMPLETE;
  }
  return loaded;
}

int loudspeaker_open(int rate, unsigned device_number) {
  if (!load_functions()) {
    return 0;
  }
  const WaveFormat format = {
      .tag = WAVE_FORMAT_PCM,
      .channels = 2,
      .samples_per_second = (DWORD)rate,
      .bytes_per_second = (DWORD)rate * BYTES_PER_SAMPLE,
      .bytes_per_sample = BYTES_PER_SAMPLE,
      .bits = 16,
  };
  int error = wave.open(&device, device_number, &format, 0, 0, 0);
  ihu_log(L"[sound] open, device %d, %d a second: %d", device_number, rate, error);
  if (error) {
    device = 0;
    return 0;
  }
  device_rate = rate;
  memset(headers, 0, sizeof headers);
  first_queued = 0;
  next_free = 0;
  return 1;
}

int loudspeaker_is_open(void) {
  return device != 0;
}

int loudspeaker_rate(void) {
  return device_rate;
}

int loudspeaker_queued_blocks(void) {
  return (int)(next_free - first_queued);
}

int loudspeaker_discard(void) {
  wave.reset(device);
  loudspeaker_collect();
  for (int i = 0; i < RETURN_TRIES && loudspeaker_queued_blocks(); i++) {
    Sleep(RETURN_WAIT_MS);
    loudspeaker_collect();
  }
  return loudspeaker_queued_blocks() == 0;
}

void loudspeaker_close(void) {
  if (!device) {
    return;
  }
  loudspeaker_discard();
  for (int i = 0; i < LOUDSPEAKER_BLOCKS; i++) {
    if (headers[i].flags & WHDR_PREPARED) {
      wave.unprepare(device, &headers[i], sizeof(WaveHeader));
    }
  }
  int error = wave.close(device);
  ihu_log(L"[sound] closed: %d", error);
  device = 0;
  first_queued = next_free;
}

/* ---- the blocks ---- */

unsigned loudspeaker_block_limit(void) {
  unsigned limit = (unsigned)device_rate / (4 * LOUDSPEAKER_BLOCKS);
  return limit < LOUDSPEAKER_BLOCK_SAMPLES ? limit : LOUDSPEAKER_BLOCK_SAMPLES;
}

short *loudspeaker_next_block(void) {
  return samples[next_free % LOUDSPEAKER_BLOCKS];
}

int loudspeaker_play(unsigned count) {
  unsigned place = next_free % LOUDSPEAKER_BLOCKS;
  WaveHeader *header = &headers[place];
  if (header->flags & WHDR_PREPARED) {
    wave.unprepare(device, header, sizeof *header);
  }
  memset(header, 0, sizeof *header);
  header->data = samples[place];
  header->bytes = count * BYTES_PER_SAMPLE;
  header->samples = count;
  int error = wave.prepare(device, header, sizeof *header);
  if (!error) {
    error = wave.write(device, header, sizeof *header);
  }
  if (error) {
    ihu_log(L"[sound] a block is refused: %d", error);
    header->flags = 0;
    return 0;
  }
  if (first_queued == next_free) {
    first_began_at = GetTickCount();
  }
  next_free++;
  return 1;
}

unsigned loudspeaker_collect(void) {
  unsigned played = 0;
  while (first_queued != next_free) {
    const WaveHeader *header = &headers[first_queued % LOUDSPEAKER_BLOCKS];
    if (!(header->flags & WHDR_DONE)) {
      break;
    }
    played += header->samples;
    first_queued++;
    first_began_at = GetTickCount();
  }
  return played;
}

unsigned loudspeaker_block_progress(void) {
  if (first_queued == next_free) {
    return 0;
  }
  unsigned ms = GetTickCount() - first_began_at;
  unsigned heard = ms * (unsigned)device_rate / 1000;
  unsigned all = headers[first_queued % LOUDSPEAKER_BLOCKS].samples;
  return heard < all ? heard : all;
}

int loudspeaker_is_stuck(void) {
  return first_queued != next_free && GetTickCount() - first_began_at > STUCK_MS;
}
