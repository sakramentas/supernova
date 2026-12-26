// SPDX-License-Identifier: MIT
#include "media/hls_playlist.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "media/http_headers.h"
#include "media/url.h"

using std::string;

// ---- lines and attributes ----

static bool starts_with(const string &line, const char *prefix) {
  return line.compare(0, strlen(prefix), prefix) == 0;
}

// The lines without the white space around them, and without the empty ones.
static std::vector<string> split_lines(const string &text) {
  std::vector<string> lines;
  auto is_space = [](char c) { return (unsigned char)c <= ' '; };
  size_t at = 0;
  while (at < text.size()) {
    size_t line_end = std::min(text.find('\n', at), text.size());
    size_t from = at;
    size_t to = line_end;
    while (to > from && is_space(text[to - 1])) {
      to--;
    }
    while (from < to && is_space(text[from])) {
      from++;
    }
    if (to > from) {
      lines.push_back(text.substr(from, to - from));
    }
    at = line_end + 1;
  }
  return lines;
}

// The value of an attribute in a line like #EXT-X-KEY:METHOD=AES-128,URI="key.bin", without the
// quotation marks; "" when the line does not have it.
static string attribute(const string &line, const char *name) {
  size_t colon = line.find(':');
  size_t at = colon == string::npos ? line.size() : colon + 1;
  while (at < line.size()) {
    while (at < line.size() && line[at] == ' ') {
      at++;
    }
    size_t equals = line.find('=', at);
    if (equals == string::npos) {
      break;
    }
    // Commas may stand between quotation marks.
    bool quoted = equals + 1 < line.size() && line[equals + 1] == '"';
    size_t value = quoted ? equals + 2 : equals + 1;
    size_t value_end = std::min(line.find(quoted ? '"' : ',', value), line.size());
    if (line.compare(at, equals - at, name) == 0) {
      return line.substr(value, value_end - value);
    }
    size_t comma = line.find(',', value_end);
    at = comma == string::npos ? line.size() : comma + 1;
  }
  return "";
}

bool is_playlist(const string &text) {
  size_t start = starts_with(text, "\xef\xbb\xbf") ? 3 : 0; // some editors write this mark
  return text.compare(start, 7, "#EXTM3U") == 0;
}

bool is_master_playlist(const string &text) {
  return text.find("#EXT-X-STREAM-INF") != string::npos;
}

// ---- master playlists ----

// The video is at most 748 pixels wide on the unit's screen, and its processor is slow.
static const int MAX_PIXELS_WANTED = 854 * 480;

// The most that the network and the processor manage when the playlist does not say how large the
// pictures are, in bits per second.
static const int MAX_BANDWIDTH_WANTED = 1500000;

// One of the sounds that a master playlist offers for its videos.
struct AudioRendition {
  string group;
  string url; // empty: this sound is in the files of the video
};

// "pt" of "pt-BR"
static string main_language(const string &code) {
  return code.substr(0, code.find('-'));
}

// The renditions, the ones to be preferred first.
static std::vector<AudioRendition> read_audio_renditions(const std::vector<string> &lines,
                                                         const string &base_url,
                                                         const string &language) {
  std::vector<AudioRendition> renditions;
  bool preferred_language_found = false;
  for (const string &line : lines) {
    if (!starts_with(line, "#EXT-X-MEDIA:") || attribute(line, "TYPE") != "AUDIO") {
      continue;
    }
    string link = attribute(line, "URI");
    AudioRendition rendition = {attribute(line, "GROUP-ID"),
                                link.empty() ? "" : join_url(base_url, link)};
    bool preferred_language =
        !language.empty() && main_language(attribute(line, "LANGUAGE")) == main_language(language);
    bool is_default = attribute(line, "DEFAULT") == "YES";
    if (preferred_language || (is_default && !preferred_language_found)) {
      renditions.insert(renditions.begin(), rendition);
    } else {
      renditions.push_back(rendition);
    }
    preferred_language_found |= preferred_language;
  }
  return renditions;
}

