// SPDX-License-Identifier: MIT
#include "media/player.h"

#include <algorithm>
#include <climits>

#include "media/host_access.h"
#include "media/http_stream.h"

using std::string;

static const int64_t US_PER_S = 1000000;

// How much is read ahead.
enum : size_t {
  MAX_VIDEO_BYTES = 2 << 20,
  MAX_AUDIO_BYTES = 1 << 20,
  MAX_BYTES = 3 << 20,
  // When a decoder has nothing at all: its packets may lie behind many of the other track.
  MAX_BYTES_WHEN_STARVED = 8 << 20,
  // Pictures that wait for the sound to come first, because the clock is the sound.
  MAX_VIDEO_BYTES_WITHOUT_CLOCK = 3 << 20,
};

static const int64_t MAX_AHEAD_US = 20 * US_PER_S;
// What has to be here before it runs: a little at the beginning, more after it got stuck.
static const int64_t START_AHEAD_US = 400000;
static const int64_t RESUME_AHEAD_US = 1500000;

// What step() returns, in milliseconds.
enum { WAIT_NOTHING = 0, WAIT_RUNNING = 8, WAIT_STANDING = 40, WAIT_CLOSED = 200 };

// There is one player, and work_while_waiting is a plain function.
static Player *the_player;

Player::Player() {
  the_player = this;
  work_while_waiting = [] { return the_player->decode(); };
}

// ---- opening and closing ----

void Player::fail(int error, const char *reason) {
  if (!error || state_.error) {
    return;
  }
  state_.error = error;
  state_.waiting = 0;
  clock_.run(false);
  log_line("[media] error %d: %s", error, reason);
}

void Player::close_media() {
  clock_.restart(0);
  frames_.discard_waiting();
  video_.close();
  audio_.close();
  input_.close();
  opened_ = false;
  restart_pending_ = false;
}

void Player::open(const char *url, const char *headers, int serial) {
  close_media();
  frames_.begin_video();
  url_ = url;
  headers_ = headers;
  state_ = MediaState{};
  state_.serial = serial;
  state_.duration = -1;
  play_wanted_ = false;
  loop_ = false;
  visible_ = true;
  seek_after_open_ms_ = -1;
  open_requested_ = true;
}

// Something remains to be played when only one of the two tracks has a decoder.
bool Player::open_decoders() {
  if (const AVStream *stream = input_.video_stream()) {
    if (video_.open(*stream)) {
      state_.width = video_.display_width();
      state_.height = video_.display_height();
      state_.has_video = 1;
    } else {
      input_.drop_video_stream();
    }
  }
  if (const AVStream *stream = input_.audio_stream()) {
    if (audio_.track.open(*stream->codecpar)) {
      state_.has_audio = 1;
    } else {
      audio_.close();
      input_.drop_audio_stream();
    }
  }
  if (!state_.has_audio && !state_.has_video) {
    fail(MEDIA_ERROR_UNSUPPORTED, "nothing in it that can be played");
    return false;
  }
  return true;
}

void Player::open_media() {
  close_media();
  MediaInput::Error error;
  if (!input_.open(url_, headers_, &error)) {
    fail(error.code, error.reason);
    return;
  }
  if (!open_decoders()) {
    return;
  }
  update_duration();
  restart_at(input_.start_time_us());
  opened_ = true;
  state_.ready = MEDIA_READY_METADATA;
  if (seek_after_open_ms_ > 0) {
    seek((int64_t)seek_after_open_ms_ * 1000);
  }
  seek_after_open_ms_ = -1;
}

// The decoders and the clock begin anew at this time.
void Player::restart_at(int64_t time_us) {
  clock_.restart(time_us);
  audio_.restart_at(time_us);
  video_.restart_at(time_us);
  restart_pending_ = false;
}

// ---- commands ----

void Player::play() {
  play_wanted_ = true;
  if (state_.ended) {
    seek(0);
  }
}

void Player::command(int command, int value) {
  switch (command) {
  case MEDIA_PLAY:
    state_.held = 0;
    play();
    break;
  case MEDIA_PAUSE:
    state_.held = 0;
    play_wanted_ = false;
    clock_.run(false);
    break;
  case MEDIA_SEEK:
    if (opened_ && !state_.error) {
      seek((int64_t)value * 1000);
    } else if (!state_.error) {
      seek_after_open_ms_ = value;
    }
    break;
  case MEDIA_SET_VISIBLE:
    set_visible(value);
    break;
  case MEDIA_SET_LOOP:
    loop_ = value;
    break;
  case MEDIA_SET_HELD:
    set_held(value);
    break;
  case MEDIA_CLOSE:
    close_media();
    frames_.begin_video();
    state_ = MediaState{};
    play_wanted_ = false;
    open_requested_ = false;
    break;
  }
  state_.playing = play_wanted_;
}

