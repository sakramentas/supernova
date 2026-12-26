// SPDX-License-Identifier: MIT
//
// TextEncoder and TextDecoder. Only UTF-8: another name is accepted but makes no difference.
import { native } from '../native.js';

export class TextEncoder {
  encode(text = '') {
    return new Uint8Array(native.encodeUtf8(String(text)));
  }
}

const toByteArray = data => {
  if (!data) return new Uint8Array(0);
  if (data instanceof ArrayBuffer) return new Uint8Array(data);
  return new Uint8Array(data.buffer, data.byteOffset, data.byteLength);
};

const concatenate = (first, second) => {
  const both = new Uint8Array(first.length + second.length);
  both.set(first);
  both.set(second, first.length);
  return both;
};

const isContinuationByte = byte => (byte & 0xc0) === 0x80;

/** The number of bytes of the character that starts with this byte (0xc0 or more). */
const characterLength = firstByte => {
  if (firstByte >= 0xf0) return 4;
  if (firstByte >= 0xe0) return 3;
  return 2;
};

/** Where a character begins that is cut off at the end of `bytes`; their length if none is. */
const startOfCutCharacter = bytes => {
  let start = bytes.length - 1;
  let continuationBytes = 0;
  while (start >= 0 && continuationBytes < 3 && isContinuationByte(bytes[start])) {
    start--;
    continuationBytes++;
  }
  const isCut =
    start >= 0 && bytes[start] >= 0xc0 && continuationBytes + 1 < characterLength(bytes[start]);
  return isCut ? start : bytes.length;
};

export class TextDecoder {
  /** The start of a character whose other bytes come with the next piece of a stream */
  _pending = null;

  constructor(label = 'utf-8') {
    this.encoding = String(label).toLowerCase();
    this.fatal = false;
    this.ignoreBOM = false;
  }

  decode(data, { stream = false } = {}) {
    let bytes = toByteArray(data);
    if (this._pending) {
      bytes = concatenate(this._pending, bytes);
      this._pending = null;
    }
    if (stream) {
      const cut = startOfCutCharacter(bytes);
      if (cut < bytes.length) {
        this._pending = bytes.slice(cut);
        bytes = bytes.subarray(0, cut);
      }
    }
    if (!bytes.length) return '';
    const start = bytes.byteOffset;
    return native.decodeUtf8(bytes.buffer.slice(start, start + bytes.length));
  }
}
