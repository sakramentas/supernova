// SPDX-License-Identifier: MIT
//
// Prepares CSS for the engine: whole addresses, and modern CSS translated into older one.
import { native } from '../native.js';
import { absoluteUrl } from '../net/addresses.js';

/** url(...) with or without quotes, but not data: addresses and references within an SVG */
const RELATIVE_URL = /url\(\s*(['"]?)(?!data:|#)([^'")]+)\1\s*\)/g;

/** Addresses in a sheet count from the address of the sheet, not from that of the page. */
const resolveUrls = (css, sheetUrl) => {
  if (!css.includes('url(')) return css;
  return css.replace(RELATIVE_URL, (_, quote, url) => `url("${absoluteUrl(url, sheetUrl)}")`);
};

/** Hands a style sheet over to the engine and returns its number there. */
export const addStyleSheet = (css, sheetUrl) => native.addStyleSheet(resolveUrls(css, sheetUrl));

/** Something in a style attribute that the engine's CSS library does not know */
const NEEDS_TRANSLATION =
  /oklch|oklab|\blch|\blab\(|color-mix|light-dark|env\(|\d[dsl]v[hw]|-inline|-block|place-|infinity|e\+?38/;

const CACHE_SIZE = 400;

/** The same few styles come again at every rendering. @type {Map<string, string>} */
const translatedStyles = new Map();

/** Translates the declarations of a style="..." attribute. */
export const prepareStyleAttribute = declarations => {
  if (!NEEDS_TRANSLATION.test(declarations)) return declarations;
  let translated = translatedStyles.get(declarations);
  if (translated === undefined) {
    // The engine translates whole rules.
    const rule = native.lowerCss(`x{${declarations}}`);
    translated = /^x\{([^]*)\}$/.exec(rule)?.[1] ?? declarations;
    if (translatedStyles.size > CACHE_SIZE) translatedStyles.clear();
    translatedStyles.set(declarations, translated);
  }
  return translated;
};
