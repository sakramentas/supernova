// SPDX-License-Identifier: MIT
// Each navigation gets a new registry. Revoking an address never cancels a read in progress.
import { page } from '../page/state.js';
import { crypto } from '../platform/crypto.js';
import { createDomException } from '../platform/dom-exception.js';
import { Blob } from './blob.js';

const objects = new Map();
export const objectFor = url => objects.get(String(url).split('#', 1)[0]);

export const createObjectURL = blob => {
  if (!(blob instanceof Blob)) throw new TypeError('Expected a Blob');
  if (objects.size >= 128) throw createDomException('QuotaExceededError', 'Too many object URLs');
  const origin = /^https?:\/\/[^/]+/.exec(page.url)?.[0] ?? 'null';
  const url = 'blob:' + origin + '/' + crypto.randomUUID();
  objects.set(url, blob);
  return url;
};

export const revokeObjectURL = url => {
  objects.delete(String(url));
};
