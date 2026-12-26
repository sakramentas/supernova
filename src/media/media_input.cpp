// SPDX-License-Identifier: MIT
#include "media/media_input.h"

#include "media/host_access.h"
#include "media/open_source.h"

using std::string;

// Sound and pictures from two files are read side by side; one may be ahead by so much.
static const int64_t MAX_LEAD_US = 3000000;

// What went wrong with a file, or `otherwise` when the file itself does not know.
static MediaInput::Error error_of(const Demuxer &demuxer, int otherwise, const char *reason) {
  if (host->interrupted()) {
    return MediaInput::Error();
  }
  int error = demuxer.source_error();
  return {error ? error : otherwise, reason};
}

// ---- opening and closing ----

void MediaInput::close() {
  main_file_.close();
  audio_file_.close();
  segment_times_ = SegmentTimeBase();
}

bool MediaInput::open(const string &url, const string &headers, Error *error) {
  string audio_url;
  if (!open_source_into(&main_file_, url, headers, &audio_url, error)) {
    return false;
  }
  if (!audio_url.empty()) {
    string ignored;
    if (!open_source_into(&audio_file_, audio_url, headers, &ignored, error)) {
      return false;
    }
  }
  return open_formats(error);
}

bool MediaInput::open_source_into(Demuxer *demuxer, const string &url, const string &headers,
                                  string *audio_url, Error *error) {
  OpenedSource opened = open_source(url, headers);
  if (!opened.file && !opened.playlist) {
    *error = {opened.error, opened.reason};
    return false;
  }
  *audio_url = opened.audio_url;
  demuxer->set_source(std::move(opened));
  return true;
}

bool MediaInput::open_formats(Error *error) {
  request_ahead();
  for (Demuxer *demuxer : {&main_file_, &audio_file_}) {
    if (demuxer->has_source() && !open_format(*demuxer)) {
      *error = error_of(*demuxer, MEDIA_ERROR_UNSUPPORTED, "not a kind of file that is known here");
      return false;
    }
  }
  return true;
}

// Both bring their bytes over the same line. The sound is small, so it goes before the pictures.
void MediaInput::request_ahead() {
  audio_file_.request_ahead();
  main_file_.request_ahead();
}

bool MediaInput::open_format(Demuxer &demuxer) {
  auto streams = Demuxer::Streams::ALL;
  if (audio_file_.has_source()) {
    streams =
        &demuxer == &audio_file_ ? Demuxer::Streams::AUDIO_ONLY : Demuxer::Streams::VIDEO_ONLY;
  }
  return demuxer.open_format(streams, &segment_times_);
}

void MediaInput::drop_audio_stream() {
  Demuxer &source = audio_file_.has_source() ? audio_file_ : main_file_;
  source.drop_audio_stream();
}

// ---- seeking ----

MediaInput::SeekResult MediaInput::seek(int64_t time_us, Error *error) {
  // Both playlists first, so that the requests of both are under way before one is waited for.
  bool main_playlist_moved = main_file_.seek_playlist(time_us);
  bool audio_playlist_moved = audio_file_.seek_playlist(time_us);
  request_ahead();
  SeekResult result = SeekResult::NOT_POSSIBLE;
  for (Demuxer *demuxer : {&main_file_, &audio_file_}) {
    if (!demuxer->has_source()) {
      continue;
    }
    if (!demuxer->is_playlist()) {
      if (demuxer->seek_file(time_us)) {
        result = SeekResult::MOVED;
      }
      continue;
    }
    bool moved = demuxer == &main_file_ ? main_playlist_moved : audio_playlist_moved;
    if (!moved) {
      continue;
    }
    if (!open_format(*demuxer)) {
      *error = error_of(*demuxer, MEDIA_ERROR_DECODE, "it does not go on at the new time");
      return SeekResult::FAILED;
    }
    result = SeekResult::MOVED;
  }
  return result;
}

// ---- reading ----

static bool is_too_far_ahead(const Track &own, const Track &other) {
  return other.is_open() && !other.complete() &&
         own.loaded_until_us() > other.loaded_until_us() + MAX_LEAD_US;
}

bool MediaInput::read_packets(Track *video, Track *audio, Error *error) {
  bool did_something = false;
  for (Demuxer *demuxer : {&main_file_, &audio_file_}) {
    if (!demuxer->has_source() || demuxer->ended() || !demuxer->ready()) {
      continue;
    }
    if (audio_file_.has_source()) {
      bool is_main = demuxer == &main_file_;
      if (is_main ? is_too_far_ahead(*video, *audio) : is_too_far_ahead(*audio, *video)) {
        continue;
      }
    }
    read_packet(*demuxer, video, audio, error);
    did_something = true;
  }
  return did_something;
}

void MediaInput::read_packet(Demuxer &demuxer, Track *video, Track *audio, Error *error) {
  PacketPtr packet;
  switch (demuxer.read_packet(&packet)) {
  case Demuxer::ReadResult::VIDEO:
    video->add(std::move(packet));
    break;
  case Demuxer::ReadResult::AUDIO:
    audio->add(std::move(packet));
    break;
  case Demuxer::ReadResult::OTHER:
  case Demuxer::ReadResult::INTERRUPTED:
    break;
  case Demuxer::ReadResult::DISCONTINUITY: // perhaps another kind of file; the decoders stay
    // What cannot be read is left out when there is something else behind it.
    if (!open_format(demuxer) && !host->interrupted() && !demuxer.skip_to_next_part()) {
      handle_end(demuxer, video, audio, error);
    }
    break;
  case Demuxer::ReadResult::END:
    handle_end(demuxer, video, audio, error);
    break;
  }
}

// What was read before is still played, even when the end came too early.
void MediaInput::handle_end(Demuxer &demuxer, Track *video, Track *audio, Error *error) {
  if (demuxer.source_error()) {
    log_line("[media] the rest does not come");
    if (video->empty() && audio->empty()) {
      *error = {demuxer.source_error(), "it stopped"};
    }
  }
  demuxer.set_ended();
  if (&demuxer == &main_file_) {
    video->set_complete();
  }
  if (&demuxer == &audio_source()) {
    audio->set_complete();
  }
}
