// SPDX-License-Identifier: MIT
import { Formatter } from './formatter.js';

const CURRENCY_SIGNS = { BRL: 'R$', USD: '$', EUR: '€', GBP: '£', JPY: '¥' };

const COMPACT_STEPS = [
  [1e9, 'billion'],
  [1e6, 'million'],
  [1e3, 'thousand'],
];

const MOST_FRACTION_DIGITS = { currency: 2, percent: 0 }; // by style; otherwise 3

/** How many digits may and must stand after the point, by the options */
const fractionDigits = options => {
  const { style, minimumFractionDigits, maximumFractionDigits } = options;
  const usualMost = MOST_FRACTION_DIGITS[style] ?? 3;
  const most = maximumFractionDigits ?? Math.max(minimumFractionDigits ?? 0, usualMost);
  const least = minimumFractionDigits ?? (style === 'currency' ? 2 : 0);
  return { most, least: Math.min(least, most) };
};

export class NumberFormat extends Formatter {
  _name = 'NumberFormat';

  format(value) {
    const options = this._options;
    const { most, least } = fractionDigits(options);
    let number = Number(value);
    if (Number.isNaN(number)) return 'NaN';

    let digits = most;
    let suffix = '';
    if (options.style === 'percent') {
      number *= 100;
      suffix = '%';
    }
    if (options.notation === 'compact') {
      const step = COMPACT_STEPS.find(([size]) => Math.abs(number) >= size);
      if (step) {
        number /= step[0];
        suffix = this._conventions.compactSuffixes[step[1]];
        digits = Math.abs(number) < 10 ? 1 : 0;
      }
    }
    if (!Number.isFinite(number)) return number < 0 ? '-∞' : '∞';

    const text = this._withSeparators(Math.abs(number).toFixed(Math.min(digits, 20)), least);
    const minus = number < 0 && /[1-9]/.test(text) ? '-' : ''; // no "-0"
    return minus + this._currencySign() + text + suffix;
  }

  formatToParts(value) {
    return [{ type: 'literal', value: this.format(value) }];
  }

  _currencySign() {
    const { style, currency } = this._options;
    if (style !== 'currency') return '';
    return (CURRENCY_SIGNS[currency] || currency) + this._conventions.currencyGap;
  }

  /** text: from toFixed. leastDigits: so many zeros at the end stay. */
  _withSeparators(text, leastDigits) {
    const { minimumIntegerDigits = 1, useGrouping } = this._options;
    const { groupSeparator, decimalSeparator } = this._conventions;
    let [whole, fraction = ''] = text.split('.');
    while (fraction.length > leastDigits && fraction.endsWith('0')) {
      fraction = fraction.slice(0, -1);
    }
    whole = whole.padStart(minimumIntegerDigits, '0');
    if (useGrouping !== false) whole = whole.replace(/\B(?=(\d{3})+$)/g, groupSeparator);
    return fraction ? whole + decimalSeparator + fraction : whole;
  }
}
