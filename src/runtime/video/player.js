// SPDX-License-Identifier: MIT
//
// Plays <video> and <audio>. The player itself is the host's (src/media), and there is only one:
// one element at a time has it, the current one. This module gives it orders, takes its reports
// and turns them into the state and the events that the HTML standard describes.
import { native } from '../native.js';
import { fire } from '../dom/events.js';
import { numberOf } from '../dom/node-numbers.js';
import { hasBeenTouched } from '../input/pointer.js';
import { absoluteUrl } from '../net/addresses.js';
import { URL } from '../net/url.js';
import { markChanged } from '../page/changes.js';
import { page } from '../page/state.js';
import { createDomException } from '../platform/dom-exception.js';
import { runLater } from '../platform/timers.js';
import { COMMAND, MEDIA_ERROR, NETWORK, READY } from './constants.js';
import { canPlayType } from './formats.js';
import { leaveFullscreenOf, toggleFullscreen } from './fullscreen.js';

const FULL_VOLUME = 256;

const ERROR_MESSAGES = {
  [MEDIA_ERROR.NETWORK]: 'The video cannot be loaded',
  [MEDIA_ERROR.DECODE]: 'The video is damaged',
  [MEDIA_ERROR.SRC_NOT_SUPPORTED]: 'Supernova does not know this kind of video',
};

const STATE = Symbol('media state');

const createState = element => ({
  source: '',
  paused: true,
  ended: false,
  seeking: false,
  time: 0, // s
  duration: NaN, // s
  buffered: 0, // s
  readyState: READY.NOTHING,
  networkState: NETWORK.EMPTY,
  volume: 1,
  muted: element.hasAttribute('muted'),
  width: 0,
  height: 0,
  /** What the page sees as video.error @type {object | null} */
  error: null,
  /** The promises of play() that wait until it plays @type {{ resolve, reject }[]} */
  waiting: [],
});

/** What pages see of an element's player. It is kept while another element has the player. */
export const stateOf = element => (element[STATE] ||= createState(element));

/** @type {Element | null} The element that has the player */
let current = null;

export const currentMedia = () => current;

/** @type {ReturnType<typeof readReport> | null} */
let lastReport = null;

/** The page is one of ours that shows nothing but a media file. */
let standsForMedia = false;

export const setStandsForMedia = value => {
  standsForMedia = value;
};

const fireAll = (element, ...types) => {
  for (const type of types) fire(element, type, {}, false);
};

/** Settles the promises of play(). */
const settlePlay = (state, error) => {
  const { waiting } = state;
  state.waiting = [];
  for (const { resolve, reject } of waiting) {
    if (error) reject(error);
    else resolve();
  }
};

/** The address of the first source that can be played, or an empty string */
export const sourceOf = element => {
  const own = element.getAttribute('src');
  if (own) return absoluteUrl(own);
  for (const source of element.querySelectorAll('source')) {
    const address = source.getAttribute('src');
    const type = source.getAttribute('type');
    if (address && (!type || canPlayType(type))) return absoluteUrl(address);
  }
  return '';
};

const fail = (element, code, message) => {
  const state = stateOf(element);
  state.error = {
    code,
    message,
    MEDIA_ERR_ABORTED: MEDIA_ERROR.ABORTED,
    MEDIA_ERR_NETWORK: MEDIA_ERROR.NETWORK,
    MEDIA_ERR_DECODE: MEDIA_ERROR.DECODE,
    MEDIA_ERR_SRC_NOT_SUPPORTED: MEDIA_ERROR.SRC_NOT_SUPPORTED,
  };
  state.networkState = NETWORK.NO_SOURCE;
  state.paused = true;
  settlePlay(state, createDomException('NotSupportedError', message));
  fireAll(element, 'error');
};

/** Tells the player how loud the element is, if it has it. */
export const applyVolume = element => {
  if (current !== element) return;
  const { muted, volume } = stateOf(element);
  native.media(COMMAND.VOLUME, muted ? 0 : Math.round(FULL_VOLUME * volume));
};

export const applyLoop = element => {
  if (current === element) native.media(COMMAND.LOOP, element.hasAttribute('loop') ? 1 : 0);
};

/** Takes the player away from the element that has it. */
const closeCurrent = () => {
  const element = current;
  const state = stateOf(element);
  current = null;
  lastReport = null;
  leaveFullscreenOf(element);
  native.media(COMMAND.CLOSE);
  if (!state.paused) {
    state.paused = true;
    fireAll(element, 'pause');
  }
  state.readyState = READY.NOTHING;
  settlePlay(state, createDomException('AbortError', 'Another video has started'));
  markChanged();
};

