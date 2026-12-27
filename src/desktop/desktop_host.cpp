// SPDX-License-Identifier: MIT
#include "desktop/desktop_host.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <thread>
#include <vector>

#include "abi/user_agent.h"
#include "desktop/app_files.h"
#include "desktop/basic_host.h"
#include "desktop/curl.h"
#include "desktop/desktop_media.h"
#include "desktop/site_app_installer.h"

using std::string;

enum {
  // An open tile on the home screen: its height, and the lines at its top where the head unit
  // draws the app's name and takes the touches.
  OPEN_TILE_HEIGHT = 576,
  OPEN_TILE_BANNER = 179,
  FRAME_MS = 5, // between two turns of the engine
};

struct Request {
  int id;
  string method, url, headers, body;
  bool has_body;
  int options;
};

struct Navigation {
  string url; // "" when there is none
  int serial = 0;
  int options = 0; // REQUEST_...
};

static const Settings *settings;
static const EngineApi *engine;

static std::vector<unsigned short> screen(SCREEN_WIDTH *SCREEN_HEIGHT);
static bool full_screen = true;
static bool size_changed = false;

static std::deque<Request> requests;
static Navigation next_page;
static bool person_says_parked = false;

// ---- what the engine asks for ----

static void *read_file(const char *name, unsigned *size) {
  string content;
  if (!app_file_read(name, &content)) {
    return nullptr;
  }
  char *copy = (char *)calloc(1, content.size() + 1);
  memcpy(copy, content.data(), content.size());
  *size = (unsigned)content.size();
  return copy;
}

static int write_file(const char *name, const void *data, unsigned size) {
  return app_file_write(name, data, size);
}

static const char *user_agent(int options) {
  return options & REQUEST_DESKTOP_SITE ? USER_AGENT_DESKTOP : USER_AGENT_MOBILE;
}

static void fetch(int id, const char *method, const char *url, const char *headers,
                  const void *body, unsigned size, int options) {
  // Run curl only after returning from JS. A slow server must not spend a script's time budget.
  requests.push_back({id, method, url, headers ? headers : "",
                      body ? string((const char *)body, size) : "", body != nullptr, options});
}

static void navigate(const char *url, int serial, int options, const char *post_body) {
  next_page = {url, serial, options};
  fprintf(stderr, "open %s", url);
  if (options & REQUEST_ALLOW_CACHED) {
    fprintf(stderr, " (from the cache, if there was one)");
  }
  if (post_body) { // the page comes with a GET all the same
    fprintf(stderr, " with %s", post_body);
  }
  fprintf(stderr, "\n");
}

static void request_full_screen() {
  fprintf(stderr, "full screen asked for\n");
  size_changed |= !full_screen;
  full_screen = true;
}

static int driving_state() {
  return settings->driving < 0 && person_says_parked ? 0 : settings->driving;
}

bool desktop_video_is_allowed() {
  return driving_state() == 0;
}

static void video_command(int command, int value, const char *url, const char *headers,
                          int serial) {
  if (command == VIDEO_CONFIRM_PARKED) {
    person_says_parked = true;
  } else if (command == 0) {
    desktop_media_open(url, headers, serial);
  } else if (command != VIDEO_SET_VOLUME) { // nobody hears it here
    desktop_media_command(command, value);
  }
}

static void video_state(MediaState *state, int *driving) {
  *state = desktop_media_state();
  *driving = driving_state();
}

// One list of cookies for all sites, without their attributes. The real store is
// src/host/cookies.c.
static char *cookies(const char *url, const char *set_cookie) {
  static string all;
  if (!url) {
    all.clear();
    return nullptr;
  }
  if (set_cookie) {
    all += all.empty() ? "" : "; ";
    all += string(set_cookie, strcspn(set_cookie, ";"));
    return nullptr;
  }
  return all.empty() ? nullptr : strdup(all.c_str());
}

// A finger that comes down while the engine works, for the step "press".
static struct {
  bool is_expected;
  unsigned due_at;
  int x, y;
} next_finger;

static int waiting_touch(int *x, int *y) {
  if (!next_finger.is_expected || (int)(desktop_ticks() - next_finger.due_at) < WAITING_TOUCH_MS) {
    return 0;
  }
  *x = next_finger.x;
  *y = next_finger.y;
  return 1;
}

