// SPDX-License-Identifier: MIT
//
// Tests of the media player that need neither a network nor a head unit.
//
//   build/desktop/tests/media-tests [--events] [NAME...]
//
// runs all tests, or those with NAME in their names. --events writes down everything that the
// player asks its host for, with sums of the pictures and the sound. Two players that behave the
// same give the same text, because no real time is involved.
#include <cstdlib>
#include <cstring>

#include "check.h"
#include "simulated_host.h"
#include "tests.h"

int checks_done = 0;
int checks_failed = 0;

struct Test {
  const char *name;
  void (*run)();
};

static const Test TESTS[] = {
    {"url: links in a document", test_join_url},
    {"headers: values", test_header_value},
    {"playlist: kinds", test_playlist_kinds},
    {"playlist: choice of quality", test_choice_of_quality},
    {"playlist: separate sound", test_separate_sound},
    {"playlist: segments", test_segments},
    {"playlist: byte ranges and MP4 headers", test_ranges_and_init_sections},
    {"playlist: keys", test_keys},
    {"playlist: live", test_live_playlist},
    {"player: plays to the end", test_plays_to_the_end},
    {"player: pause and seek", test_pause_and_seek},
    {"player: held by a call", test_held},
    {"player: loop", test_loop},
    {"player: hidden", test_hidden},
    {"player: slow processor", test_slow_processor},
    {"player: broken connections", test_broken_connections},
    {"player: errors", test_errors},
    {"player: discontinuity", test_discontinuity},
    {"player: sound in files of its own", test_sound_in_own_files},
    {"player: sound that ends early", test_sound_ends_early},
    {"player: encrypted", test_encrypted},
    {"player: live", test_live},
};

static bool is_wanted(const Test &test, char **names) {
  if (!*names) {
    return true;
  }
  for (char **name = names; *name; name++) {
    if (strstr(test.name, *name)) {
      return true;
    }
  }
  return false;
}

int main(int, char **argv) {
  char **names = argv + 1;
  if (*names && strcmp(*names, "--events") == 0) {
    SimulatedHost::instance().on_event = [](const std::string &text) { std::cout << text << "\n"; };
    names++;
  }
  for (const Test &test : TESTS) {
    if (!is_wanted(test, names)) {
      continue;
    }
    int failed_before = checks_failed;
    test.run();
    std::cout << (checks_failed == failed_before ? "ok      " : "FAILED  ") << test.name << "\n";
  }
  std::cout << checks_done << " checks, " << checks_failed << " failed\n";
  return checks_failed || !checks_done ? EXIT_FAILURE : EXIT_SUCCESS;
}
