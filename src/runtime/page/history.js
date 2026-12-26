// SPDX-License-Identifier: MIT
//
// The steps that one goes within a page: history.pushState and links to a place in the page. The
// pages before this one are in the engine's list.
import { native } from '../native.js';
import { fireAtWindow } from '../dom/events.js';
import { scrollTop } from '../dom/geometry.js';
import { absoluteUrl, withoutFragment } from '../net/addresses.js';
import { URL } from '../net/url.js';
import { createDomException } from '../platform/dom-exception.js';
import { runLater } from '../platform/timers.js';
import { updateAddressBar } from './address-bar.js';
import { page } from './state.js';

/**
 * scrollY: how far the page was scrolled down when one left the step
 * @type {{ url: string, state: any, scrollY?: number }[]}
 */
let steps = [];
let current = 0;

/** The page itself is the first step. */
export const beginHistory = url => {
  steps = [{ url, state: null }];
};

/** The toolbar's back button first goes back within the page. */
export const canStepBack = () => current > 0;

/** Adds a step after the present one, or replaces that. Steps after it are lost. */
export const enterStep = (url, state, replace) => {
  if (replace) {
    steps[current] = { url, state };
  } else {
    steps[current].scrollY = scrollTop();
    steps.length = current + 1;
    steps.push({ url, state });
    current++;
  }
  page.url = url;
  updateAddressBar();
};

export const fireStepEvents = (oldUrl, state) => {
  const newUrl = page.url;
  fireAtWindow('popstate', { state });
  if (newUrl !== oldUrl && withoutFragment(newUrl) === withoutFragment(oldUrl)) {
    fireAtWindow('hashchange', { oldURL: oldUrl, newURL: newUrl });
  }
};

/** Returns false if there is no such step. */
const goBy = distance => {
  const target = current + distance;
  if (target < 0) return native.goBack(-target); // to a page before this one
  if (target >= steps.length) return false;

  const oldUrl = page.url;
  steps[current].scrollY = scrollTop();
  current = target;
  const { url, state, scrollY } = steps[current];
  page.url = url;
  updateAddressBar();
  fireStepEvents(oldUrl, state);
  // The page puts its content there first.
  if (scrollY !== undefined) runLater(() => native.scrollTo(scrollY));
  return true;
};

/** Hook historyBack */
export const stepBack = () => canStepBack() && goBy(-1);

/** A page may not say that it is another site's. */
const urlOfSameSite = url => {
  if (url === undefined || url === null) return page.url;
  const target = absoluteUrl(url);
  if (new URL(target).origin !== new URL(page.url).origin) {
    throw createDomException('SecurityError', 'The address belongs to another site');
  }
  return target;
};

export class History {
  scrollRestoration = 'auto';

  get state() {
    return steps[current].state;
  }

  get length() {
    return steps.length;
  }

  pushState(state, _title, url) {
    enterStep(urlOfSameSite(url), state, false);
  }

  replaceState(state, _title, url) {
    enterStep(urlOfSameSite(url), state, true);
  }

  back() {
    this.go(-1);
  }

  forward() {
    this.go(1);
  }

  go(distance = 0) {
    runLater(() => {
      if (distance) goBy(distance);
      else native.navigate(page.url, 1);
    });
  }
}
