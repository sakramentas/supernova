// SPDX-License-Identifier: MIT
import { getLanguage, TIME_ZONE } from '../locale.js';
import { conventionsOf } from './languages.js';

export const toArray = locales => [].concat(locales ?? []);

/** The first locale that a page has named, or the one that the person has chosen. */
const localeFrom = locales => {
  const [first] = toArray(locales);
  return String(first && first !== 'default' ? first : getLanguage());
};

/** What all classes of Intl have in common */
export class Formatter {
  constructor(locales, options) {
    this._locale = localeFrom(locales);
    this._conventions = conventionsOf(this._locale);
    this._options = { ...options };
    // Pages hand it on without its object: dates.map(formatter.format)
    if (this.format) this.format = this.format.bind(this);
  }

  static supportedLocalesOf(locales) {
    return toArray(locales);
  }

  resolvedOptions() {
    return {
      locale: this._locale,
      numberingSystem: 'latn',
      calendar: 'gregory',
      timeZone: TIME_ZONE,
      ...this._options,
    };
  }

  /** Every class has its _name, because minification changes the real one. */
  get [Symbol.toStringTag]() {
    return 'Intl.' + this._name;
  }
}
