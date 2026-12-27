// SPDX-License-Identifier: MIT
//
// Ways to another address: links, forms, `location` and window.open.
import { native } from '../native.js';
import { absoluteUrl, isBuiltInUrl, withoutFragment } from '../net/addresses.js';
import { URL } from '../net/url.js';
import { enterStep, fireStepEvents } from './history.js';
import { page } from './state.js';

const JAVASCRIPT = /^javascript:/i;

/** The only pages of ours to which a site may lead */
const DEMO_PAGE = /^app:\/\/local\/demos\/[\w.-]*$/;

/** What stands after the first "#" */
const fragmentOf = url => url.slice(withoutFragment(url).length + 1);

const isSamePage = url => withoutFragment(url) === withoutFragment(page.url);

const scrollToFragment = () => {
  const id = decodeURIComponent(fragmentOf(page.url));
  if (id) page.document.getElementById(id)?.scrollIntoView();
};

const goWithinPage = (url, replace) => {
  const oldUrl = page.url;
  const isNew = url !== oldUrl;
  if (isNew) enterStep(url, null, replace);
  scrollToFragment();
  if (isNew) fireStepEvents(oldUrl, null);
};

/** Goes to an address, which may be relative. replace: Back does not lead to this page again. */
export const navigateTo = (url, replace = false) => {
  if (JAVASCRIPT.test(url)) {
    native.evalScript(url.replace(JAVASCRIPT, ''), 'link', 0);
    return;
  }
  const target = absoluteUrl(url);
  // Our own pages can change the browser's settings: no site may open them.
  const isForbidden = isBuiltInUrl(target) && !isBuiltInUrl(page.url) && !DEMO_PAGE.test(target);
  if (isForbidden) return;

  if (isSamePage(target) && target.includes('#')) goWithinPage(target, replace);
  else native.navigate(target, replace ? 1 : 0);
};

/** Hook openFragment: an address that the person has typed or chosen in the navigation bar. */
export const openFragment = url => {
  if (!fragmentOf(url) || !isSamePage(url)) return false;
  navigateTo(url);
  return true;
};

export const reloadPage = () => native.navigate(page.url, 1);

class Location {
  get href() {
    return page.url;
  }

  set href(url) {
    navigateTo(url);
  }

  get origin() {
    return new URL(page.url).origin;
  }

  get hash() {
    return new URL(page.url).hash;
  }

  /** With or without the "#". An empty one takes the fragment away and loads nothing either. */
  set hash(fragment) {
    const place = String(fragment).replace(/^#/, '');
    goWithinPage(absoluteUrl('#' + place, page.url), false);
  }

  assign(url) {
    navigateTo(url);
  }

  replace(url) {
    navigateTo(url, true);
  }

  reload() {
    reloadPage();
  }

  toString() {
    return page.url;
  }
}

// The other parts of the address can be read and set as those of a URL.
for (const part of ['protocol', 'host', 'hostname', 'port', 'pathname', 'search']) {
  Object.defineProperty(Location.prototype, part, {
    get() {
      return new URL(page.url)[part];
    },
    set(value) {
      const url = new URL(page.url);
      url[part] = value;
      navigateTo(url.href);
    },
  });
}

const location = new Location();

/** window.location and document.location. To set one of them goes to the address. */
export const locationProperty = {
  get: () => location,
  set: url => navigateTo(url),
  enumerable: true,
  configurable: true,
};
