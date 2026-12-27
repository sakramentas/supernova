// SPDX-License-Identifier: MIT
//
// The style sheets of the page: <style> and <link rel=stylesheet>. The engine keeps their text, which
// can be megabytes; here they are numbers.
import { SHEET } from 'linkedom-symbols';
import { native } from '../native.js';
import { fire } from '../dom/events.js';
import { absoluteUrl } from '../net/addresses.js';
import { requestText } from '../net/requests.js';
import { now } from '../platform/timers.js';
import { markChanged } from './changes.js';
import { addStyleSheet } from './css-text.js';
import { page } from './state.js';

const DEEPEST_IMPORT = 3;
const LONGEST_WAIT = 3000; // ms

const IMPORT_RULE = /@import\s+(?:url\()?\s*['"]?([^'")\s;]+)['"]?\s*\)?([^;]*);/g;

/** The sheets of a <link>, none while they are on their way @type {WeakMap<Element, number[]>} */
const linkedSheets = new WeakMap();

/** The sheet of a <style> @type {WeakMap<Element, { text: string, sheet: number }>} */
const styleElements = new WeakMap();

/** Pages come with elements and throw them away again: then their sheets have to go too. */
const abandonedSheets = new FinalizationRegistry(sheet => native.dropStyleSheet(sheet));

/** When the page began to wait for its first sheets, or 0 */
let waitingSince = 0;

/**
 * Brings a sheet with everything that it imports. The imported sheets stand in front of it; the
 * media query of an @import is not regarded.
 * @returns {Promise<number[]>}
 */
const requestSheet = async (url, depth = 0) => {
  const imports = [];
  const css = (await requestText(url)).replace(IMPORT_RULE, (_, importedUrl) => {
    imports.push(absoluteUrl(importedUrl, url));
    return '';
  });
  if (depth >= DEEPEST_IMPORT) imports.length = 0;
  const sheet = addStyleSheet(css, url);
  const imported = await Promise.all(
    imports.map(importedUrl => requestSheet(importedUrl, depth + 1).catch(() => [])),
  );
  return [...imported.flat(), sheet];
};

/** Brings the sheet of a <link rel=stylesheet>. The promise is never rejected. */
export const loadLinkedSheet = async (link, url) => {
  if (linkedSheets.has(link)) return;
  linkedSheets.set(link, []);
  try {
    const sheets = await requestSheet(url);
    linkedSheets.set(link, sheets);
    for (const sheet of sheets) abandonedSheets.register(link, sheet);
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

/** The sheets of a <link>, none if it is something else. */
export const sheetsOfLink = link => linkedSheets.get(link) || [];

export const sheetOfStyleElement = style => {
  const rules = style[SHEET];
  const text = rules?._isChanged ? rules._toText() : style.textContent;
  const known = styleElements.get(style);
  if (known?.text === text) return known.sheet;

  if (known) {
    abandonedSheets.unregister(style);
    native.dropStyleSheet(known.sheet);
  }
  const sheet = addStyleSheet(text, page.baseHref || page.url);
  styleElements.set(style, { text, sheet });
  abandonedSheets.register(style, sheet, style);
  return sheet;
};
