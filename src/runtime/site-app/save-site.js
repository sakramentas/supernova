// SPDX-License-Identifier: MIT
//
// The star in the toolbar. It leads to a page of ours that asks how to save the site: in the start
// page's list or as a site app. That page learns from its address what this one says about itself.
import { native } from '../native.js';
import { absoluteUrl, isBuiltInUrl } from '../net/addresses.js';
import { pageTitle } from '../page/address-bar.js';
import { page } from '../page/state.js';

const SAVE_PAGE = 'app://local/save-site.html';
const LONGEST_ICON_URL = 20000; // characters: some icons are data: addresses

/**
 * The names of these properties are fixed: src/pages/save-site reads them.
 *
 * @typedef {object} SiteDescription
 * @property {string} url  The only one that has to be there
 * @property {string} [title]
 * @property {string[]} [names]  What the site calls itself, the best one first; some may be empty
 * @property {string} [colour]
 * @property {{ src: string, sizes: string, apple: boolean }[]} [icons]
 * @property {string} [manifest]  The address of its web app manifest
 * @property {number} [app]  The id of an installed site app that is to be updated
 */

/** @param {SiteDescription} site */
export const openSavePage = site => {
  native.navigate(`${SAVE_PAGE}?${encodeURIComponent(JSON.stringify(site))}`, 0);
};

const metaContent = name =>
  page.document
    .querySelector(`meta[name="${name}"],meta[property="${name}"]`)
    ?.getAttribute('content') || '';

/** The <link> elements for which one of the words in `rel` matches */
const linksWith = relation =>
  [...page.document.querySelectorAll('link[rel]')].filter(
    link =>
      link.getAttribute('href') &&
      link
        .getAttribute('rel')
        .split(/\s+/)
        .some(word => relation.test(word)),
  );

const addressOf = link => absoluteUrl(link.getAttribute('href'));

const describeIcon = link => ({
  src: addressOf(link),
  sizes: link.getAttribute('sizes') || '',
  apple: /apple/i.test(link.getAttribute('rel')),
});

/** Hook starPressed */
export const saveThisSite = () => {
  if (isBuiltInUrl(page.url)) return;
  const manifests = linksWith(/^manifest$/i);
  openSavePage({
    url: page.url,
    title: pageTitle(),
    names: ['apple-mobile-web-app-title', 'application-name', 'og:site_name'].map(metaContent),
    colour: metaContent('theme-color'),
    icons: linksWith(/^(icon|apple-touch-icon.*)$/i)
      .map(describeIcon)
      .filter(icon => icon.src.length < LONGEST_ICON_URL),
    manifest: manifests.length ? addressOf(manifests[0]) : '',
  });
};
