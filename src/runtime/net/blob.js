// SPDX-License-Identifier: MIT
import { native } from '../native.js';

/** The bytes of anything that a request can send, or null for nothing. */
export const toArrayBuffer = data => {
  if (data == null) return null;
  if (typeof data === 'string') return native.encodeUtf8(data);
  if (data instanceof Blob) return data._bytes;
  if (data instanceof ArrayBuffer) return data;
  if (ArrayBuffer.isView(data)) {
    return data.buffer.slice(data.byteOffset, data.byteOffset + data.byteLength);
  }
  return native.encodeUtf8(String(data));
};

const concatenate = parts => {
  const arrays = parts.map(part => new Uint8Array(toArrayBuffer(part)));
  const whole = new Uint8Array(arrays.reduce((total, array) => total + array.length, 0));
  let end = 0;
  for (const array of arrays) {
    whole.set(array, end);
    end += array.length;
  }
  return whole.buffer;
};

/** Its bytes never change, so they can be handed out without a copy. */
export class Blob {
  constructor(parts = [], options = {}) {
    this.type = options.type || '';
    this._bytes = concatenate(parts);
    this.size = this._bytes.byteLength;
  }

  async text() {
    return native.decodeUtf8(this._bytes);
  }

  async arrayBuffer() {
    return this._bytes;
  }
}
