// SPDX-License-Identifier: MIT
//
// `crypto` without crypto.subtle.
import { native } from '../native.js';

const getRandomValues = array => {
  const random = new ArrayBuffer(array.byteLength);
  native.fillRandom(random);
  new Uint8Array(array.buffer, array.byteOffset, array.byteLength).set(new Uint8Array(random));
  return array;
};

/** A random UUID (version 4, RFC 4122) */
const randomUUID = () => {
  const bytes = getRandomValues(new Uint8Array(16));
  bytes[6] = (bytes[6] & 0x0f) | 0x40; // the version
  bytes[8] = (bytes[8] & 0x3f) | 0x80; // the variant
  const digits = [...bytes].map(byte => byte.toString(16).padStart(2, '0')).join('');
  return digits.replace(/^(.{8})(.{4})(.{4})(.{4})/, '$1-$2-$3-$4-');
};

export const crypto = { getRandomValues, randomUUID };