int desktop_host_press_while_working(int x, int y, int after_ms) {
  next_finger = {true, desktop_ticks() + (unsigned)after_ms, x, y};
  desktop_host_run(after_ms);
  next_finger.is_expected = false;
  const int waited = (int)(desktop_ticks() - next_finger.due_at);
  desktop_engine()->touch(TOUCH_DOWN, x, y);
  desktop_host_run(1);
  desktop_engine()->touch(TOUCH_UP, x, y);
  desktop_host_run(1);
  return waited;
}

static EngineHost make_engine_host() {
  EngineHost host = {};
  set_basic_functions(&host);
  host.read_file = read_file;
  host.write_file = write_file;
  host.fetch = fetch;
  host.navigate = navigate;
  host.request_full_screen = request_full_screen;
  host.video_command = video_command;
  host.video_state = video_state;
  host.site_app_command = site_app_command;
  host.site_apps_json = site_apps_json;
  host.cookies = cookies;
  host.waiting_touch = waiting_touch;
  return host;
}

// ---- pages ----

static bool ends_with(const string &text, const char *end) {
  size_t length = strlen(end);
  return text.size() > length && text.compare(text.size() - length, length, end) == 0;
}

static void load_page(const Navigation &page) {
  const string &url = page.url;
  if (url.find(".m3u") != string::npos || ends_with(url, ".mp4")) {
    engine->load(page.serial, url.c_str(), "", 0, LOAD_MEDIA);
    return;
  }
  string file = app_file_of_url(url);
  if (!file.empty()) {
    string html;
    if (!app_file_read(file, &html)) {
      html = "<h1>404</h1>";
    }
    engine->load(page.serial, url.c_str(), html.c_str(), (unsigned)html.size(), LOAD_PAGE);
    return;
  }
  CurlAnswer answer = curl_fetch("GET", url, user_agent(page.options), "", nullptr, 0);
  bool is_video = answer.headers.find("video/") != string::npos;
  engine->load(page.serial, url.c_str(), answer.body.c_str(), (unsigned)answer.body.size(),
               is_video ? LOAD_MEDIA : LOAD_PAGE);
}

void desktop_host_open(const string &url) {
  next_page.url = url;
}

// ---- the engine's turns ----

int desktop_screen_height() {
  return full_screen ? SCREEN_HEIGHT : OPEN_TILE_HEIGHT;
}

static int banner_height() {
  return full_screen ? 0 : OPEN_TILE_BANNER;
}

const unsigned short *desktop_screen() {
  return screen.data();
}

const EngineApi *desktop_engine() {
  return engine;
}

bool desktop_host_start(const Settings &the_settings) {
  static const EngineHost host = make_engine_host();
  settings = &the_settings;
  full_screen = !settings->open_tile;
  app_files_start(*settings);
  site_apps_start(*settings);
  desktop_media_start(*settings);
  engine = engine_init(&host);
  if (!engine->start(SCREEN_WIDTH, desktop_screen_height(), banner_height(), full_screen)) {
    fprintf(stderr, "the engine does not start; is %s the folder that `make stage` fills?\n",
            settings->stage_folder.c_str());
    return false;
  }
  return true;
}

static void resize_engine() {
  engine->resize(SCREEN_WIDTH, desktop_screen_height(), banner_height(), full_screen);
}

static void take_turn() {
  const size_t pending = requests.size();
  for (size_t i = 0; i < pending; ++i) {
    Request request = std::move(requests.front());
    requests.pop_front();
    const CurlAnswer content = curl_fetch(
        request.method, request.url, user_agent(request.options), request.headers.c_str(),
        request.has_body ? request.body.data() : nullptr, (unsigned)request.body.size());
    engine->fetch_done(request.id, content.status, content.headers.c_str(), content.body.data(),
                       (unsigned)content.body.size());
  }
  if (!next_page.url.empty()) {
    Navigation page = next_page;
    next_page.url.clear();
    load_page(page);
  }
  if (size_changed) {
    size_changed = false;
    resize_engine();
  }
  engine->tick();
  int first_line;
  int end_line;
  engine->draw(screen.data(), SCREEN_WIDTH, &first_line, &end_line);
  desktop_media_frame(); // takes the pictures that are due; the player needs their places
}

void desktop_host_run(int ms) {
  unsigned start = desktop_ticks();
  while ((int)(desktop_ticks() - start) < ms) {
    take_turn();
    std::this_thread::sleep_for(std::chrono::milliseconds(FRAME_MS));
  }
}

void desktop_host_hide_and_show() {
  engine->hide();
  resize_engine();
}