static bool names_unknown_codec(const string &codecs) {
  // HEVC, Dolby Vision, AV1 and Dolby Digital: src/media has no decoders for them.
  for (const char *codec : {"hvc1", "hev1", "dvh1", "dvhe", "av01", "ac-3", "ec-3"}) {
    if (codecs.find(codec) != string::npos) {
      return true;
    }
  }
  return false;
}

// Reads the line #EXT-X-STREAM-INF. audio_url is the name of a group for the moment.
static HlsVariant read_variant(const string &line) {
  HlsVariant variant;
  variant.bandwidth = atoi(attribute(line, "BANDWIDTH").c_str());
  sscanf(attribute(line, "RESOLUTION").c_str(), "%dx%d", &variant.width, &variant.height);
  string codecs = attribute(line, "CODECS");
  variant.playable = !names_unknown_codec(codecs);
  bool has_video = codecs.empty() || variant.width || codecs.find("avc") != string::npos ||
                   codecs.find("vp") != string::npos;
  if (!has_video) {
    variant.bandwidth = 1; // sound only: the last resort
  }
  variant.audio_url = attribute(line, "AUDIO");
  return variant;
}

// How much we want this variant. Every class of variants has its own range of numbers.
static double score(const HlsVariant &variant) {
  if (!variant.playable) {
    return -1;
  }
  double pixels = variant.width * (double)variant.height;
  if (pixels > 0) {
    // As large as its place on the screen, but not larger. Otherwise the smallest.
    return pixels <= MAX_PIXELS_WANTED ? 1e9 + pixels + variant.bandwidth * 1e-9 : 1e8 - pixels;
  }
  return variant.bandwidth <= MAX_BANDWIDTH_WANTED ? 1e7 + variant.bandwidth
                                                   : 1e7 - variant.bandwidth * 1e-3;
}

HlsVariant choose_variant(const string &text, const string &base_url, const string &language) {
  std::vector<string> lines = split_lines(text);
  HlsVariant best;
  for (size_t i = 0; i < lines.size(); i++) {
    if (!starts_with(lines[i], "#EXT-X-STREAM-INF:")) {
      continue;
    }
    HlsVariant variant = read_variant(lines[i]);
    do { // the address stands in the next line that is not a comment
      i++;
    } while (i < lines.size() && lines[i][0] == '#');
    if (i < lines.size() && score(variant) > score(best)) {
      best = variant;
      best.video_url = join_url(base_url, lines[i]);
    }
  }

  string audio_group = best.audio_url;
  best.audio_url.clear();
  for (const AudioRendition &rendition : read_audio_renditions(lines, base_url, language)) {
    if (rendition.group == audio_group && rendition.url != best.video_url) {
      best.audio_url = rendition.url;
      break;
    }
  }
  return best;
}

// ---- media playlists ----

// Reads "length@offset". Without an offset the range begins at default_from.
static ByteRange read_byte_range(const char *text, long long default_from) {
  long long length = 0;
  long long offset = -1;
  sscanf(text, "%lld@%lld", &length, &offset);
  ByteRange range;
  range.from = offset >= 0 ? offset : default_from;
  range.end = range.from + length;
  return range;
}

// Hexadecimal digits without the "0x"; when there are fewer than 32, zeros stand before them.
static void read_iv(const string &digits, unsigned char iv[16]) {
  size_t count = std::min(digits.size(), (size_t)32);
  for (size_t i = 0; i < count; i++) {
    char digit = ascii_lower(digits[digits.size() - 1 - i]);
    int value = digit <= '9' ? digit - '0' : digit - 'a' + 10;
    iv[15 - i / 2] |= (unsigned char)(i % 2 ? value << 4 : value);
  }
}

// Without an IV in the playlist it is the number of the segment, as a big-endian integer.
static void make_iv_from_number(int number, unsigned char iv[16]) {
  for (int i = 0; i < 4; i++) {
    iv[15 - i] = (unsigned char)((unsigned)number >> 8 * i);
  }
}

