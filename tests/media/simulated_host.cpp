// SPDX-License-Identifier: MIT
#include "simulated_host.h"
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

enum {
  MAX_SAMPLES_WAITING = 65536,
  SOUND_BLOCK = 1024,
  REPORT_INTERVAL_US = 50000,
  SCREEN_INTERVAL_US = 16667, // the display thread asks for a picture 60 times a second
};

struct SimulatedHost::Request {
  long long started_us;
  std::string headers;
  std::string body;
  int status;
  bool complete; // false: the connection breaks after the last byte
  size_t read = 0;
};

SimulatedHost &SimulatedHost::instance() {
  static SimulatedHost host;
  return host;
}

SimulatedHost::SimulatedHost() = default;

void SimulatedHost::event(const char *format, ...) {
  if (!on_event) {
    return;
  }
  char text[600];
  va_list arguments;
  va_start(arguments, format);
  vsnprintf(text, sizeof text, format, arguments);
  va_end(arguments);
  on_event(std::to_string(now_us_) + " " + text);
}

static unsigned hash_bytes(unsigned hash, const void *data, size_t size) {
  const unsigned char *bytes = static_cast<const unsigned char *>(data);
  for (size_t i = 0; i < size; i++) {
    hash = (hash ^ bytes[i]) * 16777619u;
  }
  return hash;
}

static unsigned hash_picture(const MediaFrame &picture) {
  unsigned hash = 2166136261u;
  for (int y = 0; y < picture.height; y++) {
    hash = hash_bytes(hash, picture.plane[0] + y * picture.stride[0], (size_t)picture.width);
  }
  for (int y = 0; y < picture.chroma_height; y++) {
    hash = hash_bytes(hash, picture.plane[1] + y * picture.stride[1], (size_t)picture.chroma_width);
    hash = hash_bytes(hash, picture.plane[2] + y * picture.stride[1], (size_t)picture.chroma_width);
  }
  return hash;
}

// ---- time ----

void SimulatedHost::play_sound(long long us) {
  if (!sound_running_) {
    return;
  }
  sound_fraction_ += us * sound_rate_;
  unsigned samples = (unsigned)(sound_fraction_ / 1000000);
  sound_fraction_ %= 1000000;
  if (!sound_silent_) {
    samples = std::min(samples, written_ - played_);
    for (size_t i = (size_t)played_ * 2; i < (size_t)(played_ + samples) * 2; i++) {
      loudest_sample_ = std::max(loudest_sample_, std::abs((int)sound_[i]));
    }
    samples_played_ += samples;
  }
  played_ += samples;
}

void SimulatedHost::refresh_screen() {
  picture_ = player_->frame();
  if (!picture_ || picture_->number == picture_number_) {
    return;
  }
  picture_number_ = picture_->number;
  pictures_shown_++;
  if (on_event) {
    event("picture %u due %u, %d x %d, 709 %d, full %d, hash %08x", picture_->number, picture_->due,
          picture_->width, picture_->height, picture_->bt709, picture_->full_range,
          hash_picture(*picture_));
  }
}

void SimulatedHost::pass_time(long long us) {
  while (us > 0) {
    long long part = std::min(us, next_screen_us_ - now_us_);
    play_sound(part);
    now_us_ += part;
    us -= part;
    if (now_us_ == next_screen_us_) {
      next_screen_us_ += SCREEN_INTERVAL_US;
      refresh_screen();
    }
  }
}

// ---- the network ----

size_t SimulatedHost::arrived(const Request &request) const {
  long long ms = (now_us_ - request.started_us) / 1000 - latency_ms;
  return ms < 0 ? 0 : (size_t)std::min((long long)request.body.size(), ms * bytes_per_ms);
}

int SimulatedHost::stream_available(const Request &request, int *status,
                                    const char **headers) const {
  *status = 0;
  *headers = nullptr;
  if (now_us_ - request.started_us < latency_ms * 1000ll) {
    return 0;
  }
  if (!request.status) {
    return MEDIA_STREAM_CUT;
  }
  *status = request.status;
  *headers = request.headers.c_str();
  size_t bytes = arrived(request);
  if (bytes > request.read) {
    return (int)(bytes - request.read);
  }
  if (bytes < request.body.size()) {
    return 0;
  }
  return request.complete ? MEDIA_STREAM_END : MEDIA_STREAM_CUT;
}

