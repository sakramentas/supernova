// SPDX-License-Identifier: MIT
//
// WebSocket and EventSource. The browser cannot keep a connection open yet, so every one fails, as
// it can on a day with a bad network. Most sites then ask for news now and again instead. Without
// the two classes many sites would not even start.
import { EventTarget } from 'linkedom';
import { fireAtObject } from '../dom/events.js';
import { createDomException } from '../platform/dom-exception.js';
import { runLater, setTimeout } from '../platform/timers.js';
import { absoluteUrl } from './addresses.js';

const FAILS_AFTER = 50; // ms
const ABNORMAL_CLOSURE = 1006; // the code of a connection that broke

const WEB_SOCKET_STATES = { CONNECTING: 0, OPEN: 1, CLOSING: 2, CLOSED: 3 };
const EVENT_SOURCE_STATES = { CONNECTING: 0, OPEN: 1, CLOSED: 2 };

/** Constants stand on the class and on its instances. */
const defineStates = (webClass, states) => {
  Object.assign(webClass, states);
  Object.assign(webClass.prototype, states);
};

export class WebSocket extends EventTarget {
  constructor(url) {
    super();
    this.url = absoluteUrl(url).replace(/^http/, 'ws');
    this.readyState = WEB_SOCKET_STATES.CONNECTING;
    this.bufferedAmount = 0;
    this.protocol = '';
    this.extensions = '';
    this.binaryType = 'blob';
    this.onopen = null;
    this.onmessage = null;
    this.onerror = null;
    this.onclose = null;
    setTimeout(() => this._end(ABNORMAL_CLOSURE), FAILS_AFTER);
  }

  send() {
    if (this.readyState !== WEB_SOCKET_STATES.OPEN) {
      throw createDomException('InvalidStateError', 'The connection is not open');
    }
  }

  close(code = 1000) {
    runLater(() => this._end(code));
  }

  _end(code) {
    if (this.readyState === WEB_SOCKET_STATES.CLOSED) return;
    this.readyState = WEB_SOCKET_STATES.CLOSED;
    const wasClean = code !== ABNORMAL_CLOSURE;
    if (!wasClean) fireAtObject(this, 'error');
    fireAtObject(this, 'close', { code, reason: '', wasClean });
  }
}

export class EventSource extends EventTarget {
  constructor(url) {
    super();
    this.url = absoluteUrl(url);
    this.readyState = EVENT_SOURCE_STATES.CONNECTING;
    this.withCredentials = false;
    this.onopen = null;
    this.onmessage = null;
    this.onerror = null;
    setTimeout(() => this._fail(), FAILS_AFTER);
  }

  close() {
    this.readyState = EVENT_SOURCE_STATES.CLOSED;
  }

  _fail() {
    if (this.readyState === EVENT_SOURCE_STATES.CLOSED) return;
    this.readyState = EVENT_SOURCE_STATES.CLOSED;
    fireAtObject(this, 'error');
  }
}

defineStates(WebSocket, WEB_SOCKET_STATES);
defineStates(EventSource, EVENT_SOURCE_STATES);
