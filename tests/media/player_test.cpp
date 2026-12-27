// SPDX-License-Identifier: MIT
//
// The player with a file, on the simulated host. The sample shows a test picture for 20 seconds,
// 640 x 360 with 30 pictures a second, and has sound.
#include "check.h"
#include "sample.h"
#include "simulated_host.h"
#include "tests.h"

static const char *const SAMPLE = "https://a.test/sample.mp4";

static bool has_ended(const MediaState &state) {
  return state.ended;
}

static bool has_error(const MediaState &state) {
  return state.error;
}

// The host as it is after the program has begun, with the sample at its address.
static SimulatedHost &fresh_host() {
  SimulatedHost &host = SimulatedHost::instance();
  host.reset_network();
  host.files[SAMPLE].body = sample_video();
  return host;
}

void test_plays_to_the_end() {
  SimulatedHost &host = fresh_host();
  host.open(SAMPLE);
  host.run(1000);
  MediaState state = host.state();
  CHECK_EQUAL(state.ready, (int)MEDIA_READY_PLAYABLE);
  CHECK_EQUAL(state.playing, 0);
  CHECK_EQUAL(state.time, 0);
  CHECK_EQUAL(state.duration, 20000);
  CHECK_EQUAL(state.width, 640);
  CHECK_EQUAL(state.height, 360);
  CHECK(host.picture()); // the first one, although it does not play

  host.command(MEDIA_PLAY);
  int began = host.now_ms();
  CHECK(host.run_until(has_ended, 25000));
  CHECK_BETWEEN(host.now_ms() - began, 19900, 20500);
  CHECK_EQUAL(host.state().time, 20000);
  CHECK_EQUAL(host.state().playing, 0);
  CHECK_EQUAL(host.state().dropped, 0);
  CHECK_EQUAL(host.pictures_shown(), 600);
  CHECK(host.loudest_sample() > 1000);

  host.command(MEDIA_PLAY); // from the beginning again
  host.run(1000);
  CHECK_BETWEEN(host.state().time, 500, 1100);
}

void test_pause_and_seek() {
  SimulatedHost &host = fresh_host();
  host.open(SAMPLE);
  host.command(MEDIA_PLAY);
  host.run(3000);
  host.command(MEDIA_PAUSE);
  int paused_at = host.state().time;
  CHECK_BETWEEN(paused_at, 2500, 3000);
  host.run(2000);
  CHECK_EQUAL(host.state().time, paused_at);

  host.command(MEDIA_SEEK, 12000); // also when it stands: with a picture from there
  int pictures = host.pictures_shown();
  host.run(1000);
  CHECK_EQUAL(host.state().time, 12000);
  CHECK_EQUAL(host.state().seeks, 1);
  CHECK(host.pictures_shown() > pictures);

  host.command(MEDIA_PLAY);
  host.run(2000);
  CHECK_BETWEEN(host.state().time, 13500, 14100);

  host.command(MEDIA_SEEK, 99000); // beyond the end
  CHECK(host.run_until(has_ended, 3000));
}

void test_held() {
  SimulatedHost &host = fresh_host();
  host.open(SAMPLE);
  host.command(MEDIA_PLAY);
  host.run(3000);
  host.command(MEDIA_SET_HELD, 1); // a call comes
  int held_at = host.state().time;
  host.run(2000);
  CHECK_EQUAL(host.state().time, held_at);
  CHECK_EQUAL(host.state().playing, 0);
  CHECK_EQUAL(host.state().held, 1);
  host.command(MEDIA_SET_HELD, 0);
  host.run(2000);
  CHECK_BETWEEN(host.state().time, held_at + 1500, held_at + 2100);
  CHECK_EQUAL(host.state().held, 0);

  host.command(MEDIA_SET_HELD, 1); // somebody decides otherwise in the meantime
  host.command(MEDIA_PAUSE);
  host.command(MEDIA_SET_HELD, 0);
  CHECK_EQUAL(host.state().playing, 0);

  host.command(MEDIA_SET_HELD, 1); // a film that stands does not begin after a call
  CHECK_EQUAL(host.state().held, 0);
  host.command(MEDIA_SET_HELD, 0);
  CHECK_EQUAL(host.state().playing, 0);
}

void test_loop() {
  SimulatedHost &host = fresh_host();
  host.open(SAMPLE);
  host.command(MEDIA_SET_LOOP, 1);
  host.command(MEDIA_PLAY);
  host.command(MEDIA_SEEK, 18000);
  host.run(5000);
  CHECK_EQUAL(host.state().ended, 0);
  CHECK_BETWEEN(host.state().time, 2000, 3100);
}

void test_hidden() {
  SimulatedHost &host = fresh_host();
  host.open(SAMPLE);
  host.command(MEDIA_PLAY);
  host.run(2000);
  host.command(MEDIA_SET_VISIBLE, 0);
  host.run(500);
  int pictures = host.pictures_shown();
  long long samples = host.samples_played();
  host.run(4000);
  CHECK_EQUAL(host.pictures_shown(), pictures);       // no work for the processor ...
  CHECK(host.samples_played() - samples > 3 * 44100); // ... but the sound goes on
  host.command(MEDIA_SET_VISIBLE, 1);
  host.run(1500);
  CHECK(host.pictures_shown() > pictures + 10);
  host.command(MEDIA_SET_VISIBLE, 0);
  CHECK(host.run_until(has_ended, 15000));
}

// Decoding takes longer than the video lasts. The sound must not suffer.
void test_slow_processor() {
  SimulatedHost &host = fresh_host();
  host.step_cost_us = 20000;
  host.open(SAMPLE);
  host.command(MEDIA_PLAY);
  CHECK(host.run_until(has_ended, 40000));
  CHECK(host.pictures_shown() < 550);
  CHECK(host.pictures_shown() > 50);
  CHECK_BETWEEN(host.samples_played(), 19.5 * 44100, 20.5 * 44100);
}

void test_broken_connections() {
  SimulatedHost &host = fresh_host();
  host.files[SAMPLE].interrupted_answers = 3;
  host.files[SAMPLE].interrupted_after = 100000;
  host.open(SAMPLE);
  host.command(MEDIA_PLAY);
  CHECK(host.run_until(has_ended, 30000));
  CHECK_EQUAL(host.state().error, 0);
  CHECK_EQUAL(host.pictures_shown(), 600);

  fresh_host();
  host.files[SAMPLE].supports_ranges = false;
  host.files["https://a.test/moved"].redirect_to = "sample.mp4";
  host.open("https://a.test/moved");
  host.command(MEDIA_PLAY);
  CHECK(host.run_until(has_ended, 30000));
  CHECK_EQUAL(host.pictures_shown(), 600);
}

void test_errors() {
  SimulatedHost &host = fresh_host();
  host.open("https://a.test/nobody-there.mp4");
  CHECK(host.run_until(has_error, 20000));
  CHECK_EQUAL(host.state().error, (int)MEDIA_ERROR_NETWORK);

  host.files["https://a.test/page"].body = "<html>" + std::string(100000, ' ') + "</html>";
  host.open("https://a.test/page");
  CHECK(host.run_until(has_error, 20000));
  CHECK_EQUAL(host.state().error, (int)MEDIA_ERROR_UNSUPPORTED);

  host.open(SAMPLE); // an error is over when something else is opened
  host.run(1000);
  CHECK_EQUAL(host.state().error, 0);
  CHECK_EQUAL(host.state().ready, (int)MEDIA_READY_PLAYABLE);
}
