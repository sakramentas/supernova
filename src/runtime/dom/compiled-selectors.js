// SPDX-License-Identifier: MIT
//
// css-select, as linkedom sees it, with a memory. It makes a function out of a selector, which
// takes much longer than to use it, and pages ask for the same few selectors again and again.
import { compile as compileAnew } from 'css-select-itself';

const MAX_REMEMBERED = 300;

/** @type {Map<string, (element: Element) => boolean>} */
const compiled = new Map();

export const compile = (selectors, options) => {
  // ":scope" means another element every time.
  if (options.context || typeof selectors !== 'string') return compileAnew(selectors, options);

  const key = (options.xmlMode ? 'xml ' : 'html ') + selectors;
  let test = compiled.get(key);
  if (!test) {
    // The function would also remember which ancestors it has looked at, but the document changes.
    test = compileAnew(selectors, { ...options, cacheResults: false });
    if (compiled.size >= MAX_REMEMBERED) compiled.clear();
    compiled.set(key, test);
  }
  return test;
};

export const is = (element, selectors, options) => compile(selectors, options)(element);
