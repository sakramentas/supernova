// SPDX-License-Identifier: MIT
#include "desktop/script_steps.h"

#include <cstdio>
#include <cstring>

#include "abi/engine_api.h"
#include "desktop/desktop_host.h"
#include "desktop/desktop_media.h"
#include "desktop/screenshot.h"
#include "desktop/silent_speaker.h"

using std::string;

// Of the engine, for tests: the middle of a key of the keyboard that is open. Returns 0 when
// there is no such key.
int engine_key(const char *text, int *x, int *y);

namespace {

struct Arguments {
  string name; // of the step, as it was written
  // What stands behind the colon: up to four numbers, or a text.
  int numbers[4] = {};
  string text;
};

struct Step {
  const char *name;
  const char *other_name; // or 0
  int numbers;            // how many numbers it needs; -1: a text
  const char *arguments;
  const char *help;
  bool (*run)(const Arguments &arguments);
};

} // namespace

// ---- a finger ----

// How long a finger stays, and how long the engine gets afterwards to answer.
enum { PRESS_MS = 30, AFTER_TOUCH_MS = 60, DRAG_MOVES = 10, DRAG_MOVE_MS = 15 };

static void touch(int kind, int x, int y, int run_ms) {
  desktop_engine()->touch(kind, x, y);
  desktop_host_run(run_ms);
}

static bool step_wait(const Arguments &arguments) {
  desktop_host_run(arguments.numbers[0]);
  return true;
}

static bool step_tap(const Arguments &arguments) {
  const int *at = arguments.numbers;
  touch(TOUCH_DOWN, at[0], at[1], PRESS_MS);
  touch(TOUCH_UP, at[0], at[1], AFTER_TOUCH_MS);
  return true;
}

static bool step_down(const Arguments &arguments) {
  touch(TOUCH_DOWN, arguments.numbers[0], arguments.numbers[1], PRESS_MS);
  return true;
}

static bool step_up(const Arguments &arguments) {
  touch(TOUCH_UP, arguments.numbers[0], arguments.numbers[1], PRESS_MS);
  return true;
}

static bool step_press(const Arguments &arguments) {
  const int *numbers = arguments.numbers;
  int waited = desktop_host_press_while_working(numbers[0], numbers[1], numbers[2]);
  printf("the finger waited for %d ms\n", waited);
  return true;
}

static bool step_drag(const Arguments &arguments) {
  const int *from = arguments.numbers;
  const int *to = arguments.numbers + 2;
  desktop_engine()->touch(TOUCH_DOWN, from[0], from[1]);
  for (int i = 1; i <= DRAG_MOVES; i++) {
    int x = from[0] + (to[0] - from[0]) * i / DRAG_MOVES;
    int y = from[1] + (to[1] - from[1]) * i / DRAG_MOVES;
    touch(TOUCH_MOVE, x, y, DRAG_MOVE_MS);
  }
  touch(TOUCH_UP, to[0], to[1], AFTER_TOUCH_MS);
  return true;
}

// ---- the keyboard ----

static bool press_key(const string &key) {
  int x;
  int y;
  if (!engine_key(key.c_str(), &x, &y)) {
    return false;
  }
  touch(TOUCH_DOWN, x, y, 20);
  touch(TOUCH_UP, x, y, 30);
  return true;
}

// Changes between the letters and the other characters.
static void change_keyboard() {
  press_key("abc") || press_key("?123");
}

static bool step_type(const Arguments &arguments) {
  const string &text = arguments.text;
  for (size_t i = 0; i < text.size(); i++) {
    string key(1, text[i]);
    if (text.compare(i, 2, "\\n") == 0) {
      key = "OK";
      i++;
    }
    if (press_key(key)) {
      continue;
    }
    change_keyboard();
    if (!press_key(key)) {
      printf("no key %s\n", key.c_str());
    }
  }
  return true;
}

// ---- the app's place on the screen ----

static bool step_hide(const Arguments &) {
  desktop_host_hide_and_show();
  desktop_host_run(AFTER_TOUCH_MS);
  return true;
}

// ---- looking at it ----

static bool step_shot(const Arguments &arguments) {
  Image image = image_of_page(desktop_screen(), SCREEN_WIDTH, desktop_screen_height());
  const MediaFrame *frame = desktop_media_frame();
  int rect[4];
  if (frame && desktop_engine()->video_rect(rect) && desktop_video_is_allowed()) {
    draw_video_behind_page(&image, desktop_screen(), *frame, rect);
  }
  if (!write_png(image, arguments.text)) {
    fprintf(stderr, "cannot write %s\n", arguments.text.c_str());
    return false;
  }
  return true;
}

