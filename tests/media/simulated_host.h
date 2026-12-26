// SPDX-License-Identifier: MIT
//
// A MediaHost for tests of the media player: the files are in memory, the network has a chosen
// speed, and the clock moves only when the player waits or works. Nothing depends on the real
// time, so every run gives the same result, and a video of 20 seconds is over in a moment.
#pragma once

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "abi/media_api.h"

extern "C" const MediaApi *media_init(const MediaHost *host);

struct ServedFile {
  std::string body;
  int status = 200;             // of the answer with the whole file
  bool supports_ranges = true;  // false: a Range header is ignored
  std::string redirect_to;      // not empty: every answer sends the player to this address
  int interrupted_answers = 0;  // so many answers end early, ...
  size_t interrupted_after = 0; // ... after this number of bytes
};

// There is one player and it calls plain functions, so there is one simulated host as well.
class SimulatedHost {
public:
  static SimulatedHost &instance();

  enum { DEFAULT_LATENCY_MS = 20, DEFAULT_BYTES_PER_MS = 2000, DEFAULT_STEP_COST_US = 200 };

  // What the network has: one entry for each address.
  std::map<std::string, ServedFile> files;
  int latency_ms = DEFAULT_LATENCY_MS;
  int bytes_per_ms = DEFAULT_BYTES_PER_MS;
  // How long each step of the player and each of its looks at the network take. Large values
  // stand for a slow processor.
  int step_cost_us = DEFAULT_STEP_COST_US;

  // Forgets the files and sets everything above to what it was at the beginning.
  void reset_network();

  // Called before a request is answered, so that a test can change what the network has.
  std::function<void(const std::string &url)> before_request;

  // Everything that the player asks the host for, one line each. For comparing two players.
  std::function<void(const std::string &)> on_event;

  // Opens an address in a player that is new to the caller; what was played before is gone.
  void open(const std::string &url, const std::string &headers = "");
  void command(int command, int value = 0);
  // Gives a command at a later time, even while the player waits for the network.
  void command_at(int ms_from_now, int command, int value = 0);

  // The time since the program began.
  int now_ms() const { return (int)(now_us_ / 1000); }

  // Lets so much time pass.
  void run(int ms);
  // Lets time pass until the condition holds. Returns false when it did not within the limit.
  bool run_until(const std::function<bool(const MediaState &)> &condition, int limit_ms);

  MediaState state();

  // The picture on the screen, or 0.
  const MediaFrame *picture() const { return picture_; }

  int pictures_shown() const { return pictures_shown_; }

  // Samples that have left the loudspeaker since open(), and the loudest of them.
  long long samples_played() const { return samples_played_; }

  int loudest_sample() const { return loudest_sample_; }

  int requests() const { return requests_; }

  const std::vector<std::string> &log() const { return log_; }

private:
  struct Request;

  struct Command {
    long long time_us;
    int command;
    int value;
  };

  SimulatedHost();
  static MediaHost make_host_table();
  void event(const char *format, ...) __attribute__((format(printf, 2, 3)));
  void pass_time(long long us);
  void refresh_screen();
  void play_sound(long long us);
  void run_due_commands();
  void step();
  size_t arrived(const Request &request) const;
  int stream_available(const Request &request, int *status, const char **headers) const;

  const MediaApi *player_ = nullptr;
  long long now_us_ = 0;
  long long next_screen_us_ = 0;
  long long next_report_us_ = 0;
  int serial_ = 0;
  std::vector<Command> commands_;
  std::vector<std::string> log_;
  int requests_ = 0;

  int sound_rate_ = 48000;
  bool sound_silent_ = true;
  bool sound_running_ = false;
  long long sound_fraction_ = 0;
  unsigned written_ = 0;
  unsigned played_ = 0;
  std::vector<short> sound_;
  long long samples_played_ = 0;
  int loudest_sample_ = 0;

  const MediaFrame *picture_ = nullptr;
  unsigned picture_number_ = 0;
  int pictures_shown_ = 0;
};
