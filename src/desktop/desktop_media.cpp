// SPDX-License-Identifier: MIT
#include "desktop/desktop_media.h"

#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <thread>

#include "desktop/app_files.h"
#include "desktop/basic_host.h"
#include "desktop/curl_stream.h"
#include "desktop/silent_speaker.h"

extern "C" const MediaApi *media_init(const MediaHost *host);

enum { OPEN = 0 }; // the other commands are those of media_api.h

struct Command {
  int command;
  int value;
  std::string url;
  std::string headers;
  int serial;
};

static const Settings *settings;
static const MediaApi *player; // 0 until the first video

static std::mutex mutex; // for the commands and the state
static std::condition_variable command_came;
static std::deque<Command> commands;
static MediaState last_state;

// The state also changes while the player waits for the network, so this is called from there
// too.
static void publish_state() {
  MediaState state;
  player->state(&state);
  std::lock_guard<std::mutex> lock(mutex);
  last_state = state;
}

// Is there a command that makes it pointless to wait for more bytes?
static int interrupted() {
  std::lock_guard<std::mutex> lock(mutex);
  for (const Command &waiting : commands) {
    if (waiting.command == OPEN || waiting.command == MEDIA_SEEK ||
        waiting.command == MEDIA_CLOSE) {
      return 1;
    }
  }
  return 0;
}

static bool take_command(Command *command) {
  std::lock_guard<std::mutex> lock(mutex);
  if (commands.empty()) {
    return false;
  }
  *command = commands.front();
  commands.pop_front();
  return true;
}

static void player_thread() {
  for (;;) {
    Command command;
    if (take_command(&command)) {
      if (command.command == OPEN) {
        player->open(command.url.c_str(), command.headers.c_str(), command.serial);
      } else {
        player->command(command.command, command.value);
      }
    }
    int wait_ms = player->step();
    publish_state();
    if (wait_ms > 0) {
      std::unique_lock<std::mutex> lock(mutex);
      command_came.wait_for(lock, std::chrono::milliseconds(wait_ms),
                            [] { return !commands.empty(); });
    }
  }
}

// What was chosen in the settings of the built-in pages.
static const char *language() {
  static std::string code;
  code.clear();
  app_file_read("language.txt", &code);
  return code.c_str();
}

static void start_player() {
  static MediaHost host = {};
  set_basic_functions(&host);
  set_stream_functions(&host, publish_state, settings->log_streams);
  set_speaker_functions(&host);
  host.interrupted = interrupted;
  host.language = language;
  player = media_init(&host);
  player->start(0);
  std::thread(player_thread).detach();
}

static void add_command(const Command &command) {
  if (!player) {
    start_player();
  }
  std::lock_guard<std::mutex> lock(mutex);
  commands.push_back(command);
  command_came.notify_all();
}

void desktop_media_start(const Settings &the_settings) {
  settings = &the_settings;
}

void desktop_media_open(const char *url, const char *headers, int serial) {
  add_command({OPEN, 0, url, headers, serial});
}

void desktop_media_command(int command, int value) {
  add_command({command, value, "", "", 0});
}

MediaState desktop_media_state() {
  std::lock_guard<std::mutex> lock(mutex);
  return last_state;
}

const MediaFrame *desktop_media_frame() {
  return player ? player->frame() : nullptr;
}