MediaHost SimulatedHost::make_host_table() {
  MediaHost host = {};
  host.alloc = [](unsigned bytes) { return calloc(1, bytes); };
  host.release = [](void *memory) { free(memory); };
  host.log = [](const char *text) {
    instance().log_.push_back(text);
    instance().event("log %s", text);
  };
  host.ticks = [] { return (unsigned)(instance().now_us_ / 1000); };
  host.utc = [](long long *ms) { *ms = 1700000000000ll + instance().now_us_ / 1000; };
  host.random = [](void *to, unsigned bytes) { memset(to, 7, bytes); };
  host.abort = [](int) { abort(); };

  host.stream_open = [](const char *url, const char *headers, long long from,
                        long long end) -> void * {
    SimulatedHost &self = instance();
    self.event("open %s [%s] %lld..%lld", url, headers, from, end);
    self.requests_++;
    if (self.before_request) {
      self.before_request(url);
    }
    auto *request = new Request{self.now_us_, "", "", 0, false};
    auto found = self.files.find(url);
    if (found == self.files.end()) {
      return request; // nobody answers
    }
    ServedFile &file = found->second;
    request->status = file.status;
    if (!file.redirect_to.empty()) {
      request->status = 302;
      request->headers = "HTTP/1.1 302 Found\r\nLocation: " + file.redirect_to + "\r\n";
      request->complete = true;
      return request;
    }
    long long size = (long long)file.body.size();
    bool wants_range = from || end >= 0;
    if (wants_range && file.supports_ranges && file.status == 200) {
      long long last = end < 0 ? size : std::min(end, size);
      request->status = 206;
      request->body = from < last ? file.body.substr((size_t)from, (size_t)(last - from)) : "";
      request->headers = "HTTP/1.1 206 Partial Content\r\nContent-Range: bytes " +
                         std::to_string(from) + "-" + std::to_string(last - 1) + "/" +
                         std::to_string(size) + "\r\n";
    } else {
      request->body = file.body;
      request->headers = "HTTP/1.1 " + std::to_string(file.status) +
                         " Whatever\r\nContent-Length: " + std::to_string(size) + "\r\n";
    }
    request->complete = true;
    if (file.interrupted_answers > 0 && request->body.size() > file.interrupted_after) {
      file.interrupted_answers--;
      request->body.resize(file.interrupted_after);
      request->complete = false;
    }
    return request;
  };
  host.stream_available = [](void *stream, int *status, const char **headers) {
    return instance().stream_available(*static_cast<Request *>(stream), status, headers);
  };
  host.stream_finished = [](void *stream) {
    const Request &request = *static_cast<Request *>(stream);
    return (int)(!request.status || instance().arrived(request) == request.body.size());
  };
  host.stream_read = [](void *stream, void *to, int bytes, int wait_ms) {
    SimulatedHost &self = instance();
    self.pass_time(self.step_cost_us);
    if (!stream) {
      self.pass_time(wait_ms * 1000ll);
      return 0;
    }
    Request &request = *static_cast<Request *>(stream);
    int status;
    const char *headers;
    int available = self.stream_available(request, &status, &headers);
    for (int waited = 0; !available && waited < wait_ms; waited++) {
      self.pass_time(1000);
      available = self.stream_available(request, &status, &headers);
    }
    if (available <= 0 || !bytes) {
      return available > 0 ? 0 : available;
    }
    int count = std::min(available, bytes);
    memcpy(to, request.body.data() + request.read, (size_t)count);
    request.read += (size_t)count;
    self.event("read %d of %d", count, bytes);
    return count;
  };
  host.stream_close = [](void *stream) {
    instance().event("close");
    delete static_cast<Request *>(stream);
  };
  host.interrupted = [] {
    SimulatedHost &self = instance();
    for (const Command &waiting : self.commands_) {
      bool urgent = waiting.command == MEDIA_SEEK || waiting.command == MEDIA_CLOSE;
      if (urgent && waiting.time_us <= self.now_us_) {
        return 1;
      }
    }
    return 0;
  };

  host.audio_open = [](int rate) {
    SimulatedHost &self = instance();
    self.event("sound open %d", rate);
    self.sound_rate_ = rate ? rate : 48000;
    self.sound_silent_ = !rate;
    self.sound_running_ = false;
    self.sound_fraction_ = 0;
    self.written_ = self.played_ = 0;
    self.sound_.clear();
  };
  host.audio_space = [] {
    // Room appears in blocks, as on the unit, where the sound driver returns whole buffers.
    SimulatedHost &self = instance();
    unsigned blocks_played = self.played_ / SOUND_BLOCK;
    return MAX_SAMPLES_WAITING - (int)(self.written_ - blocks_played * SOUND_BLOCK);
  };
  host.audio_write = [](const short *stereo, int samples) {
    SimulatedHost &self = instance();
    self.event("sound write %d, hash %08x", samples, hash_bytes(1, stereo, (size_t)samples * 4));
    self.sound_.insert(self.sound_.end(), stereo, stereo + samples * 2);
    self.written_ += (unsigned)samples;
  };
  host.audio_run = [](int on) {
    instance().event("sound run %d", on);
    instance().sound_running_ = on;
  };
  host.audio_played = [] { return instance().played_; };
  host.language = [] { return ""; };
  return host;
}

