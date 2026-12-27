// SPDX-License-Identifier: MIT
//
// preventDefault() in a listener for touches keeps the page from scrolling. Browsers do not let
// every listener do that: many scripts call it for the whole document without meaning it.

const TOUCH_TYPES = new Set(['touchstart', 'touchmove', 'wheel', 'mousewheel']);

const isWholePage = target =>
  target.nodeType === 9 || target.localName === 'html' || target.localName === 'body';

/**
 * Whether preventDefault() has no effect in a listener. The page says so with { passive: true }.
 * Without a word from it, listeners of the document, <html> and <body> are passive for touches.
 */
export const isPassive = (type, target, options) =>
  options?.passive ?? (TOUCH_TYPES.has(type) && isWholePage(target));

globalThis.__isPassive = isPassive; // for linkedom, see build.mjs