static bool step_video(const Arguments &arguments) {
  MediaState state = desktop_media_state();
  int rect[4] = {};
  desktop_engine()->video_rect(rect);
  printf("%s ready %d playing %d waiting %d ended %d error %d, %d x %d, %.2f of %.2f s, "
         "seeks %d, at %d,%d %dx%d\n",
         arguments.name.c_str(), state.ready, state.playing, state.waiting, state.ended,
         state.error, state.width, state.height, state.time / 1e3, state.duration / 1e3,
         state.seeks, rect[0], rect[1], rect[2], rect[3]);
  fflush(stdout);
  return true;
}

static bool step_call(const Arguments &arguments) {
  desktop_media_command(MEDIA_SET_HELD, arguments.numbers[0]);
  desktop_host_run(AFTER_TOUCH_MS);
  return true;
}

static bool step_sound(const Arguments &arguments) {
  if (!save_played_sound(arguments.text)) {
    fprintf(stderr, "cannot write %s\n", arguments.text.c_str());
    return false;
  }
  return true;
}

static bool step_stats(const Arguments &) {
  unsigned stats[8] = {};
  desktop_engine()->stats(stats);
  printf("script %u ms, html %u ms, layout %u ms, paint %u ms, %u nodes, JS %u KB, page %u px\n",
         stats[0], stats[1], stats[2], stats[3], stats[4], stats[5] >> 10, stats[6]);
  return true;
}

// ---- the language ----

static const Step STEPS[] = {
    {"wait", nullptr, 1, "MS", "lets the page work for so many milliseconds", step_wait},
    {"tap", nullptr, 2, "X,Y", "touches the screen for a moment", step_tap},
    {"press", nullptr, 3, "X,Y,MS", "touches it in so many ms, even while the engine is busy",
     step_press},
    {"drag", nullptr, 4, "X0,Y0,X1,Y1", "moves a finger from one place to another", step_drag},
    {"down", nullptr, 2, "X,Y", "puts a finger down and leaves it there", step_down},
    {"up", nullptr, 2, "X,Y", "takes the finger away", step_up},
    {"type", nullptr, -1, "TEXT",
     "presses keys of the keyboard on the screen, which has to be open; \\n is OK", step_type},
    {"hide", nullptr, 0, nullptr, "leaves the app and comes back", step_hide},
    {"shot", "screenshot", -1, "FILE.png", "writes what is on the screen into a file", step_shot},
    {"video", "film", 0, nullptr, "prints how the video stands", step_video},
    {"call", nullptr, 1, "ON", "1: a call takes the car's sound away from the video; 0: it is over",
     step_call},
    {"sound", nullptr, -1, "FILE.wav", "writes the sound that was played until now into a file",
     step_sound},
    {"stats", nullptr, 0, nullptr, "prints how long the engine worked on the page", step_stats},
};

static const Step *find_step(const string &name) {
  for (const Step &step : STEPS) {
    if (name == step.name || (step.other_name && name == step.other_name)) {
      return &step;
    }
  }
  return nullptr;
}

// Splits "name:arguments". Returns 0 after a message when there is something wrong with it.
static const Step *parse_step(const string &text, Arguments *arguments) {
  size_t colon = text.find(':');
  arguments->name = text.substr(0, colon);
  const Step *step = find_step(arguments->name);
  if (!step) {
    fprintf(stderr, "no such step: %s (--help lists them)\n", text.c_str());
    return nullptr;
  }
  arguments->text = colon == string::npos ? "" : text.substr(colon + 1);
  int *numbers = arguments->numbers;
  int count = sscanf(arguments->text.c_str(), "%d,%d,%d,%d", &numbers[0], &numbers[1], &numbers[2],
                     &numbers[3]);
  bool good = step->numbers < 0 ? !arguments->text.empty() : count >= step->numbers;
  if (step->numbers != 0 && !good) {
    fprintf(stderr, "%s: expected %s:%s\n", text.c_str(), step->name, step->arguments);
    return nullptr;
  }
  return step;
}

bool check_step(const string &text) {
  Arguments arguments;
  return parse_step(text, &arguments) != nullptr;
}

bool run_step(const string &text) {
  Arguments arguments;
  const Step *step = parse_step(text, &arguments);
  return step && step->run(arguments);
}

void print_steps_help() {
  for (const Step &step : STEPS) {
    string usage = step.name;
    if (step.arguments) {
      usage += string(":") + step.arguments;
    }
    string other = step.other_name ? string(" (also: ") + step.other_name + ")" : "";
    printf("  %-18s %s%s\n", usage.c_str(), step.help, other.c_str());
  }
}
