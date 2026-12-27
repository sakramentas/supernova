// SPDX-License-Identifier: MIT
// Select one supported source before the layout engine asks for bytes. The IHU has one
// physical pixel per CSS pixel at 100% zoom. Avoid fetching both the preview and the HD image.
import { native } from '../native.js';
import { matchMedia } from '../platform/media-query.js';

const supported = /^image\/(?:webp|png|gif|jpeg|bmp|svg\+xml)$/i;
const choose = (element, fallback) => {
  const sources = element.getAttribute('srcset');
  if (!sources) return fallback;
  const sizes = (element.getAttribute('sizes') || '').trim();
  const width = native.viewport()[0];
  const size = /^\d+(?:\.\d+)?(px|vw)$/.exec(sizes);
  const slot = size ? parseFloat(sizes) * (size[1] === 'vw' ? width / 100 : 1) : width;
  let density = 0;
  let best = '';
  // A comma inside a URL (especially a data URL) is not a candidate separator.
  const candidates = /(?:^|,)[\s,]*([^\s,][^\s]*?)(?:\s+(\d*\.?\d+)(w|x))?\s*(?=,\s|,?$)/g;
  for (const [, url, number, unit] of sources.matchAll(candidates)) {
    const value = unit === 'w' ? Number(number) / slot : Number(number || 1);
    if (!(value > 0) || !Number.isFinite(value)) continue;
    if (!best || (density < 1 ? value > density : value >= 1 && value < density)) {
      best = url;
      density = value;
    }
  }
  return best || fallback;
};

export const imageSource = image => {
  const parent = image.parentElement;
  if (parent?.localName === 'picture') {
    for (
      let child = parent.firstElementChild;
      child && child !== image;
      child = child.nextElementSibling
    ) {
      if (child.localName !== 'source') continue;
      const type = child.getAttribute('type');
      const media = child.getAttribute('media');
      if ((type && !supported.test(type)) || (media && !matchMedia(media).matches)) continue;
      const candidate = choose(child, '');
      if (candidate) return candidate;
    }
  }
  return choose(image, image.getAttribute('src') || '');
};
