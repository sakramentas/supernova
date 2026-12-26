// SPDX-License-Identifier: MIT
//
// <video> and <audio> as pages see them: HTMLMediaElement, Audio and MediaError.
import { native } from '../native.js';
import { defineBooleanAttributes, defineMembers } from '../dom/define.js';
import { fire } from '../dom/events.js';
import { absoluteUrl } from '../net/addresses.js';
import { page } from '../page/state.js';
import { NETWORK, READY } from './constants.js';
import { canPlayType } from './formats.js';
import { videoFullscreenMembers } from './fullscreen.js';
import {
  applyLoop,
  applyVolume,
  currentMedia,
  loadMedia,
  muteMedia,
  openMedia,
  pauseMedia,
  playMedia,
  seekMedia,
  setStandsForMedia,
  sourceOf,
  stateOf,
} from './player.js';

export const isMediaElement = element =>
  element?.localName === 'video' || element?.localName === 'audio';

const READY_STATES = {
  HAVE_NOTHING: READY.NOTHING,
  HAVE_METADATA: READY.METADATA,
  HAVE_CURRENT_DATA: READY.CURRENT_DATA,
  HAVE_FUTURE_DATA: READY.FUTURE_DATA,
  HAVE_ENOUGH_DATA: READY.ENOUGH_DATA,
};

const NETWORK_STATES = {
  NETWORK_EMPTY: NETWORK.EMPTY,
  NETWORK_IDLE: NETWORK.IDLE,
  NETWORK_LOADING: NETWORK.LOADING,
  NETWORK_NO_SOURCE: NETWORK.NO_SOURCE,
};

/** A TimeRanges object with one range that begins at 0, or with none */
const rangeUntil = end => {
  const ranges = end > 0 ? [[0, end]] : [];
  return {
    length: ranges.length,
    start: index => ranges[index][0],
    end: index => ranges[index][1],
  };
};

const NO_TRACKS = {
  length: 0,
  addEventListener() {},
  removeEventListener() {},
  getTrackById: () => null,
  [Symbol.iterator]: () => [][Symbol.iterator](),
};

const addressIn = (element, attribute) => {
  const address = element.getAttribute(attribute);
  return address ? absoluteUrl(address) : '';
};

const mediaMembers = {
  ...READY_STATES,
  ...NETWORK_STATES,
  defaultPlaybackRate: 1,
  preservesPitch: true,
  disablePictureInPicture: true,
  disableRemotePlayback: true,

  /* what is played */

  get src() {
    return addressIn(this, 'src');
  },
  set src(address) {
    this.setAttribute('src', address);
    stateOf(this).time = 0;
    if (this.preload !== 'none') loadMedia(this);
  },
  get currentSrc() {
    return stateOf(this).source || sourceOf(this);
  },
  get poster() {
    return addressIn(this, 'poster');
  },
  set poster(address) {
    this.setAttribute('poster', address);
  },
  get preload() {
    return this.getAttribute('preload') || 'metadata';
  },
  set preload(value) {
    this.setAttribute('preload', value);
  },
  get loop() {
    return this.hasAttribute('loop');
  },
  set loop(value) {
    this.toggleAttribute('loop', !!value);
    applyLoop(this);
  },
  canPlayType,

  /* how it stands */

  get paused() {
    return stateOf(this).paused;
  },
  get ended() {
    return stateOf(this).ended;
  },
  get seeking() {
    return stateOf(this).seeking;
  },
  get error() {
    return stateOf(this).error;
  },
  get readyState() {
    return stateOf(this).readyState;
  },
  get networkState() {
    return stateOf(this).networkState;
  },
  get duration() {
    return stateOf(this).duration;
  },
  get videoWidth() {
    return stateOf(this).width;
  },
  get videoHeight() {
    return stateOf(this).height;
  },
  get buffered() {
    return rangeUntil(stateOf(this).buffered);
  },
  get played() {
    return rangeUntil(stateOf(this).time);
  },
  get seekable() {
    const { duration } = stateOf(this);
    return rangeUntil(duration < Infinity ? duration : 0);
  },
  getVideoPlaybackQuality: () => ({
    totalVideoFrames: 0,
    droppedVideoFrames: 0,
    corruptedVideoFrames: 0,
  }),

  /* what one can do with it */

  play() {
    return playMedia(this);
  },
  pause() {
    pauseMedia(this);
  },
  load() {
    loadMedia(this);
  },
  get currentTime() {
    return stateOf(this).time;
  },
  set currentTime(seconds) {
    seekMedia(this, seconds);
  },
  fastSeek(seconds) {
    seekMedia(this, seconds);
  },
  get volume() {
    return stateOf(this).volume;
  },
  set volume(value) {
    stateOf(this).volume = Math.max(0, Math.min(1, +value));
    applyVolume(this);
    fire(this, 'volumechange', {}, false);
  },
  get muted() {
    return stateOf(this).muted;
  },
  set muted(value) {
    muteMedia(this, !!value);
  },
  get playbackRate() {
    return 1;
  },
  set playbackRate(value) {
    fire(this, 'ratechange', {}, false); // the player knows only one speed
  },

  /* subtitles and the choice of tracks: there are none */

  get textTracks() {
    return NO_TRACKS;
  },
  get audioTracks() {
    return NO_TRACKS;
  },
  get videoTracks() {
    return NO_TRACKS;
  },
  addTextTrack: () => ({
    mode: 'disabled',
    cues: [],
    addCue() {},
    removeCue() {},
    addEventListener() {},
  }),
};

