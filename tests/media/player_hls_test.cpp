// SPDX-License-Identifier: MIT
//
// The player with HLS, on the simulated host. A segment here is the whole sample, 20 seconds:
// the player does not mind that it is so long, and no other files are necessary.
extern "C" {
#include "libavutil/aes.h"
#include "libavutil/mem.h"
}

#include "check.h"
#include "sample.h"
#include "simulated_host.h"
#include "tests.h"

using std::string;

static const char *const LIST = "https://a.test/tv/list.m3u8";
static const string SEGMENT = "#EXTINF:20,\nsample.mp4\n";

static bool has_ended(const MediaState &state) {
  return state.ended;
}

static SimulatedHost &fresh_host() {
  SimulatedHost &host = SimulatedHost::instance();
  host.reset_network();
  host.files["https://a.test/tv/sample.mp4"].body = sample_video();
  return host;
}

void test_discontinuity() {
  SimulatedHost &host = fresh_host();
  // The part in the middle cannot be read and is left out.
  host.files["https://a.test/tv/broken.mp4"].body = string(50000, 'x');
  host.files[LIST].body = "#EXTM3U\n" + SEGMENT +
                          "#EXT-X-DISCONTINUITY\n#EXTINF:1,\nbroken.mp4\n"
                          "#EXT-X-DISCONTINUITY\n" +
                          SEGMENT + "#EXT-X-ENDLIST\n";
  host.open(LIST);
  host.command(MEDIA_PLAY);
  host.run(1000);
  CHECK_EQUAL(host.state().duration, 41000);
  CHECK(host.run_until(has_ended, 45000));
  CHECK_EQUAL(host.state().error, 0);
  CHECK_EQUAL(host.pictures_shown(), 1200);

  host.command(MEDIA_SEEK, 30000);
  host.command(MEDIA_PLAY);
  host.run(2000);
  CHECK_EQUAL(host.state().ended, 0);
}

static void open_with_own_sound(SimulatedHost &host, const string &sound) {
  host.files["https://a.test/tv/sound.mp4"].body = sound;
  host.files["https://a.test/tv/pictures.m3u8"].body = "#EXTM3U\n" + SEGMENT + "#EXT-X-ENDLIST\n";
  host.files["https://a.test/tv/sound.m3u8"].body =
      "#EXTM3U\n#EXTINF:20,\nsound.mp4\n#EXT-X-ENDLIST\n";
  host.files[LIST].body = "#EXTM3U\n"
                          "#EXT-X-MEDIA:TYPE=AUDIO,GROUP-ID=\"a\",URI=\"sound.m3u8\"\n"
                          "#EXT-X-STREAM-INF:BANDWIDTH=500000,RESOLUTION=640x360,AUDIO=\"a\"\n"
                          "pictures.m3u8\n";
  host.open(LIST);
  host.command(MEDIA_PLAY);
}

void test_sound_in_own_files() {
  SimulatedHost &host = fresh_host();
  open_with_own_sound(host, sample_video());
  CHECK(host.run_until(has_ended, 25000));
  CHECK_EQUAL(host.pictures_shown(), 600);
  CHECK(host.samples_played() > 19 * 44100);
  CHECK(host.loudest_sample() > 1000);
}

// The clock is the sound. It must not stand still when the pictures last longer.
void test_sound_ends_early() {
  SimulatedHost &host = fresh_host();
  open_with_own_sound(host, sample_video().substr(0, sample_video().size() / 2));
  CHECK(host.run_until(has_ended, 25000));
  CHECK_EQUAL(host.pictures_shown(), 600);
  CHECK_EQUAL(host.state().time, 20000);
}

// AES-128 in CBC mode. As HLS wants it, the last block is filled up with the number of bytes
// that were added.
static string encrypt(string text, const string &key, const string &iv) {
  char added = (char)(16 - text.size() % 16);
  text.append((size_t)added, added);
  string encrypted(text.size(), 0);
  AVAES *aes = av_aes_alloc();
  string chain = iv;
  av_aes_init(aes, (const uint8_t *)key.data(), 128, 0);
  av_aes_crypt(aes, (uint8_t *)encrypted.data(), (const uint8_t *)text.data(),
               (int)(text.size() / 16), (uint8_t *)chain.data(), 0);
  av_free(aes);
  return encrypted;
}

void test_encrypted() {
  SimulatedHost &host = fresh_host();
  const string key = "0123456789abcdef";
  const string iv(16, '\x11');
  host.files["https://a.test/tv/key"].body = key;
  host.files["https://a.test/tv/secret.mp4"].body = encrypt(sample_video(), key, iv);
  const string key_line = "#EXT-X-KEY:METHOD=AES-128,URI=\"key\","
                          "IV=0x11111111111111111111111111111111\n";
  host.files[LIST].body = "#EXTM3U\n" + key_line + "#EXTINF:20,\nsecret.mp4\n#EXT-X-ENDLIST\n";
  host.open(LIST);
  host.command(MEDIA_PLAY);
  CHECK(host.run_until(has_ended, 25000));
  CHECK_EQUAL(host.pictures_shown(), 600);

  // What needs a licence is refused.
  host.files[LIST].body = "#EXTM3U\n#EXT-X-KEY:METHOD=SAMPLE-AES,URI=\"skd://x\"\n" + SEGMENT;
  host.open(LIST);
  host.run(2000);
  CHECK_EQUAL(host.state().error, (int)MEDIA_ERROR_UNSUPPORTED);
}

// A playlist that gets a second part after ten seconds, and its end with it.
void test_live() {
  SimulatedHost &host = fresh_host();
  int began = host.now_ms();
  host.files[LIST].body = "#EXTM3U\n#EXT-X-TARGETDURATION:3\n" + SEGMENT;
  host.before_request = [&](const string &url) {
    if (url == LIST && host.now_ms() > began + 10000) {
      host.files[LIST].body = "#EXTM3U\n#EXT-X-TARGETDURATION:3\n" + SEGMENT +
                              "#EXT-X-DISCONTINUITY\n" + SEGMENT + "#EXT-X-ENDLIST\n";
    }
  };
  host.open(LIST);
  host.command(MEDIA_PLAY);
  // There is nothing to seek in, but it must go on. The command comes while the player waits for
  // the playlist to grow.
  host.command_at(5000, MEDIA_SEEK, 1000);
  host.run(5000);
  CHECK_EQUAL(host.state().duration, -1);
  CHECK_BETWEEN(host.state().time, 4500, 5100);
  CHECK(host.run_until(has_ended, 40000));
  CHECK_EQUAL(host.state().error, 0);
  CHECK_EQUAL(host.state().duration, 40000);
  CHECK_BETWEEN(host.pictures_shown(), 1199, 1200);
}