// ---- what a test does ----

void SimulatedHost::reset_network() {
  files.clear();
  latency_ms = DEFAULT_LATENCY_MS;
  bytes_per_ms = DEFAULT_BYTES_PER_MS;
  step_cost_us = DEFAULT_STEP_COST_US;
  before_request = nullptr;
}

void SimulatedHost::open(const std::string &url, const std::string &headers) {
  static const MediaHost host = make_host_table();
  if (!player_) {
    player_ = media_init(&host);
    player_->start(0);
    next_screen_us_ = SCREEN_INTERVAL_US;
  }
  commands_.clear();
  log_.clear();
  requests_ = 0;
  samples_played_ = 0;
  loudest_sample_ = 0;
  pictures_shown_ = 0;
  player_->open(url.c_str(), headers.c_str(), ++serial_);
}

void SimulatedHost::command(int command, int value) {
  event("command %d %d", command, value);
  player_->command(command, value);
}

void SimulatedHost::command_at(int ms_from_now, int command, int value) {
  commands_.push_back({now_us_ + ms_from_now * 1000ll, command, value});
}

void SimulatedHost::run_due_commands() {
  while (!commands_.empty() && commands_.front().time_us <= now_us_) {
    Command due = commands_.front();
    commands_.erase(commands_.begin());
    command(due.command, due.value);
  }
}

void SimulatedHost::step() {
  run_due_commands();
  int wait_ms = player_->step();
  if (on_event && now_us_ >= next_report_us_) {
    next_report_us_ = now_us_ + REPORT_INTERVAL_US;
    MediaState s = state();
    event("step %d: ready %d playing %d waiting %d ended %d error %d, %d x %d, time %d of %d, "
          "buffered %d, audio %d video %d, seeks %d, dropped %d, skip %d",
          wait_ms, s.ready, s.playing, s.waiting, s.ended, s.error, s.width, s.height, s.time,
          s.duration, s.buffered, s.has_audio, s.has_video, s.seeks, s.dropped, s.skip_level);
  }
  pass_time(step_cost_us + wait_ms * 1000ll);
}

void SimulatedHost::run(int ms) {
  const long long end_us = now_us_ + ms * 1000ll;
  while (now_us_ < end_us) {
    step();
  }
}

bool SimulatedHost::run_until(const std::function<bool(const MediaState &)> &condition,
                              int limit_ms) {
  const long long end_us = now_us_ + limit_ms * 1000ll;
  while (now_us_ < end_us) {
    step();
    if (condition(state())) {
      return true;
    }
  }
  return false;
}

MediaState SimulatedHost::state() {
  MediaState state;
  player_->state(&state);
  return state;
}
