// SPDX-License-Identifier: MIT
//
// A page that shows nothing says why, or one would think that the network is slow. Modern sites
// often consist of scripts alone; when one of them stops with an error, the page stays empty.
import { native } from '../native.js';
import { hasPendingRequests } from '../net/requests.js';
import { isBuiltInUrl } from '../net/addresses.js';
import { setTimeout } from '../platform/timers.js';
import { markChanged } from './changes.js';
import { renderCard, renderParagraph, SMALL_PRINT } from './overlay.js';
import { page } from './state.js';

/** When to look, in milliseconds after the page has started */
const CHECK_TIMES = [2500, 6000, 15000];

const LONGEST_ERROR = 420; // characters

const VISIBLE_ELEMENTS =
  'img,svg,video,audio,canvas,iframe,input,button,textarea,select,object,embed';

const ELEMENT = 1;
const TEXT = 3;

/** The error that is shown, or an empty string */
let shownError = '';

const hasText = node => {
  if (node.nodeType === TEXT) return /\S/.test(node.data);
  if (node.nodeType !== ELEMENT) return false;
  if (/^(script|style|noscript|template|title)$/.test(node.localName)) return false;
  return [...node.childNodes].some(hasText);
};

const isBlank = () =>
  !page.document.querySelector(VISIBLE_ELEMENTS) && !hasText(page.document.body);

const check = () => {
  const needsNotice = !isBuiltInUrl(page.url) && !hasPendingRequests() && isBlank();
  const error = needsNotice ? native.firstError().slice(0, LONGEST_ERROR) : '';
  if (error === shownError) return;
  shownError = error;
  markChanged();
};

export const watchForBlankPage = () => {
  for (const time of CHECK_TIMES) setTimeout(check, time);
};

/** The HTML of the notice, or an empty string */
export const renderBlankPageNotice = () => {
  if (!shownError) return '';
  return renderCard(
    renderParagraph('This site could not start', 'font-size:28px;font-weight:600') +
      renderParagraph(
        'The page has arrived, but one of its scripts stopped halfway. It is not your connection:' +
          ' the site needs something that Supernova cannot do yet.',
      ) +
      renderParagraph(shownError, 'font-size:16px;color:#b9c4da;word-break:break-word') +
      renderParagraph('A photo of this screen helps to fix it.', `${SMALL_PRINT};margin:0`),
  );
};
