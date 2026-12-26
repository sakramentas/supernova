// SPDX-License-Identifier: MIT
//
// Finds the best picture of a site for a 176-pixel icon.

import { isIcoFile, largestIcon } from './ico-file.js';

const SMALL = 48; // below this an icon has to be enlarged
const TINY = 12; // some sites answer with an empty picture of one pixel
const TOO_LARGE = 512; // a poster: slow to load, and no better
const MAX_TRIES = 8;
const MAX_ICONS = 3;

// "#1a2b3c" as 0xAARRGGBB, or 0 if a white letter would not be legible on it.
export const usableColour = text => {
  const match = /^#([0-9a-f]{3}|[0-9a-f]{6})$/i.exec(text || '');
  if (!match) return 0;
  const digits = match[1].length === 3 ? [...match[1]].map(d => d + d).join('') : match[1];
  const rgb = parseInt(digits, 16);
  const brightness = (rgb >> 16) * 0.3 + ((rgb >> 8) & 255) * 0.59 + (rgb & 255) * 0.11;
  return brightness > 25 && brightness < 190 ? (0xff000000 | rgb) >>> 0 : 0;
};

const declaredSize = sizes =>
  Math.max(
    0,
    ...String(sizes || '')
      .split(/\s+/)
      .map(size => (/svg|any/.test(size) ? 192 : parseInt(size) || 0)),
  );

// Higher is tried earlier. When a site does not say how large an icon is, its kind tells.
const rank = icon => {
  const isVector = /\.svg(\?|$)/.test(icon.src);
  const size = declaredSize(icon.sizes) || (icon.apple ? 180 : isVector ? 190 : 90);
  if (size > TOO_LARGE) return 150;
  return size + (icon.apple || icon.maskable ? 5 : 0); // those are made to fill a square
};

// Many sites have these without saying so.
const wellKnownIcons = siteUrl => [
  { src: new URL('/apple-touch-icon.png', siteUrl).href, sizes: '100x100' },
  { src: new URL('/favicon.ico', siteUrl).href, sizes: '48x48' },
];

const load = async src => {
  const response = await fetch(src);
  if (!response.ok) return null;
  const file = await response.arrayBuffer();
  return isIcoFile(file) ? largestIcon(file) : file;
};

// Calls onIcon(file) for up to MAX_ICONS icons, the best first. Without any call the site has none.
export const loadIcons = async (icons, siteUrl, onIcon) => {
  const candidates = [...icons, ...wellKnownIcons(siteUrl)].sort((a, b) => rank(b) - rank(a));
  const small = []; // used only when there is nothing better
  const tried = new Set();
  let found = 0;
  for (const { src } of candidates) {
    if (tried.size === MAX_TRIES || found === MAX_ICONS) break;
    if (tried.has(src)) continue;
    tried.add(src);
    try {
      const file = await load(src);
      const side = file ? supernova.previewIcon(`try:${src}`, file, 'x', 0) : 0;
      if (side >= SMALL) {
        found++;
        onIcon(file);
      } else if (side >= TINY) {
        small.push({ file, side });
      }
    } catch (error) {
      console.log(`[save-site] icon: ${error}`);
    }
  }
  small.sort((a, b) => b.side - a.side);
  for (const { file } of small.slice(0, MAX_ICONS - found)) onIcon(file);
};