/** Many servers of videos want to know from which site one comes. */
const refererHeader = () =>
  /^https?:/.test(page.url) ? `Referer: ${new URL(page.url).origin}/\r\n` : '';

/** Gives an element the player. Returns false if it has nothing that could be played. */
export const openMedia = element => {
  const state = stateOf(element);
  const source = sourceOf(element);
  if (current) closeCurrent();
  state.source = source;
  state.error = null;
  state.readyState = READY.NOTHING;
  state.ended = false;
  state.buffered = 0;
  if (!source) {
    state.networkState = NETWORK.NO_SOURCE;
    return false;
  }
  if (!/^(https?|app):/.test(source)) {
    // Often a blob: of a site that puts its videos together in a script.
    const message = 'This address cannot be played: ' + source.slice(0, 60);
    runLater(() => fail(element, MEDIA_ERROR.SRC_NOT_SUPPORTED, message));
    return false;
  }
  current = element;
  state.networkState = NETWORK.LOADING;
  fireAll(element, 'loadstart');
  const number = element.isConnected ? numberOf(element) : 0;
  native.media(COMMAND.OPEN, 0, source, refererHeader(), number);
  applyVolume(element);
  applyLoop(element);
  if (state.time > 0.2) native.media(COMMAND.SEEK, Math.round(state.time * 1000));
  markChanged();
  return true;
};

const announcePlaying = (element, state) => {
  if (state.paused) return;
  fireAll(element, 'playing');
  settlePlay(state);
};

/** byPerson: with one of our buttons. A page may only play after it has been touched. */
export const playMedia = (element, byPerson = false) => {
  const state = stateOf(element);
  if (!standsForMedia && !byPerson && !hasBeenTouched()) {
    const message = 'A video can only start after the page has been touched';
    return Promise.reject(createDomException('NotAllowedError', message));
  }
  if (current !== element || state.source !== sourceOf(element) || state.error) {
    if (state.ended) state.time = 0;
    if (!openMedia(element)) {
      return Promise.reject(createDomException('NotSupportedError', 'There is no video to play'));
    }
  }
  if (state.paused) {
    state.paused = false;
    if (state.ended) {
      state.ended = false;
      state.time = 0;
    }
    fireAll(element, 'play');
    if (state.readyState < READY.FUTURE_DATA) fireAll(element, 'waiting');
    else runLater(() => announcePlaying(element, state));
  }
  native.media(COMMAND.PLAY);
  if (state.readyState >= READY.FUTURE_DATA) return Promise.resolve();
  return new Promise((resolve, reject) => state.waiting.push({ resolve, reject }));
};

export const pauseMedia = element => {
  const state = stateOf(element);
  if (state.paused) return;
  state.paused = true;
  if (current === element) native.media(COMMAND.PAUSE);
  settlePlay(state, createDomException('AbortError', 'The video has been paused'));
  fireAll(element, 'timeupdate', 'pause');
};

/** seconds: beyond the end or before the beginning it goes there. */
export const seekMedia = (element, seconds) => {
  const state = stateOf(element);
  const end = state.duration > 0 ? state.duration : 1e9;
  state.time = Math.max(0, Math.min(+seconds || 0, end));
  state.ended = false;
  if (current !== element || state.source !== sourceOf(element)) return;
  state.seeking = true;
  fireAll(element, 'seeking');
  native.media(COMMAND.SEEK, Math.round(state.time * 1000));
};

/** video.load(): begins with the source as it is now. */
export const loadMedia = element => {
  const state = stateOf(element);
  state.paused = true;
  state.readyState = READY.NOTHING;
  state.error = null;
  state.duration = NaN;
  if (state.networkState !== NETWORK.EMPTY) fireAll(element, 'emptied');
  // A video that plays is not interrupted because another one is prepared.
  if (current && current !== element && !stateOf(current).paused) state.source = sourceOf(element);
  else openMedia(element);
};

export const muteMedia = (element, isMuted) => {
  stateOf(element).muted = isMuted;
  applyVolume(element);
  fireAll(element, 'volumechange');
  markChanged();
};

/* ---- the player's reports ---- */

/** The order of the values is fixed by the engine. Times are in ms. */
const readReport = values => {
  const [
    readyState,
    playing,
    waiting,
    ended,
    error,
    width,
    height,
    duration,
    time,
    buffered,
    hasAudio,
    hasVideo,
    seeks,
    held,
  ] = values;
  return {
    readyState, // 0, 1: size and length are known, 2: it can play
    playing,
    waiting: !!waiting,
    ended,
    error, // a code of MEDIA_ERROR, or 0
    width,
    height,
    duration, // below 0: unknown, as with live streams
    time,
    buffered,
    hasAudio,
    hasVideo,
    seeks, // how often a new place has been reached
    held: !!held, // paused, because somebody else needs the loudspeakers for a while
  };
};

