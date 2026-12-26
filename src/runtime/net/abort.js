// SPDX-License-Identifier: MIT
import { EventTarget } from 'linkedom';
import { fireAtObject } from '../dom/events.js';
import { createDomException } from '../platform/dom-exception.js';
import { setTimeout } from '../platform/timers.js';

export class AbortSignal extends EventTarget {
  constructor() {
    super();
    this.aborted = false;
    this.reason = undefined;
    this.onabort = null;
  }

  throwIfAborted() {
    if (this.aborted) throw this.reason;
  }

  _abort(reason = createDomException('AbortError', 'The operation was aborted')) {
    if (this.aborted) return;
    this.aborted = true;
    this.reason = reason;
    fireAtObject(this, 'abort');
  }

  static abort(reason) {
    const signal = new AbortSignal();
    signal._abort(reason);
    return signal;
  }

  static timeout(milliseconds) {
    const signal = new AbortSignal();
    const expire = () =>
      signal._abort(createDomException('TimeoutError', 'The operation timed out'));
    setTimeout(expire, milliseconds);
    return signal;
  }

  /** A signal that follows whichever of `sources` is aborted first. */
  static any(sources) {
    const signal = new AbortSignal();
    for (const source of sources) {
      if (source.aborted) signal._abort(source.reason);
      else source.addEventListener('abort', () => signal._abort(source.reason));
    }
    return signal;
  }
}

export class AbortController {
  constructor() {
    this.signal = new AbortSignal();
  }

  abort(reason) {
    this.signal._abort(reason);
  }
}
