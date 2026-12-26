// SPDX-License-Identifier: MIT
//
// Google sometimes asks for proof that a person is searching. The proof (a captcha) is a page
// within the page, which cannot be shown here. The same words can be looked for elsewhere.
import { URL } from '../net/url.js';
import { askPerson, isDialogOpen } from './dialogs.js';
import { navigateTo } from './navigation.js';
import { page } from './state.js';

const GOOGLE_HOST = /(^|\.)google\.[a-z]{2,3}(\.[a-z]{2})?$/;

/** The address of the results page that Google holds back is in the parameter "continue". */
const searchedWords = url => {
  try {
    return new URL(url.searchParams.get('continue')).searchParams.get('q') || '';
  } catch {
    return '';
  }
};

const searchElsewhere = words => {
  const query = words ? '?q=' + encodeURIComponent(words) : '';
  navigateTo('https://lite.duckduckgo.com/lite/' + query);
};

export const offerOtherSearchAtCaptcha = () => {
  const url = new URL(page.url);
  const isCaptcha = GOOGLE_HOST.test(url.hostname) && url.pathname.startsWith('/sorry/');
  if (!isCaptcha || isDialogOpen()) return;

  const words = searchedWords(url);
  askPerson(
    'Google wants proof that you are a person (a captcha). That test is a page inside the page,' +
      ' which Supernova cannot show yet.\n\n' +
      (words ? `Search for \u201c${words}\u201d on DuckDuckGo?` : 'Search on DuckDuckGo instead?'),
    { no: 'Stay here', yes: 'Search on DuckDuckGo' },
    () => searchElsewhere(words),
  );
};
