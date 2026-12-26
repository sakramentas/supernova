// SPDX-License-Identifier: MIT
#include "check.h"
#include "media/hls_playlist.h"
#include "tests.h"

using std::string;

static const char *const BASE = "https://a.test/tv/main.m3u8";

void test_playlist_kinds() {
  CHECK(is_playlist("#EXTM3U\n#EXTINF:3,\nx.ts\n"));
  CHECK(is_playlist("\xef\xbb\xbf#EXTM3U\n"));
  CHECK(!is_playlist("<html>#EXTM3U</html>"));
  CHECK(!is_playlist(""));
  CHECK(is_master_playlist("#EXTM3U\n#EXT-X-STREAM-INF:BANDWIDTH=1\nx.m3u8\n"));
  CHECK(!is_master_playlist("#EXTM3U\n#EXTINF:3,\nx.ts\n"));
}

// ---- master playlists ----

static string variant(const string &attributes, const string &name) {
  return "#EXT-X-STREAM-INF:" + attributes + "\n" + name + "\n";
}

static string chosen(const string &variants) {
  HlsVariant best = choose_variant("#EXTM3U\n" + variants, BASE, "");
  return best.playable ? best.video_url : "nothing";
}

void test_choice_of_quality() {
  string small = variant("BANDWIDTH=400000,RESOLUTION=426x240", "240.m3u8");
  string medium = variant("BANDWIDTH=1200000,RESOLUTION=854x480", "480.m3u8");
  string large = variant("BANDWIDTH=5000000,RESOLUTION=1920x1080", "1080.m3u8");
  // The best that the screen can show, in whatever order they come
  CHECK_EQUAL(chosen(small + medium + large), "https://a.test/tv/480.m3u8");
  CHECK_EQUAL(chosen(large + medium + small), "https://a.test/tv/480.m3u8");
  // Everything is larger than the screen: the smallest
  string huge = variant("BANDWIDTH=9000000,RESOLUTION=3840x2160", "2160.m3u8");
  CHECK_EQUAL(chosen(huge + large), "https://a.test/tv/1080.m3u8");
  // Without sizes the bandwidth decides
  CHECK_EQUAL(chosen(variant("BANDWIDTH=300000", "a") + variant("BANDWIDTH=1400000", "b") +
                     variant("BANDWIDTH=4000000", "c")),
              "https://a.test/tv/b");
  // A kind of video that cannot be decoded
  string hevc =
      variant("BANDWIDTH=900000,RESOLUTION=854x480,CODECS=\"hvc1.1.6.L90,mp4a.40.2\"", "hevc.m3u8");
  CHECK_EQUAL(chosen(hevc + small), "https://a.test/tv/240.m3u8");
  CHECK_EQUAL(chosen(hevc), "nothing");
}

void test_separate_sound() {
  auto sound = [](const string &group, const string &language, const string &more) {
    return "#EXT-X-MEDIA:TYPE=AUDIO,GROUP-ID=\"" + group + "\",LANGUAGE=\"" + language +
           "\",NAME=\"a, b\"" + more + "\n";
  };
  string video = variant("BANDWIDTH=800000,RESOLUTION=640x360,AUDIO=\"hi\"", "video.m3u8");
  auto chosen_sound = [&](const string &sounds, const string &wanted = "") {
    return choose_variant("#EXTM3U\n" + sounds + video, BASE, wanted).audio_url;
  };
  CHECK_EQUAL(chosen_sound(""), "");
  // This sound is in the files of the video.
  CHECK_EQUAL(chosen_sound(sound("hi", "en", ",DEFAULT=YES")), "");
  // Of another group
  CHECK_EQUAL(chosen_sound(sound("lo", "en", ",URI=\"en.m3u8\"")), "");
  CHECK_EQUAL(
      chosen_sound(sound("lo", "en", ",URI=\"lo.m3u8\"") + sound("hi", "en", ",URI=\"hi.m3u8\"")),
      "https://a.test/tv/hi.m3u8");
  // The default one goes before others
  CHECK_EQUAL(chosen_sound(sound("hi", "fr", ",URI=\"fr.m3u8\"") +
                           sound("hi", "en", ",DEFAULT=YES,URI=\"en.m3u8\"")),
              "https://a.test/tv/en.m3u8");
  CHECK_EQUAL(
      chosen_sound(sound("hi", "fr", ",URI=\"fr.m3u8\"") + sound("hi", "en", ",DEFAULT=YES")), "");
  // The chosen language goes before the default one, also when it is spoken elsewhere
  string three = sound("hi", "en", ",DEFAULT=YES,URI=\"en.m3u8\"") +
                 sound("hi", "pt-PT", ",URI=\"pt.m3u8\"") + sound("hi", "fr", ",URI=\"fr.m3u8\"");
  CHECK_EQUAL(chosen_sound(three, "pt-BR"), "https://a.test/tv/pt.m3u8");
  CHECK_EQUAL(chosen_sound(three, "fr"), "https://a.test/tv/fr.m3u8");
  CHECK_EQUAL(chosen_sound(three, "de"), "https://a.test/tv/en.m3u8");
}

// ---- media playlists ----

static HlsPlaylist playlist_of(const string &lines) {
  HlsPlaylist playlist;
  CHECK(playlist.read("#EXTM3U\n" + lines, BASE));
  return playlist;
}

