// SPDX-License-Identifier: MIT
#include "media/ffmpeg_setup.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

extern "C" {
#include <libavutil/cpu.h>
#include <libavutil/log.h>
}

#include "media/host_access.h"

// A damaged file can give an error for every picture; the log has better uses.
static const int MAX_MESSAGES = 60;

static void log_ffmpeg_message(void *, int level, const char *format, va_list arguments) {
  static int messages = 0;
  if (level > AV_LOG_ERROR || messages >= MAX_MESSAGES) {
    return;
  }
  char text[300];
  vsnprintf(text, sizeof text, format, arguments);
  text[strcspn(text, "\n")] = 0;
  if (text[0]) {
    messages++;
    log_line("[media] %s", text);
  }
}

void set_up_ffmpeg(bool use_neon) {
  av_log_set_callback(log_ffmpeg_message);
#ifdef __arm__
  // There is no kernel here that FFmpeg could ask for the features of the processor.
  int flags = AV_CPU_FLAG_ARMV5TE | AV_CPU_FLAG_ARMV6 | AV_CPU_FLAG_ARMV6T2 | AV_CPU_FLAG_VFP;
  if (use_neon) {
    flags |= AV_CPU_FLAG_VFPV3 | AV_CPU_FLAG_NEON;
  }
  av_force_cpu_flags(flags);
#else
  (void)use_neon;
#endif
}

// FFmpeg 7.1 calls this function of its AV1 decoder even where AV1 is left out of the build.
extern "C" void ff_aom_uninit_film_grain_params(void *) {}
