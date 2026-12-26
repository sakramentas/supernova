// SPDX-License-Identifier: MIT
//
// The style sheets of the page: <style> and <link rel=stylesheet>.
import { SHEET } from 'linkedom-symbols';
import { native } from '../native.js';
import { fire } from '../dom/events.js';
import { absoluteUrl } from '../net/addresses.js';
import { requestText } from '../net/requests.js';
import { now } from '../platform/timers.js';
import { markChanged } from './changes.js';
import { prepareStyleSheet } from './css-text.js';
import { page } from './state.js';

const DEEPEST_IMPORT = 3;
const LONGEST_WAIT = 3000; // ms

const IMPORT_RULE = /@import\s+(?:url\()?\s*['"]?([^'")\s;]+)['"]?\s*\)?([^;]*);/g;

/** The CSS of a <link>, empty while it is on its way @type {Map<Element, string>} */
const linkedSheets = new Map();

/** What has been made of the text of a <style> @type {WeakMap<Element, {text, css}>} */
const preparedStyles = new WeakMap();

/** When the page began to wait for its first sheets, or 0 */
let waitingSince = 0;

/**
 * Brings a sheet with everything that it imports. An @import is replaced by its text in front of
 * the sheet; its media query is not regarded.
 */
const requestSheet = async (url, depth = 0) => {
  const imports = [];
  const css = (await requestText(url)).replace(IMPORT_RULE, (_, importedUrl) => {
    imports.push(absoluteUrl(importedUrl, url));
    return '';
  });
  if (depth >= DEEPEST_IMPORT) imports.length = 0;
  const imported = await Promise.all(
    imports.map(importedUrl => requestSheet(importedUrl, depth + 1).catch(() => '')),
  );
  return imported.join('') + prepareStyleSheet(css, url);
};

/** Brings the sheet of a <link rel=stylesheet>. The promise is never rejected. */
export const loadLinkedSheet = async (link, url) => {
  if (linkedSheets.has(link)) return;
  linkedSheets.set(link, '');
  try {
    linkedSheets.set(link, await requestSheet(url));
    markChanged();
    fire(link, 'load', {}, false);
  } catch (error) {
    native.log('[page] sheet: ' + error);
    fire(link, 'error', {}, false);
  }
};

/** Until the promise is settled the page is not shown, or it would jump, but not for too long. */
export const holdRenderingUntil = async promise => {
  waitingSince = now();
  await promise;
  waitingSince = 0;
};

export const isRenderingHeld = () => waitingSince > 0 && now() - waitingSince < LONGEST_WAIT;

const withMediaQuery = (element, css) => {
  const media = element.getAttribute('media');
  return media && media !== 'all' ? `@media ${media}{${css}}` : css;
};

/** The CSS of a <link>, or null if it is not a style sheet. */
export const cssOfLink = link =>
  linkedSheets.has(link) ? withMediaQuery(link, linkedSheets.get(link)) : null;

export const cssOfStyleElement = style => {
  const sheet = style[SHEET];
  const text = sheet?._isChanged ? sheet._toText() : style.textContent;
  let prepared = preparedStyles.get(style);
  if (prepared?.text !== text) {
    prepared = { text, css: prepareStyleSheet(text, page.baseHref || page.url) };
    preparedStyles.set(style, prepared);
  }
  return withMediaQuery(style, prepared.css);
};