namespace {

// Goes through the lines of a media playlist. Most tags hold for the segment that follows, some
// for all segments from there on.
class SegmentReader {
public:
  SegmentReader(HlsPlaylist &playlist, const string &base_url)
      : playlist_(playlist), base_url_(base_url) {
    if (!playlist.segments.empty()) {
      const HlsSegment &last = playlist.segments.back();
      last_known_number_ = last.number;
      start_ = last.start + last.duration;
    }
  }

  void read_line(const string &line) {
    if (line[0] != '#') {
      add_segment(line);
      return;
    }
    size_t name_end = line.find(':');
    const char *value = name_end == string::npos ? "" : line.c_str() + name_end + 1;
    string name = line.substr(0, name_end);
    if (name == "#EXTINF") {
      next_.duration = atof(value);
    } else if (name == "#EXT-X-MEDIA-SEQUENCE") {
      number_ = atoi(value);
    } else if (name == "#EXT-X-TARGETDURATION") {
      playlist_.target_duration = std::max(1.0, atof(value));
    } else if (name == "#EXT-X-DISCONTINUITY") {
      next_.discontinuity = true;
    } else if (name == "#EXT-X-ENDLIST") {
      playlist_.complete = true;
    } else if (name == "#EXT-X-BYTERANGE") {
      next_.range = read_byte_range(value, last_range_end_);
      last_range_end_ = next_.range.end;
    } else if (name == "#EXT-X-KEY") {
      read_key(line);
    } else if (name == "#EXT-X-MAP") {
      read_init_section(line);
    }
  }

private:
  void read_key(const string &line) {
    string method = attribute(line, "METHOD");
    string iv = attribute(line, "IV");
    next_.key_url = method == "AES-128" ? join_url(base_url_, attribute(line, "URI")) : "";
    if (method != "AES-128" && method != "NONE") {
      playlist_.needs_license = true; // SAMPLE-AES and its like
    }
    iv_digits_ = iv.size() > 2 ? iv.substr(2) : "";
  }

  void read_init_section(const string &line) {
    next_.init_url = join_url(base_url_, attribute(line, "URI"));
    string range = attribute(line, "BYTERANGE");
    next_.init_range = range.empty() ? ByteRange() : read_byte_range(range.c_str(), 0);
  }

  void add_segment(const string &link) {
    int number = number_++;
    if (number > last_known_number_) {
      HlsSegment segment = next_;
      segment.url = join_url(base_url_, link);
      segment.number = number;
      segment.start = start_;
      if (!segment.key_url.empty() && iv_digits_.empty()) {
        make_iv_from_number(number, segment.iv);
      }
      read_iv(iv_digits_, segment.iv);
      if (last_known_number_ >= 0 && number > last_known_number_ + 1) {
        segment.discontinuity = true; // some went by while we did not look
      }
      playlist_.segments.push_back(segment);
      start_ += segment.duration;
      last_known_number_ = number;
    }
    // The key and the initialisation section hold on, the rest was for this segment only.
    next_.range = ByteRange();
    next_.duration = 0;
    next_.discontinuity = false;
  }

  HlsPlaylist &playlist_;
  const string &base_url_;
  HlsSegment next_; // what the lines have said so far about the next segment
  string iv_digits_;
  int number_ = 0;
  int last_known_number_ = -1;
  double start_ = 0;
  long long last_range_end_ = 0;
};

} // namespace

bool HlsPlaylist::read(const string &text, const string &base_url) {
  std::vector<string> lines = split_lines(text);
  if (lines.empty() || !is_playlist(lines[0])) {
    return false;
  }
  SegmentReader reader(*this, base_url);
  for (const string &line : lines) {
    reader.read_line(line);
  }
  return true;
}

double HlsPlaylist::duration() const {
  if (!complete || segments.empty()) {
    return -1;
  }
  return segments.back().start + segments.back().duration;
}
