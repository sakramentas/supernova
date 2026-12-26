// SPDX-License-Identifier: MIT
//
// What people type and see as an address.

// DuckDuckGo's page without scripts: it opens fast, and the captchas of others cannot be solved here.
const SEARCH = 'https://lite.duckduckgo.com/lite/?q=';

// An address, or words to search for, as a URL. Returns '' for nothing.
export const toUrl = typed => {
  const text = typed.trim();
  if (!text || /^\w+:\/\//.test(text)) return text;
  const isAddress = !text.includes(' ') && text.includes('.');
  if (!isAddress) return SEARCH + encodeURIComponent(text);
  return `https://${text}${text.includes('/') ? '' : '/'}`;
};

// Without what everybody knows: https://, www. and the last slash.
export const toShownAddress = url =>
  url
    .replace(/^app:\/\/local\//, 'supernova://')
    .replace(/^https?:\/\/(www\.)?/, '')
    .replace(/\/$/, '');

export const hostName = url => {
  try {
    return new URL(url).hostname.replace(/^www\./, '');
  } catch {
    return '';
  }
};
