// SPDX-License-Identifier: MIT
//
// Full screen. Only a video can fill the screen; a page that asks it for a box around a video, as
// players with buttons of their own do, gets it for the video in the box.
import { native } from '../native.js';
import { defineMembers } from '../dom/define.js';
import { fire } from '../dom/events.js';
import { page } from '../page/state.js';
import { COMMAND } from './constants.js';
import { isMediaElement } from './media-element.js';
import { currentMedia, playMedia } from './player.js';

/** @type {Element | null} The video that fills the screen */
let shownVideo = null;

/** @type {Element | null} document.fullscreenElement: the element for which the page has asked */
let requestedElement = null;

const fireChange = () => {
  fire(page.document, 'fullscreenchange', {}, false);
  fire(page.document, 'webkitfullscreenchange', {}, false);
};

const leaveFullscreen = () => {
  if (!shownVideo && !requestedElement) return;
  shownVideo = null;
  requestedElement = null;
  native.media(COMMAND.FULL_SCREEN, 0);
  fireChange();
};

/** The video loses the player. */
export const leaveFullscreenOf = video => {
  if (shownVideo === video) leaveFullscreen();
};

const enterFullscreen = async element => {
  const video = isMediaElement(element)
    ? element
    : element.querySelector('video') || currentMedia();
  if (!video) throw new TypeError('Only a video can fill the screen');
  requestedElement = element;
  shownVideo = video;
  if (currentMedia() !== video) playMedia(video, true).catch(() => {}); // the page hears of errors
  native.media(COMMAND.FULL_SCREEN, 1);
  fireChange();
};

/** Our button on a video */
export const toggleFullscreen = video => {
  if (shownVideo) leaveFullscreen();
  else enterFullscreen(video);
};

const elementMembers = {
  requestFullscreen() {
    return enterFullscreen(this);
  },
  webkitRequestFullscreen() {
    return enterFullscreen(this);
  },
  webkitRequestFullScreen() {
    return enterFullscreen(this);
  },
};

const documentMembers = {
  get fullscreenElement() {
    return requestedElement;
  },
  get webkitFullscreenElement() {
    return requestedElement;
  },
  fullscreenEnabled: true,
  webkitFullscreenEnabled: true,
  async exitFullscreen() {
    leaveFullscreen();
  },
  webkitExitFullscreen() {
    leaveFullscreen();
  },
  pictureInPictureEnabled: false,
};

/** Safari's older names, which some players still use, belong to the video alone. */
export const videoFullscreenMembers = {
  webkitEnterFullscreen() {
    enterFullscreen(this);
  },
  webkitExitFullscreen() {
    leaveFullscreen();
  },
  get webkitDisplayingFullscreen() {
    return shownVideo === this;
  },
  webkitSupportsFullscreen: true,
};

export const installFullscreen = () => {
  defineMembers(globalThis.Element.prototype, elementMembers);
  defineMembers(page.document, documentMembers);
};
