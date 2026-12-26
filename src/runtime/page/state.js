// SPDX-License-Identifier: MIT
//
// The state that many modules share: which page this is. Everything else is private to the module
// that looks after it. The runtime starts anew for every page, so nothing here is ever reset.

export const page = {
  /** @type {Document | null} Null until startPage has parsed the page. */
  document: null,

  /** Where the page is. history.pushState changes it. */
  url: 'app://local/',

  /** What <base href> says, or null. Relative addresses count from there. */
  baseHref: null,

  /** @type {Element | null} Changed only by input/focus.js. */
  focused: null,

  /** document.readyState: "loading", "interactive" or "complete". Changed only by page/start.js. */
  readyState: 'loading',
};
