// SPDX-License-Identifier: MIT
//
// MessageChannel. Its messages do not leave the page: libraries use it to run something soon.
import { EventTarget } from 'linkedom';
import { runLater } from './timers.js';

class MessagePort extends EventTarget {
  constructor() {
    super();
    this.onmessage = null;
    this._otherPort = null;
  }

  postMessage(data) {
    const receiver = this._otherPort;
    runLater(() => {
      const event = new globalThis.MessageEvent('message', { data });
      receiver.onmessage?.(event);
      receiver.dispatchEvent(event);
    });
  }

  start() {}

  close() {}
}

export class MessageChannel {
  constructor() {
    this.port1 = new MessagePort();
    this.port2 = new MessagePort();
    this.port1._otherPort = this.port2;
    this.port2._otherPort = this.port1;
  }
}
