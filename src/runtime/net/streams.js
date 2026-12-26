// SPDX-License-Identifier: MIT
//
// ReadableStream without its byte streams, pipes and back pressure. An answer from the network is
// whole when it arrives, so its stream has a single piece.

export class ReadableStream {
  constructor(source = {}) {
    this.locked = false;
    this._source = source;
    this._chunks = [];
    this._isClosed = false;
    /** @type {{ error: any } | null} */
    this._failure = null;
    /** Calls of read() that wait for a piece */
    this._waiting = [];
    this._controller = {
      desiredSize: 1,
      enqueue: chunk => {
        this._chunks.push(chunk);
        this._serveReaders();
      },
      close: () => {
        this._isClosed = true;
        this._serveReaders();
      },
      error: error => {
        this._failure = { error };
        this._serveReaders();
      },
    };
    source.start?.(this._controller);
  }

  _serveReaders() {
    while (this._waiting.length) {
      if (this._chunks.length) {
        this._waiting.shift().resolve({ done: false, value: this._chunks.shift() });
      } else if (this._failure) {
        this._waiting.shift().reject(this._failure.error);
      } else if (this._isClosed) {
        this._waiting.shift().resolve({ done: true, value: undefined });
      } else {
        return;
      }
    }
  }

  _read() {
    return new Promise((resolve, reject) => {
      this._waiting.push({ resolve, reject });
      this._serveReaders();
      if (!this._waiting.length) return;
      Promise.resolve(this._source.pull?.(this._controller)).catch(error =>
        this._controller.error(error),
      );
    });
  }

  getReader() {
    if (this.locked) throw new TypeError('This stream is already being read');
    this.locked = true;
    return {
      read: () => this._read(),
      cancel: reason => this.cancel(reason),
      releaseLock: () => {
        this.locked = false;
      },
      closed: Promise.resolve(),
    };
  }

  async cancel(reason) {
    this._isClosed = true;
    this._chunks = [];
    this._serveReaders();
    this._source.cancel?.(reason);
  }

  async *[Symbol.asyncIterator]() {
    for (;;) {
      const { done, value } = await this._read();
      if (done) return;
      yield value;
    }
  }
}