void Player::set_held(bool held) {
  if (held && play_wanted_) {
    state_.held = 1;
    play_wanted_ = false;
    clock_.run(false);
  } else if (!held && state_.held) {
    state_.held = 0;
    play();
  }
}

void Player::set_visible(bool visible) {
  if (visible && !visible_ && opened_) {
    video_.catch_up();
  }
  visible_ = visible;
}

namespace {

// While this object lives nothing is decoded in the background: the player is between two times.
class DecodingPause {
public:
  DecodingPause() : before_(work_while_waiting) {
    work_while_waiting = [] { return false; };
  }

  ~DecodingPause() { work_while_waiting = before_; }

private:
  bool (*before_)();
};

} // namespace

void Player::seek(int64_t time_us) {
  DecodingPause pause;
  clock_.run(false);
  if (state_.duration > 0) {
    // At the very end there would be no picture any more.
    time_us = std::min(time_us, (int64_t)state_.duration * 1000 - US_PER_S / 10);
  }
  time_us = std::max(time_us, (int64_t)0);
  MediaInput::Error error;
  MediaInput::SeekResult result = input_.seek(time_us, &error);
  if (result == MediaInput::SeekResult::FAILED) {
    fail(error.code, error.reason);
    return;
  }
  state_.seeks++;
  if (result == MediaInput::SeekResult::NOT_POSSIBLE) {
    return;
  }
  frames_.discard_waiting();
  restart_at(time_us);
  state_.ended = 0;
  state_.waiting = 0;
  state_.ready = MEDIA_READY_METADATA;
}

// ---- reading ----

// How long the player could go on with what has been read.
int64_t Player::loaded_ahead_us() const {
  int64_t ahead_us = INT64_MAX;
  const Track &video = video_.track;
  const Track &audio = audio_.track;
  if (video.is_open() && visible_ && !video.complete()) {
    ahead_us = std::min(ahead_us, video.loaded_until_us() - clock_.now_us());
  }
  if (audio.is_open() && !audio.complete()) {
    ahead_us = std::min(ahead_us, audio.loaded_until_us() - clock_.now_us());
  }
  return ahead_us;
}

bool Player::wants_packets() const {
  const Track &video = video_.track;
  const Track &audio = audio_.track;
  bool video_wants = video.is_open() && !video.complete();
  bool audio_wants = audio.is_open() && !audio.complete();
  size_t bytes = video.bytes() + audio.bytes();
  if ((video_wants && video.empty()) || (audio_wants && audio.empty())) {
    return bytes < MAX_BYTES_WHEN_STARVED;
  }
  bool has_room = (video_wants && video.bytes() < MAX_VIDEO_BYTES) ||
                  (audio_wants && audio.bytes() < MAX_AUDIO_BYTES);
  return has_room && bytes < MAX_BYTES && (loaded_ahead_us() < MAX_AHEAD_US || !clock_.rate());
}

bool Player::read_packets() {
  MediaInput::Error error;
  bool did_something = input_.read_packets(&video_.track, &audio_.track, &error);
  fail(error.code, error.reason);
  return did_something;
}

// ---- decoding ----

// Everything but the reading: this goes on while the player waits for the network. Returns false
// when there was nothing to do.
bool Player::decode() {
  if (!opened_ || state_.error) {
    return false;
  }
  // A gap in the sound is worse than a missing picture, so the sound comes first when little of
  // it is left.
  bool sound_is_urgent =
      audio_.track.is_open() && clock_.rate() && clock_.samples_waiting() < clock_.rate() / 2;
  int attempts = sound_is_urgent ? 64 : 4;
  bool did_something = false;
  while (attempts > 0 && audio_.work()) {
    did_something = true;
    attempts--;
  }
  if (audio_.track.drained() && !pictures_finished()) {
    audio_.add_silence(); // the clock is the sound, and the pictures still need it
  }
  if (decode_video()) {
    did_something = true;
  }
  if (!state_.error) {
    update_playback();
  }
  return did_something;
}

// Pictures get their time from the clock, and the clock is the sound. Returns false when the
// sound has to come first.
bool Player::prepare_clock() {
  if (clock_.rate()) {
    return true;
  }
  if (audio_.track.is_open()) {
    if (!audio_.track.drained() && video_.track.bytes() < MAX_VIDEO_BYTES_WITHOUT_CLOCK) {
      return false;
    }
    audio_.close(); // the file promised sound, but there is none
    state_.has_audio = 0;
  }
  clock_.open_silent();
  return true;
}

