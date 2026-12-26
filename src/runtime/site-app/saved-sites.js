// SPDX-License-Identifier: MIT
//
// Whether the person has saved a site: in the start page's list or as a site app.
import { native } from '../native.js';
import { isBuiltInUrl } from '../net/addresses.js';
import { readBuiltInItem } from '../platform/storage.js';

/** The item in which the start page keeps its list (src/pages) */
const LIST_KEY = 'kept';

/** Early versions of the start page kept bare addresses. */
const urlOf = entry => (typeof entry === 'string' ? entry : entry.url);

const isInList = url => {
  try {
    const entries = JSON.parse(readBuiltInItem(LIST_KEY) || '[]');
    return entries.some(entry => urlOf(entry) === url);
  } catch {
    return false;
  }
};

/** Site apps by address. Only our own pages change them, and every page starts anew. */
let siteAppUrls = null;

const isSiteApp = url => {
  siteAppUrls ??= JSON.parse(native.siteApps()).apps.map(app => app.url);
  return siteAppUrls.includes(url);
};

export const isSavedSite = url => !isBuiltInUrl(url) && (isInList(url) || isSiteApp(url));
