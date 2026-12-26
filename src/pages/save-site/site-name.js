// SPDX-License-Identifier: MIT
//
// Finds a name that fits under an icon.
import { hostName } from '../shared/address.js';

export const MAX_LENGTH = 20;

// Control characters and quotes would break the package's manifest.
export const clean = text =>
  String(text || '')
    .replace(/[\p{Cc}"]/gu, ' ')
    .replace(/\s+/g, ' ')
    .trim();

const shorten = text => {
  if (text.length <= MAX_LENGTH) return text;
  const wholeWords = text.slice(0, MAX_LENGTH + 1).replace(/\s+\S*$/, '');
  return wholeWords.slice(0, MAX_LENGTH);
};

// "www.bbc.co.uk" → "Bbc", "packagist.org" → "Packagist"
export const nameFromHost = url => {
  const labels = hostName(url).split('.');
  const country = labels.at(-1).length === 2 && labels.at(-2)?.length <= 3; // co.uk, com.br
  const name = (labels.length > 2 && country ? labels.at(-3) : labels.at(-2)) || labels[0];
  return name[0].toUpperCase() + name.slice(1);
};

// `names`: what the site calls itself in its meta tags and its manifest, best first.
export const suggestName = ({ url, title, names }) => {
  const fromHost = nameFromHost(url);
  // titles look like "Page - Site" or "Site: something"
  const parts = clean(title)
    .split(/\s+[|\u2013\u2014\u00b7:-]\s+|:\s/)
    .map(clean)
    .filter(Boolean);
  const likeHost = parts.find(part =>
    part.toLowerCase().replace(/\W/g, '').includes(fromHost.toLowerCase()),
  );
  const candidates = [
    names.map(clean).find(name => name && name.length <= 24),
    likeHost && likeHost.length <= 24 && likeHost,
    parts[0] && parts[0].length <= MAX_LENGTH && parts[0],
    fromHost,
  ];
  return shorten(candidates.find(Boolean));
};