bool Player::decode_video() {
  if (!video_.track.is_open() || video_.track.drained()) {
    return false;
  }
  if (!visible_) {
    return video_.drop_old_packets();
  }
  if (!prepare_clock()) {
    return false;
  }
  bool did_something = video_.work();
  if (!video_.track.is_open()) { // it cannot be shown
    state_.has_video = 0;
    if (!audio_.track.is_open()) {
      fail(MEDIA_ERROR_UNSUPPORTED, "no picture");
    }
  }
  return did_something;
}

// ---- does it stand or run? ----

// The conditions below look at a track only as long as something of it is still to come.
bool Player::audio_is_active() const {
  return audio_.track.is_open() && !audio_.track.drained();
}

bool Player::video_is_active() const {
  return video_.track.is_open() && !video_.track.drained() && visible_;
}

// Is there enough to begin, or at least to show the first picture?
bool Player::can_begin() const {
  if (!clock_.rate()) {
    return false;
  }
  if (video_is_active() && !frames_.contents().has_picture) {
    return false;
  }
  return !audio_is_active() || clock_.samples_waiting() > clock_.rate() / 4;
}

// The network did not bring enough: better to stop than to stutter.
bool Player::is_starved() const {
  const Track &audio = audio_.track;
  const Track &video = video_.track;
  if (audio_is_active() && !audio.complete() && clock_.samples_waiting() < clock_.rate() / 50) {
    return true;
  }
  return video_is_active() && !video.complete() && video.empty() && !frames_.contents().waiting &&
         video_.samples_since_last_picture() > clock_.rate() / 10;
}

bool Player::has_enough_to_run() const {
  if (loaded_ahead_us() <= (clock_.has_run() ? RESUME_AHEAD_US : START_AHEAD_US)) {
    return false;
  }
  return !audio_is_active() || audio_.track.complete() ||
         clock_.samples_waiting() > clock_.rate() / 5;
}

bool Player::pictures_finished() const {
  if (!video_.track.is_open()) {
    return true;
  }
  if (!visible_) { // they are not decoded then
    return video_.track.complete() && clock_.now_us() >= video_.track.loaded_until_us();
  }
  return video_.finished();
}

bool Player::everything_played() const {
  bool sound_finished = !audio_.track.is_open() || audio_.finished();
  return sound_finished && pictures_finished();
}

void Player::update_playback() {
  if (state_.ready == MEDIA_READY_METADATA && can_begin()) {
    state_.ready = MEDIA_READY_PLAYABLE;
  }
  if (state_.ready < MEDIA_READY_PLAYABLE) {
    state_.waiting = play_wanted_;
    return;
  }
  if (state_.ended) {
    return;
  }

  if (clock_.running() && is_starved()) {
    clock_.run(false);
    state_.waiting = 1;
  }
  if (!clock_.running() && play_wanted_) {
    bool enough = has_enough_to_run();
    clock_.run(enough);
    state_.waiting = !enough;
  }
  if (play_wanted_ && everything_played()) {
    finish();
  }
}

void Player::finish() {
  if (loop_) {
    restart_pending_ = true;
    return;
  }
  clock_.run(false);
  state_.ended = 1;
  state_.waiting = 0;
  play_wanted_ = false;
  state_.playing = 0;
}

int Player::step() {
  if (open_requested_) {
    open_requested_ = false;
    open_media();
    if (!opened_ && !state_.error && host->interrupted()) {
      open_requested_ = true; // after the command that interrupted it
    }
    return WAIT_NOTHING;
  }
  if (!opened_ || state_.error) {
    frames_.release_done();
    return WAIT_CLOSED;
  }

  bool did_something = decode();
  if (restart_pending_) {
    restart_pending_ = false;
    seek(0);
    return WAIT_NOTHING;
  }
  if (state_.error) {
    return WAIT_NOTHING;
  }
  if (wants_packets() && read_packets()) {
    did_something = true;
  }
  if (state_.duration < 0) { // something live may come to an end
    update_duration();
  }
  if (did_something) {
    return WAIT_NOTHING;
  }
  return clock_.running() ? WAIT_RUNNING : WAIT_STANDING;
}

void Player::update_duration() {
  int64_t duration_us = input_.duration_us();
  state_.duration = duration_us < 0 ? -1 : (int)(duration_us / 1000);
}

void Player::get_state(MediaState *state) {
  int64_t time = 0;
  int64_t loaded_until = 0;
  if (opened_) {
    time = clock_.now_us() / 1000;
    loaded_until = std::max(video_.track.loaded_until_us(), audio_.track.loaded_until_us()) / 1000;
  }
  if (state_.duration > 0) {
    int64_t duration = state_.duration;
    time = state_.ended ? duration : std::min(time, duration);
    loaded_until = input_.ended() ? duration : std::min(loaded_until, duration);
  }
  state_.time = (int)time;
  state_.buffered = (int)std::max(time, loaded_until);
  state_.dropped = frames_.dropped();
  state_.skip_level = video_.skip_level();
  *state = state_;
}
