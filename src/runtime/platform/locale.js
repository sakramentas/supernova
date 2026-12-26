// SPDX-License-Identifier: MIT
//
// The language that the person has chosen on our settings page. Pages see it as navigator.language
// and as the default of Intl and toLocaleString. It is a file of its own, with nothing but the code
// in it ("pt-BR"), so that the host can read it too.
import { native } from '../native.js';

const LANGUAGE_FILE = 'language.txt';
const DEFAULT_LANGUAGE = 'en-US';
const LANGUAGE_CODE = /^[a-z]{2,3}(-[a-z0-9]+)*$/i;

/**
 * What Intl's resolvedOptions() reports. It has no influence on anything: dates are shown in the
 * local time of the unit, whose zone the runtime does not know.
 */
export const TIME_ZONE = 'America/Sao_Paulo';

/** @type {string | null} Null until somebody asks: most pages never do. */
let language = null;

const readLanguage = () => {
  const file = native.readFile(LANGUAGE_FILE);
  const code = file ? native.decodeUtf8(file).trim() : '';
  return LANGUAGE_CODE.test(code) ? code : DEFAULT_LANGUAGE;
};

/** navigator.language */
export const getLanguage = () => (language ??= readLanguage());

/** navigator.languages: ['pt-BR', 'pt', 'en'] */
export const getLanguages = () => {
  const code = getLanguage();
  return [...new Set([code, code.split('-')[0], 'en'])];
};

/** Holds for this page and for all that are opened from now on. */
export const setLanguage = code => {
  if (!LANGUAGE_CODE.test(code)) throw new RangeError('Not a language code: ' + code);
  language = code;
  native.writeFile(LANGUAGE_FILE, code);
};
