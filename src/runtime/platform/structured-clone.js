// SPDX-License-Identifier: MIT
import { Blob } from '../net/blob.js';
import { createDomException } from './dom-exception.js';

const copyView = view => {
  if (!(view instanceof DataView)) return view.slice();
  const end = view.byteOffset + view.byteLength;
  return new DataView(view.buffer.slice(view.byteOffset, end));
};

const copyError = error => {
  const ErrorClass = globalThis[error.name] || Error;
  return Object.assign(new ErrorClass(error.message), { stack: error.stack });
};

/** Copies what has no other values in it. Returns undefined for everything else. */
const copyLeaf = value => {
  if (value instanceof Date) return new Date(+value);
  if (value instanceof RegExp) return new RegExp(value);
  if (value instanceof ArrayBuffer) return value.slice(0);
  if (value instanceof Blob) return value; // it cannot be changed
  if (ArrayBuffer.isView(value)) return copyView(value);
  if (value instanceof Error) return copyError(value);
  return undefined;
};

/** copies: original → copy, so that an object that occurs twice is copied once. */
const copy = (value, copies) => {
  if (typeof value === 'function' || typeof value === 'symbol') {
    throw createDomException('DataCloneError', 'This value cannot be copied');
  }
  if (typeof value !== 'object' || value === null) return value;
  if (copies.has(value)) return copies.get(value);

  const remember = result => {
    copies.set(value, result); // before its content, which may lead back to it
    return result;
  };
  const leaf = copyLeaf(value);
  if (leaf) return remember(leaf);
  if (value instanceof Map) {
    const map = remember(new Map());
    for (const [key, item] of value) map.set(copy(key, copies), copy(item, copies));
    return map;
  }
  if (value instanceof Set) {
    const set = remember(new Set());
    for (const item of value) set.add(copy(item, copies));
    return set;
  }
  const result = remember(Array.isArray(value) ? new Array(value.length) : {});
  for (const key of Object.keys(value)) result[key] = copy(value[key], copies);
  return result;
};

export const structuredClone = value => copy(value, new Map());
