// SPDX-License-Identifier: MIT
//
// The <link> elements that make the page load something.
import { fire } from '../dom/events.js';
import { absoluteUrl } from '../net/addresses.js';
import { preloadModule } from './modules.js';
import { loadLinkedSheet } from './style-sheets.js';

const loadPreloadedModule = async (link, url) => {
  try {
    await preloadModule(url);
    fire(link, 'load', {}, false);
  } catch {
    fire(link, 'error', {}, false);
  }
};

/** Returns a promise if the page should not be shown before the link has been loaded. */
export const loadLink = link => {
  const relation = link.getAttribute('rel') || '';
  const target = link.getAttribute('href');
  if (!target) return undefined;
  if (/\bstylesheet\b/.test(relation)) return loadLinkedSheet(link, absoluteUrl(target));
  if (/\bmodulepreload\b/.test(relation)) loadPreloadedModule(link, absoluteUrl(target));
  return undefined;
};
