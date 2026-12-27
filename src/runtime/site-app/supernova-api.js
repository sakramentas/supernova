// SPDX-License-Identifier: MIT
//
// The global object `supernova`: what our own pages may do beyond the web's APIs. No site gets it.
// The names are fixed, the pages in src/pages use them.
import { native } from '../native.js';
import { getLanguage, setLanguage } from '../platform/locale.js';
import { openSavePage } from './save-site.js';

/** Commands of native.siteApp. All but the first are SITE_APP_... in src/abi/engine_api.h. */
const COMMAND = { PREVIEW_ICON: 0, INSTALL: 1, REMOVE: 2, UPDATE: 3 };

/**
 * install, remove and update return at once, whether the order was taken; one is worked on at a
 * time. state() tells how far it is.
 */
export const supernovaApi = {
  /** The browser's version, such as "0.7.0" */
  version: SUPERNOVA_VERSION,

  /** The installed site apps and the progress of the last order */
  state: () => JSON.parse(native.siteApps()),

  /** Opens the page that asks how to save a site. @type {(site: import("./save-site.js").SiteDescription) => void} */
  saveSite: openSavePage,

  /**
   * Draws the icon that a site app would get; <img src=address> shows it. Returns how large the
   * picture was, or 0 if it is none.
   */
  previewIcon: (address, picture, letter, colour) =>
    native.siteApp(COMMAND.PREVIEW_ICON, 0, address, '', picture, letter, colour),

  /** picture: the bytes of an image file, or null for a letter on a colour (0xAARRGGBB). */
  install: (name, url, picture, letter, colour) =>
    native.siteApp(COMMAND.INSTALL, 0, name, url, picture, letter, colour) > 0,

  remove: id => native.siteApp(COMMAND.REMOVE, id, '', '', null, '', 0) > 0,

  /** Without a picture and with an empty letter, the app keeps its icon. */
  update: (id, name, picture, letter, colour) =>
    native.siteApp(COMMAND.UPDATE, id, name, '', picture, letter, colour) > 0,

  /** Deletes the cookies of all sites. */
  clearCookies: () => native.cookies(),

  /** The language that sites are told, such as "pt-BR" */
  language: getLanguage,
  setLanguage,
};
