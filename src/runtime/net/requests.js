// SPDX-License-Identifier: MIT
//
// Requests to the network, to data: addresses and to the files of our own pages. fetch,
// XMLHttpRequest, scripts, style sheets and pictures all come through here.
import { native } from '../native.js';
import { page } from '../page/state.js';
import { objectFor } from './object-urls.js';
import { isBuiltInUrl } from './addresses.js';

/**
 * @typedef {object} Answer
 * @property {number} status
 * @property {string} headers  Lines of the form "name: value"
 * @property {ArrayBuffer} body
 */

/** @type {Map<number, {resolve: (answer: Answer) => void, reject: (error: Error) => void}>} */
const pending = new Map();
let lastId = 0;

/** Of our own files, other sites may only use the demonstrations. */
const isAllowedFile = path => {
  if (/\.\.|\\/.test(path)) return false;
  return page.isBuiltIn || path.startsWith('demos/');
};

const readBuiltInFile = url => {
  const pathStart = url.indexOf('/', 'app://'.length) + 1;
  const path = decodeURIComponent(url.slice(pathStart).replace(/[?#].*/, ''));
  const body = isAllowedFile(path) ? native.readFile('web/' + path) : null;
  return { status: body ? 200 : 404, headers: '', body: body || new ArrayBuffer(0) };
};

const decodeDataUrl = url => {
  const comma = url.indexOf(',');
  const type = url.slice('data:'.length, comma);
  const data = url.slice(comma + 1);
  const body = /;base64/.test(type)
    ? Uint8Array.from(atob(data), character => character.charCodeAt(0)).buffer
    : native.encodeUtf8(decodeURIComponent(data));
  return { status: 200, headers: 'content-type: ' + type, body };
};

/**
 * @param {string} url  A whole address
 * @param {string} headers  Lines that end with "\r\n"
 * @param {ArrayBuffer | null} body
 * @param {boolean} allowCached  An answer that came earlier will do.
 * @returns {Promise<Answer>}  Rejected with a TypeError if no answer comes.
 */
export const request = (method, url, headers, body, allowCached) =>
  new Promise((resolve, reject) => {
    if (isBuiltInUrl(url)) resolve(readBuiltInFile(url));
    else if (url.startsWith('blob:')) {
      const blob = objectFor(url);
      if (!blob) reject(new TypeError('Unknown object URL'));
      else
        resolve({ status: 200, headers: 'content-type: ' + blob.type, body: blob._bytes.slice(0) });
    } else if (url.startsWith('data:')) resolve(decodeDataUrl(url));
    else {
      const id = ++lastId;
      pending.set(id, { resolve, reject });
      native.fetch(id, method, url, headers, body, allowCached ? 1 : 0);
    }
  });

/** Hook fetchDone */
export const finishRequest = (id, status, headers, body) => {
  const waiting = pending.get(id);
  if (!waiting) return;
  pending.delete(id);
  if (status > 0) waiting.resolve({ status, headers, body });
  else waiting.reject(new TypeError('Failed to fetch: ' + (headers || status)));
};

export const hasPendingRequests = () => pending.size > 0;

/** Brings a part of the page, such as a script. An error status counts as a failure. */
export const requestResource = async url => {
  const { status, body } = await request('GET', url, '', null, true);
  if (status >= 300) throw new Error(`${status} ${url}`);
  return body;
};

export const requestText = async url => native.decodeUtf8(await requestResource(url));