void test_segments() {
  HlsPlaylist playlist = playlist_of("#EXT-X-TARGETDURATION:4\r\n"
                                     "#EXTINF:4.0,a title\r\n"
                                     "0.ts\r\n"
                                     "\r\n"
                                     "# a remark\r\n"
                                     "#EXTINF:3.5,\r\n"
                                     "1.ts\r\n"
                                     "#EXT-X-DISCONTINUITY\r\n"
                                     "#EXTINF:2,\r\n"
                                     "/other/2.ts\r\n"
                                     "#EXT-X-ENDLIST\r\n");
  CHECK(playlist.complete);
  CHECK(!playlist.needs_license);
  CHECK_EQUAL(playlist.target_duration, 4);
  CHECK_EQUAL(playlist.duration(), 9.5);
  CHECK_EQUAL(playlist.segments.size(), 3u);
  CHECK_EQUAL(playlist.segments[1].url, "https://a.test/tv/1.ts");
  CHECK_EQUAL(playlist.segments[1].start, 4);
  CHECK(!playlist.segments[1].discontinuity);
  CHECK_EQUAL(playlist.segments[2].url, "https://a.test/other/2.ts");
  CHECK_EQUAL(playlist.segments[2].start, 7.5);
  CHECK(playlist.segments[2].discontinuity);

  HlsPlaylist none;
  CHECK(!none.read("<h1>Not found</h1>", BASE));
}

void test_ranges_and_init_sections() {
  HlsPlaylist playlist = playlist_of("#EXT-X-MAP:URI=\"all.mp4\",BYTERANGE=\"700@0\"\n"
                                     "#EXTINF:3,\n#EXT-X-BYTERANGE:1000@700\nall.mp4\n"
                                     "#EXTINF:3,\n#EXT-X-BYTERANGE:500\nall.mp4\n"
                                     "#EXTINF:3,\nwhole.mp4\n");
  CHECK_EQUAL(playlist.segments.size(), 3u);
  CHECK_EQUAL(playlist.segments[0].init_url, "https://a.test/tv/all.mp4");
  CHECK_EQUAL(playlist.segments[0].init_range.from, 0);
  CHECK_EQUAL(playlist.segments[0].init_range.end, 700);
  CHECK_EQUAL(playlist.segments[0].range.from, 700);
  CHECK_EQUAL(playlist.segments[0].range.end, 1700);
  // Without a place it goes on behind the segment before
  CHECK_EQUAL(playlist.segments[1].range.from, 1700);
  CHECK_EQUAL(playlist.segments[1].range.end, 2200);
  CHECK_EQUAL(playlist.segments[2].range.from, 0);
  CHECK_EQUAL(playlist.segments[2].range.end, -1);
}

void test_keys() {
  HlsPlaylist playlist = playlist_of(
      "#EXT-X-MEDIA-SEQUENCE:258\n"
      "#EXTINF:3,\nclear.ts\n"
      "#EXT-X-KEY:METHOD=AES-128,URI=\"key.bin\"\n"
      "#EXTINF:3,\nnumber.ts\n"
      "#EXT-X-KEY:METHOD=AES-128,URI=\"key.bin\",IV=0x000102030405060708090A0B0C0D0E0F\n"
      "#EXTINF:3,\ngiven.ts\n"
      "#EXT-X-KEY:METHOD=NONE\n"
      "#EXTINF:3,\nclear.ts\n");
  CHECK_EQUAL(playlist.segments.size(), 4u);
  CHECK_EQUAL(playlist.segments[0].key_url, "");
  CHECK_EQUAL(playlist.segments[1].key_url, "https://a.test/tv/key.bin");
  // The number of the segment, 259, stands in for the missing start value
  CHECK_EQUAL((int)playlist.segments[1].iv[14], 1);
  CHECK_EQUAL((int)playlist.segments[1].iv[15], 3);
  CHECK_EQUAL((int)playlist.segments[2].iv[0], 0);
  CHECK_EQUAL((int)playlist.segments[2].iv[15], 15);
  CHECK_EQUAL(playlist.segments[3].key_url, "");
  CHECK(!playlist.needs_license);

  CHECK(playlist_of("#EXT-X-KEY:METHOD=SAMPLE-AES,URI=\"skd://1\"\n#EXTINF:3,\nx.ts\n")
            .needs_license);
}

void test_live_playlist() {
  HlsPlaylist playlist;
  CHECK(playlist.read("#EXTM3U\n#EXT-X-MEDIA-SEQUENCE:7\n"
                      "#EXTINF:3,\n7.ts\n#EXTINF:3,\n8.ts\n",
                      BASE));
  CHECK(!playlist.complete);
  CHECK_EQUAL(playlist.duration(), -1);
  size_t known = playlist.segments.size();
  double end = playlist.segments.back().start + playlist.segments.back().duration;

  // The oldest one is gone, and a new one is there
  CHECK(playlist.read("#EXTM3U\n#EXT-X-MEDIA-SEQUENCE:8\n"
                      "#EXTINF:3,\n8.ts\n#EXTINF:3,\n9.ts\n#EXT-X-ENDLIST\n",
                      BASE));
  CHECK(playlist.complete);
  CHECK_EQUAL(playlist.segments.size(), known + 1);
  CHECK_EQUAL(playlist.segments.back().url, "https://a.test/tv/9.ts");
  CHECK_EQUAL(playlist.segments.back().start, end);
}
