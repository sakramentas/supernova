// SPDX-License-Identifier: MIT
//
// Response and Request. The body of an answer is whole when it arrives and may be read as often as
// one likes, so bodyUsed stays false.
import { native } from '../native.js';
import { absoluteUrl } from './addresses.js';
import { Blob, toArrayBuffer } from './blob.js';
import { FormData } from './form-data.js';
import { Headers } from './headers.js';
import { ReadableStream } from './streams.js';
import { URLSearchParams } from './url.js';

export class Response {
  /** @type {ReadableStream | null} */
  _stream = null;

  constructor(body = null, options = {}) {
    const { headers } = options;
    this._bytes = toArrayBuffer(body) || new ArrayBuffer(0);
    this.status = options.status ?? 200;
    this.statusText = options.statusText || '';
    this.headers = headers instanceof Headers ? headers : new Headers(headers);
    this.url = options.url || '';
    this.type = 'basic';
    this.redirected = false;
    this.bodyUsed = false;
  }

  get ok() {
    return this.status >= 200 && this.status < 300;
  }

  get body() {
    this._stream ||= new ReadableStream({
      start: controller => {
        if (this._bytes.byteLength) controller.enqueue(new Uint8Array(this._bytes));
        controller.close();
      },
    });
    return this._stream;
  }

  async arrayBuffer() {
    return this._bytes;
  }

  async text() {
    return native.decodeUtf8(this._bytes);
  }

  async json() {
    return JSON.parse(native.decodeUtf8(this._bytes));
  }

  async blob() {
    return new Blob([this._bytes], { type: this.headers.get('content-type') || '' });
  }

  /** Only for a body of the form a=1&b=2 */
  async formData() {
    return new FormData(new URLSearchParams(native.decodeUtf8(this._bytes)));
  }

  clone() {
    return new Response(this._bytes, this);
  }

  static json(value, options = {}) {
    return new Response(JSON.stringify(value), {
      ...options,
      headers: { 'content-type': 'application/json', ...options.headers },
    });
  }

  static error() {
    return new Response(null, { status: 0 });
  }
}

export class Request {
  /** input: an address, or another Request */
  constructor(input, options = {}) {
    const isRequest = typeof input === 'object' && input.url;
    const target = isRequest ? input : { url: absoluteUrl(String(input)) };
    Object.assign(this, { method: 'GET' }, target, options);
    this.headers = new Headers(this.headers);
  }
}
