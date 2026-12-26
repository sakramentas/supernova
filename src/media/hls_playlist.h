// SPDX-License-Identifier: MIT
//
// Reads the playlists of HLS (RFC 8216). A master playlist names variants of one video in
// different qualities; a media playlist names the small files, called segments, that make up one
// of them. This file knows only text; HlsSource fetches what the playlists name.
#pragma once

#include <string>
#include <vector>

// Does this text begin like a playlist?
bool is_playlist(const std::string &text);

// Does this playlist name variants rather than segments?
bool is_master_playlist(const std::string &text);

// ---- master playlists ----

struct HlsVariant {
  std::string video_url; // with the sound in it, unless audio_url is set
  std::string audio_url; // the sound comes by itself; "" when it does not
  int width = 0;
  int height = 0;
  int bandwidth = 0;     // bits per second
  bool playable = false; // the player has a decoder for it
};

// Chooses the variant that suits the unit's screen best, and the sound that belongs to it.
// base_url: the address of the playlist. language: of the sound, such as "pt-BR"; without it, or if
// there is none in this language, the playlist's own choice counts. playable is false when there is
// nothing for us.
HlsVariant choose_variant(const std::string &text, const std::string &base_url,
                          const std::string &language);

// ---- media playlists ----

// The bytes from..end of a file. end is the first one that does not belong to it, -1 means that
// everything does.
struct ByteRange {
  long long from = 0;
  long long end = -1;
};

struct HlsSegment {
  std::string url;
  ByteRange range;
  int number = 0;             // counts on when a live playlist is read again
  double start = 0;           // seconds from the first segment of the playlist
  double duration = 0;        // seconds
  bool discontinuity = false; // the time stamps, and perhaps the format, begin anew here

  std::string init_url; // of MP4 segments: the file with the headers for them, or ""
  ByteRange init_range;

  std::string key_url; // not encrypted when ""
  unsigned char iv[16] = {};
};

struct HlsPlaylist {
  std::vector<HlsSegment> segments;
  double target_duration = 6; // seconds; how often a live playlist grows, roughly
  bool complete = false;      // nothing will be added any more: it is not live, or not any more
  bool needs_license = false; // encrypted in a way that only licensed players can undo

  // Reads the text of the playlist at base_url. A live playlist is read again and again; the
  // segments that were not known yet are appended then. Returns false if it is no playlist.
  bool read(const std::string &text, const std::string &base_url);

  // In seconds, or -1 as long as the end is not known.
  double duration() const;
};
