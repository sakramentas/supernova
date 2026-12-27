// SPDX-License-Identifier: MIT
//
// matchMedia and getComputedStyle, as far as the runtime knows the answers. The engine does the
// styles; it can be asked for the place of an element, not for its colours.
import { viewportWidth, viewportHeight } from '../dom/geometry.js';

const FONT_SIZE = 16; // px

const MAX_WIDTH = /(?:max-width:|width\s*<=?)\s*([\d.]+)(\w+)/;
const MIN_WIDTH = /(?:min-width:|width\s*>=?)\s*([\d.]+)(\w+)/;

/** The width that a query names in px, or undefined */
const widthIn = (query, pattern) => {
  const match = pattern.exec(query);
  if (!match) return undefined;
  const [, number, unit] = match;
  return unit.endsWith('em') ? number * FONT_SIZE : +number;
};

/** Width, aspect ratio and orientation are also used by responsive pictures. */
const matches = query => {
  const maxWidth = widthIn(query, MAX_WIDTH);
  const minWidth = widthIn(query, MIN_WIDTH);
  const ratio = /(min|max)-aspect-ratio:\s*([\d.]+)\s*\/\s*([\d.]+)/.exec(query);
  const orientation = /orientation:\s*(landscape|portrait)/.exec(query);
  if (maxWidth === undefined && minWidth === undefined && !ratio && !orientation) {
    return /dark/.test(query);
  }
  const width = viewportWidth();
  const height = viewportHeight();
  if (orientation && width > height !== (orientation[1] === 'landscape')) return false;
  if (ratio) {
    const difference = width * Number(ratio[3]) - height * Number(ratio[2]);
    if (ratio[1] === 'max' ? difference > 0 : difference < 0) return false;
  }
  return width <= (maxWidth ?? Infinity) && width >= (minWidth ?? 0);
};

/** The answer is not told again when the window changes its size. */
export const matchMedia = query => ({
  media: query,
  matches: matches(query),
  addEventListener() {},
  removeEventListener() {},
  addListener() {},
  removeListener() {},
});

/** Knows only what stands in the element's own style attribute. */
export const getComputedStyle = element => {
  const valueOf = name => {
    if (name === 'getPropertyValue') {
      return property => element.style?.getPropertyValue?.(property) || '';
    }
    if (name === 'display') return element.style?.display || 'block';
    return element.style?.[name] || '';
  };
  return new Proxy({}, { get: (_, name) => valueOf(name) });
};
