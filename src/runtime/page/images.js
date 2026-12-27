// SPDX-License-Identifier: MIT
import { defineMembers } from '../dom/define.js';
import { fire } from '../dom/events.js';
import { native } from '../native.js';
import { absoluteUrl } from '../net/addresses.js';
import { requestResource } from '../net/requests.js';
import { imageSource } from './picture.js';
import { runLater } from '../platform/timers.js';

// Each element sees exactly one completion for its current source, even when many elements
// share a decoded image. The native decoder is authoritative, including data URLs and hits.
const states = new WeakMap();
const pending = new Map();
const inFlight = new Set();
const scripted = new WeakSet();
export const decodedSource = element => {
  const state = states.get(element);
  return state?.size?.[0] ? state.url : null;
};
let checkQueued = false;

const settle = url => {
  const elements = pending.get(url);
  if (!elements) return;
  const size = native.imageInfo?.(url);
  if (!size) return;
  pending.delete(url);
  for (const element of elements) {
    const state = states.get(element);
    if (
      state?.url !== url ||
      imageSource(element) !== url ||
      (!element.isConnected && !scripted.has(element))
    )
      continue;
    state.size = size;
    fire(element, size[0] ? 'load' : 'error', {}, false);
  }
};

export const observeImage = element => {
  const url = imageSource(element);
  const previous = states.get(element);
  if (previous?.url === url && previous.size) return url;
  if (previous && previous.url !== url) pending.get(previous.url)?.delete(element);
  if (!url) {
    states.delete(element);
    return '';
  }
  states.set(element, { url, size: null });
  if (!pending.has(url)) pending.set(url, new Set());
  pending.get(url).add(element);
  if (!checkQueued) {
    checkQueued = true;
    runLater(() => {
      checkQueued = false;
      for (const [key, group] of pending) {
        for (const image of group)
          if (!image.isConnected && !scripted.has(image)) group.delete(image);
        if (!group.size) pending.delete(key);
        else {
          settle(key);
          // new Image() may never enter the document. It still has to load for drawImage.
          if (pending.has(key) && [...group].some(img => scripted.has(img) && !img.isConnected))
            loadImage(key);
        }
      }
    });
  }
  return url;
};

export const installImages = () => {
  defineMembers(globalThis.HTMLImageElement.prototype, {
    get src() {
      return this.getAttribute('src') || '';
    },
    set src(value) {
      this.setAttribute('src', String(value));
      scripted.add(this);
      observeImage(this);
    },
    get currentSrc() {
      const selected = states.get(this)?.url;
      return selected ? absoluteUrl(selected) : '';
    },
    get complete() {
      const source = imageSource(this);
      const state = states.get(this);
      return !source || (state?.url === source && Boolean(state.size));
    },
    get naturalWidth() {
      return states.get(this)?.size?.[0] ?? 0;
    },
    get naturalHeight() {
      return states.get(this)?.size?.[1] ?? 0;
    },
  });
};

/** Hook imageWanted. Dispatch asynchronously, outside native layout and image decoding. */
export const loadImage = async url => {
  if (inFlight.has(url)) return;
  inFlight.add(url);
  try {
    const bytes = await requestResource(absoluteUrl(url)).catch(() => null);
    native.setImage(url, bytes);
  } finally {
    inFlight.delete(url);
  }
  if (pending.has(url)) runLater(() => settle(url));
};
