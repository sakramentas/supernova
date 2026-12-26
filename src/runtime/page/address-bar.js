// SPDX-License-Identifier: MIT
//
// Tells the toolbar above the page where we are, what the page is called and whether its star is
// filled.
import { native } from '../native.js';
import { isSavedSite } from '../site-app/saved-sites.js';
import { canStepBack } from './history.js';
import { page } from './state.js';

/** What the toolbar knows @type {{ url: string, title: string, canGoBack: boolean } | null} */
let shown = null;
let isSaved = false;

export const pageTitle = () => (page.document.querySelector('title')?.textContent || '').trim();

export const updateAddressBar = () => {
  const { url } = page;
  const title = pageTitle();
  const canGoBack = canStepBack();
  const isNewUrl = shown?.url !== url;
  if (!isNewUrl && shown.title === title && shown.canGoBack === canGoBack) return;

  if (isNewUrl) isSaved = isSavedSite(url);
  shown = { url, title, canGoBack };
  native.setAddress(url, title, isSaved, canGoBack);
};
