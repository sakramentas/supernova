// SPDX-License-Identifier: MIT
//
// A small Intl, because QuickJS has none: numbers, dates, plurals and "3 days ago" in English and
// Portuguese. Many scripts ask for it when they start and would stop there without it.
import { DateTimeFormat } from './date-time-format.js';
import { toArray } from './formatter.js';
import { NumberFormat } from './number-format.js';
import {
  Collator,
  ListFormat,
  PluralRules,
  RelativeTimeFormat,
  Segmenter,
} from './text-formats.js';

/** For the classes that the standard allows to be called without `new` */
const callable = FormatClass =>
  new Proxy(FormatClass, { apply: (_target, _this, args) => new FormatClass(...args) });

const defineMethod = (prototype, name, method) => {
  Object.defineProperty(prototype, name, { value: method, writable: true, configurable: true });
};

/** defaults: see DateTimeFormat */
const dateMethod = defaults =>
  function (locales, options) {
    if (Number.isNaN(+this)) return 'Invalid Date';
    return new DateTimeFormat(locales, options, defaults).format(this);
  };

export const installIntl = () => {
  globalThis.Intl = {
    NumberFormat: callable(NumberFormat),
    DateTimeFormat: callable(DateTimeFormat),
    Collator: callable(Collator),
    PluralRules,
    RelativeTimeFormat,
    ListFormat,
    Segmenter,
    getCanonicalLocales: toArray,
    supportedValuesOf: () => [],
  };
  defineMethod(Number.prototype, 'toLocaleString', function (locales, options) {
    return new NumberFormat(locales, options).format(this);
  });
  defineMethod(Date.prototype, 'toLocaleString', dateMethod('all'));
  defineMethod(Date.prototype, 'toLocaleDateString', dateMethod('date'));
  defineMethod(Date.prototype, 'toLocaleTimeString', dateMethod('time'));
};
