// SPDX-License-Identifier: MIT
//
// The members of `window`, which is the global object itself. A page may replace all of them.
import { native } from '../native.js';
import { runGuarded, windowTarget } from '../dom/events.js';
import { scrollTop, viewportHeight, viewportWidth } from '../dom/geometry.js';
import { IntersectionObserver, ResizeObserver } from '../dom/observers.js';
import { AbortController, AbortSignal } from '../net/abort.js';
import { Blob } from '../net/blob.js';
import { fetch } from '../net/fetch.js';
import { FormData } from '../net/form-data.js';
import { Headers } from '../net/headers.js';
import { Request, Response } from '../net/response.js';
import { ReadableStream } from '../net/streams.js';
import { URL, URLSearchParams } from '../net/url.js';
import { EventSource, WebSocket } from '../net/web-socket.js';
import { XMLHttpRequest } from '../net/xml-http-request.js';
import { crypto } from '../platform/crypto.js';
import { getComputedStyle, matchMedia } from '../platform/media-query.js';
import { Worker } from '../platform/worker.js';
import { MessageChannel } from '../platform/message-channel.js';
import { navigator, screen } from '../platform/navigator.js';
import { performance } from '../platform/performance.js';
import { createLocalStorage, createSessionStorage } from '../platform/storage.js';
import { structuredClone } from '../platform/structured-clone.js';
import { TextDecoder, TextEncoder } from '../platform/text-encoding.js';
import {
  cancelAnimationFrame,
  clearTimer,
  requestAnimationFrame,
  setInterval,
  setTimeout,
} from '../platform/timers.js';
import { alert, confirm, prompt } from './dialogs.js';
import { History } from './history.js';
import { locationProperty, navigateTo } from './navigation.js';
import { page } from './state.js';

const windows = {
  window: globalThis,
  self: globalThis,
  top: globalThis,
  parent: globalThis,
  frames: globalThis,
};

const webClasses = {
  AbortController,
  AbortSignal,
  Blob,
  EventSource,
  FormData,
  Headers,
  IntersectionObserver,
  MessageChannel,
  ReadableStream,
  Request,
  ResizeObserver,
  Response,
  TextDecoder,
  TextEncoder,
  URL,
  URLSearchParams,
  WebSocket,
  Worker,
  XMLHttpRequest,
};

const timerFunctions = {
  setTimeout,
  setInterval,
  clearTimeout: clearTimer,
  clearInterval: clearTimer,
  setImmediate: (callback, ...args) => setTimeout(callback, 0, ...args),
  requestAnimationFrame,
  cancelAnimationFrame,
  requestIdleCallback: callback =>
    setTimeout(() => callback({ didTimeout: false, timeRemaining: () => 10 }), 1),
  cancelIdleCallback: clearTimer,
  queueMicrotask(callback) {
    Promise.resolve().then(() => runGuarded(callback));
  },
};

/** window.scrollTo(x, y) and scrollTo({ top }): the page only moves up and down. */
const verticalPart = (x, y) => (typeof x === 'object' ? x.top : y) || 0;

const functions = {
  addEventListener: (...args) => windowTarget.addEventListener(...args),
  removeEventListener: (...args) => windowTarget.removeEventListener(...args),
  dispatchEvent: event => windowTarget.dispatchEvent(event),
  fetch,
  structuredClone,
  matchMedia,
  getComputedStyle,
  scrollTo: (x, y) => native.scrollTo(verticalPart(x, y)),
  scrollBy: (x, y) => native.scrollTo(scrollTop() + verticalPart(x, y)),
  alert,
  confirm,
  prompt,
  /** There is only one window. */
  open(url) {
    if (url) navigateTo(url);
  },
  close() {},
  focus() {},
  blur() {},
  print() {},
  /** Text cannot be selected. */
  getSelection: () => ({
    rangeCount: 0,
    removeAllRanges() {},
    addRange() {},
    toString: () => '',
  }),
};

const objects = {
  navigator,
  screen,
  crypto,
  performance,
  devicePixelRatio: 1,
  scrollX: 0,
  pageXOffset: 0,
  CSS: {
    supports: () => false,
    escape: name => String(name).replace(/[^\w-]/g, '\\$&'),
  },
};

/** With a zoom the exact numbers have a fraction. */
const roundedWidth = () => Math.round(viewportWidth());
const roundedHeight = () => Math.round(viewportHeight());

const readings = {
  innerWidth: roundedWidth,
  innerHeight: roundedHeight,
  outerWidth: roundedWidth,
  outerHeight: roundedHeight,
  scrollY: scrollTop,
  pageYOffset: scrollTop,
};

const defineVariable = (name, value) => {
  Object.defineProperty(globalThis, name, {
    value,
    writable: true,
    configurable: true,
    enumerable: true,
  });
};

/** A member that is not made before a page asks for it */
const defineLazily = (name, create) => {
  Object.defineProperty(globalThis, name, {
    get() {
      const value = create();
      defineVariable(name, value);
      return value;
    },
    set(value) {
      defineVariable(name, value);
    },
    configurable: true,
    enumerable: true,
  });
};

export const installWindow = () => {
  const members = {
    ...windows,
    ...webClasses,
    ...timerFunctions,
    ...functions,
    ...objects,
    document: page.document,
    history: new History(),
  };
  for (const name in members) defineVariable(name, members[name]);
  for (const name in readings) {
    Object.defineProperty(globalThis, name, { get: readings[name], configurable: true });
  }
  Object.defineProperty(globalThis, 'location', locationProperty);
  defineLazily('localStorage', createLocalStorage); // it reads a file
  defineLazily('sessionStorage', createSessionStorage);
};

/** An element's id is a name for scripts too, as long as nothing else has it. */
export const installElementNames = () => {
  for (const { id } of page.document.querySelectorAll('[id]')) {
    if (!/^[A-Za-z_$][\w$]*$/.test(id) || id in globalThis) continue;
    Object.defineProperty(globalThis, id, {
      get: () => page.document.getElementById(id),
      set(value) {
        defineVariable(id, value);
      },
      configurable: true,
      enumerable: true,
    });
  }
};