const reportedDuration = ({ readyState, duration }) => {
  if (duration >= 0) return duration / 1000;
  return readyState ? Infinity : NaN;
};

const applyMetadata = (element, state, report) => {
  const duration = reportedDuration(report);
  if (!Object.is(duration, state.duration)) {
    state.duration = duration;
    fireAll(element, 'durationchange');
  }
  if (state.readyState < READY.METADATA) {
    state.width = report.width;
    state.height = report.height;
    state.readyState = READY.METADATA;
    fireAll(element, 'loadedmetadata', 'resize');
    if (!state.paused) native.media(COMMAND.PLAY);
  }
};

const applyFirstData = (element, state, isWaiting) => {
  state.readyState = READY.ENOUGH_DATA;
  state.networkState = NETWORK.IDLE;
  fireAll(element, 'loadeddata', 'progress', 'canplay', 'canplaythrough');
  if (!isWaiting) announcePlaying(element, state);
};

/** The data has run out while it was playing, or has come again. */
const applyWaiting = (element, state, isWaiting) => {
  state.readyState = isWaiting ? READY.CURRENT_DATA : READY.ENOUGH_DATA;
  if (isWaiting) {
    fireAll(element, 'waiting');
  } else {
    fireAll(element, 'canplay');
    announcePlaying(element, state);
  }
};

/** The radio has been switched on, or a call has come. Later it goes on by itself. */
const applyHold = (element, state, { held, playing }) => {
  if (held && !state.paused) {
    state.paused = true;
    fireAll(element, 'timeupdate', 'pause');
  } else if (!held && playing && state.paused) {
    state.paused = false;
    fireAll(element, 'play');
    if (state.readyState >= READY.FUTURE_DATA) announcePlaying(element, state);
  }
};

const applyEnd = (element, state, hasTimeChanged) => {
  state.ended = true;
  state.paused = true;
  if (hasTimeChanged) fireAll(element, 'timeupdate');
  fireAll(element, 'pause', 'ended');
};

/** Hook videoStateChanged */
export const receiveReport = values => {
  if (!current) return;
  const element = current;
  const state = stateOf(element);
  const previous = lastReport;
  const report = readReport(values);
  lastReport = report;

  if (report.error) {
    if (!previous?.error) fail(element, report.error, ERROR_MESSAGES[report.error] || '');
    return;
  }
  const canPlay = report.readyState >= 2;
  const hasSeeked = report.seeks !== (previous ? previous.seeks : 0);

  state.buffered = report.buffered / 1000;
  // Until the player has reached a new place, it still tells the old time.
  if (hasSeeked || !state.seeking) state.time = report.time / 1000;
  if (report.readyState) applyMetadata(element, state, report);
  if (canPlay && state.readyState < READY.CURRENT_DATA) {
    applyFirstData(element, state, report.waiting);
  }
  if (previous) {
    if (hasSeeked) {
      state.seeking = false;
      fireAll(element, 'timeupdate', 'seeked');
    }
    const couldPlay = previous.readyState >= 2;
    if (canPlay && couldPlay && !state.paused && report.waiting !== previous.waiting) {
      applyWaiting(element, state, report.waiting);
    }
    if (report.held !== previous.held) applyHold(element, state, report);
    if (report.time !== previous.time) fireAll(element, 'timeupdate');
    if (report.buffered !== previous.buffered) fireAll(element, 'progress');
  }
  if (report.ended && !state.ended) applyEnd(element, state, report.time !== previous?.time);
};

/* ---- the buttons that the engine draws over a video ---- */

const CONTROLS = {
  play(element, state) {
    if (state.paused)
      playMedia(element, true).catch(() => {}); // the page hears of errors
    else pauseMedia(element);
  },
  seek: (element, state, seconds) => seekMedia(element, seconds),
  step: (element, state, seconds) => seekMedia(element, state.time + seconds),
  mute: (element, state) => muteMedia(element, !state.muted),
  solo: element => toggleFullscreen(element),
  allow: () => native.media(COMMAND.CONFIRM_PARKED, 1),
};

/** Hook videoControl */
export const pressControl = (control, value) => {
  if (current) CONTROLS[control]?.(current, stateOf(current), value);
};
