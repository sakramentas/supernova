// SPDX-License-Identifier: MIT
#include "desktop/silent_speaker.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>

enum {
  CLOCK_RATE = 48000, // of a video without sound
  MAX_SAMPLES_WAITING = 65536,
};

static std::mutex mutex; // for the vectors, the rates and has_sound
static std::vector<short> written_sound;
static std::vector<short> played_sound; // since the program began
static int rate = CLOCK_RATE;
static int played_rate = CLOCK_RATE;
static bool has_sound = false; // false: only the clock runs

static std::atomic<unsigned> written_samples; // both since audio_open()
static std::atomic<unsigned> played_samples;
static std::atomic<bool> running;

static void play(double seconds, double *part_of_sample) {
  std::lock_guard<std::mutex> lock(mutex);
  double due = *part_of_sample + seconds * rate;
  unsigned count = (unsigned)due;
  *part_of_sample = due - count;
  if (has_sound) {
    count = std::min(count, written_samples - played_samples);
    auto from = written_sound.begin() + (long)played_samples * 2;
    played_sound.insert(played_sound.end(), from, from + (long)count * 2);
    played_rate = rate;
  }
  played_samples += count;
}

static void speaker_thread() {
  auto last_time = std::chrono::steady_clock::now();
  double part_of_sample = 0;
  for (;;) {
    std::this_thread::sleep_for(std::chrono::milliseconds(4));
    auto now = std::chrono::steady_clock::now();
    double seconds = std::chrono::duration<double>(now - last_time).count();
    last_time = now;
    if (running) {
      play(seconds, &part_of_sample);
    } else {
      part_of_sample = 0;
    }
  }
}

static void audio_open(int new_rate) {
  std::lock_guard<std::mutex> lock(mutex);
  running = false;
  has_sound = new_rate != 0;
  rate = new_rate ? new_rate : (int)CLOCK_RATE;
  written_sound.clear();
  written_samples = 0;
  played_samples = 0;
}

static int audio_space() {
  return std::max(0, MAX_SAMPLES_WAITING - (int)(written_samples - played_samples));
}

static void audio_write(const short *stereo, int samples) {
  std::lock_guard<std::mutex> lock(mutex);
  written_sound.insert(written_sound.end(), stereo, stereo + samples * 2);
  written_samples += (unsigned)samples;
}

void set_speaker_functions(MediaHost *host) {
  host->audio_open = audio_open;
  host->audio_space = audio_space;
  host->audio_write = audio_write;
  host->audio_run = [](int on) { running = on; };
  host->audio_played = []() -> unsigned { return played_samples; };
  std::thread(speaker_thread).detach();
}

bool save_played_sound(const std::string &path) {
  std::lock_guard<std::mutex> lock(mutex);
  FILE *file = fopen(path.c_str(), "wb");
  if (!file) {
    return false;
  }
  uint32_t size = (uint32_t)(played_sound.size() * sizeof(short));
  const uint32_t header[] = {
      0x46464952, // "RIFF"
      size + 36,
      0x45564157,  // "WAVE"
      0x20746d66,  // "fmt "
      16,          // the length of what follows up to "data"
      2 << 16 | 1, // two channels, PCM
      (uint32_t)played_rate,
      (uint32_t)played_rate * 4,
      16 << 16 | 4, // 16 bits; 4 bytes for each pair of samples
      0x61746164,   // "data"
      size,
  };
  bool good = fwrite(header, sizeof header, 1, file) == 1;
  good &= fwrite(played_sound.data(), 1, size, file) == size;
  return fclose(file) == 0 && good;
}