const BOOLEAN_ATTRIBUTES = {
  autoplay: 'autoplay',
  controls: 'controls',
  playsInline: 'playsinline',
  defaultMuted: 'muted',
};

/** new Audio(address) */
const createAudio = function Audio(address) {
  const audio = page.document.createElement('audio');
  if (address) {
    audio.setAttribute('preload', 'auto');
    audio.src = address;
  }
  return audio;
};

/** standsForMedia: the page is one of ours that shows nothing but a media file. */
export const installMedia = standsForMedia => {
  setStandsForMedia(standsForMedia);
  const { HTMLVideoElement, HTMLAudioElement, HTMLMediaElement } = globalThis;
  for (const { prototype } of [HTMLVideoElement, HTMLAudioElement, HTMLMediaElement]) {
    defineMembers(prototype, mediaMembers);
    defineMembers(prototype, videoFullscreenMembers);
    defineBooleanAttributes(prototype, BOOLEAN_ATTRIBUTES);
  }
  // In linkedom a video is no HTMLMediaElement.
  Object.defineProperty(HTMLMediaElement, Symbol.hasInstance, { value: isMediaElement });
  Object.assign(HTMLMediaElement, READY_STATES);
  globalThis.Audio = createAudio;
  globalThis.MediaError = class MediaError {};
};

/**
 * Opens the first video of the page, so that the page's own buttons and the length of the video
 * are there before somebody touches them. One that would start by itself is left alone: it is an
 * ornament, unless it has buttons.
 */
export const openFirstMedia = standsForMedia => {
  if (currentMedia()) return;
  const element = [...page.document.querySelectorAll('video,audio')].find(
    media => sourceOf(media) && media.preload !== 'none' && !media.hasAttribute('data-ambient'),
  );
  if (!element) return;
  const isAutomatic = element.hasAttribute('autoplay');
  if (standsForMedia && isAutomatic) playMedia(element).catch(() => {});
  else if (!isAutomatic || element.hasAttribute('controls')) openMedia(element);
};

/** A tap on a video that has our buttons, but not the player yet. The buttons do the rest. */
export const startTouchedMedia = element => {
  if (!element.hasAttribute('controls') || currentMedia() === element) return;
  playMedia(element).catch(error => native.log('[page] ' + error));
};
