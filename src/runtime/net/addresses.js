// SPDX-License-Identifier: MIT
import { page } from '../page/state.js';
import { URL } from './url.js';

/** The whole address. One that is wrong comes back as it is, and the request for it will fail. */
export const absoluteUrl = (url, base = page.baseHref || page.url) => {
  try {
    return new URL(url, base).href;
  } catch {
    return String(url);
  }
};

/** Pages that come with the browser have the scheme app:. */
export const isBuiltInUrl = url => url.startsWith('app://');

/** The address without "#..." */
export const withoutFragment = url => url.split('#', 1)[0];
