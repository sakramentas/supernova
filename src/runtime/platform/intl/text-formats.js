// SPDX-License-Identifier: MIT
//
// The smaller classes of Intl, which deal with words.
import { Formatter } from './formatter.js';
import { NumberFormat } from './number-format.js';

export class PluralRules extends Formatter {
  _name = 'PluralRules';

  select(value) {
    if (this._options.type === 'ordinal') return this._conventions.ordinalCategory(value);
    return this._conventions.isSingular(Math.abs(value)) ? 'one' : 'other';
  }
}

export class RelativeTimeFormat extends Formatter {
  _name = 'RelativeTimeFormat';

  format(value, unitName) {
    const { units, relativeNames, past, future } = this._conventions;
    const unit = String(unitName).replace(/s$/, '');
    if (!units[unit]) throw new RangeError('Invalid unit ' + unit);

    const name = relativeNames[unit]?.[value + 1];
    if (this._options.numeric === 'auto' && name) return name;

    const amount = Math.abs(value);
    const [singular, plural] = units[unit];
    const number = new NumberFormat(this._locale).format(amount);
    const time = `${number} ${amount === 1 ? singular : plural}`;
    return value < 0 || Object.is(value, -0) ? past(time) : future(time);
  }

  formatToParts(value, unit) {
    return [{ type: 'literal', value: this.format(value, unit) }];
  }
}

export class ListFormat extends Formatter {
  _name = 'ListFormat';

  format(list) {
    const items = [...list];
    if (items.length < 2) return items.join('');
    const { and, or, hasSerialComma } = this._conventions;
    const conjunction = this._options.type === 'disjunction' ? or : and;
    const comma = hasSerialComma && items.length > 2 ? ',' : '';
    return items.slice(0, -1).join(', ') + comma + conjunction + items.at(-1);
  }
}

const compareValues = (a, b) => {
  if (a === b) return 0;
  return a < b ? -1 : 1;
};

/** Without accents and in small letters */
const simplify = text =>
  String(text)
    .normalize('NFD')
    .replace(/[\u0300-\u036f]/g, '')
    .toLowerCase();

export class Collator extends Formatter {
  _name = 'Collator';

  constructor(locales, options) {
    super(locales, options);
    this.compare = this.compare.bind(this); // for list.sort(collator.compare)
  }

  /** numeric: looks only at a number with which both texts begin. */
  compare(a, b) {
    if (this._options.numeric) {
      const first = parseFloat(a);
      const second = parseFloat(b);
      const areNumbers = !Number.isNaN(first) && !Number.isNaN(second);
      if (areNumbers && first !== second) return compareValues(first, second);
    }
    return compareValues(simplify(a), simplify(b));
  }
}

const WORDS_AND_GAPS = /[\p{L}\p{N}_]+|[^\p{L}\p{N}_]+/gu;

export class Segmenter extends Formatter {
  _name = 'Segmenter';

  segment(text) {
    const isByWord = this._options.granularity === 'word';
    const segments = isByWord ? text.match(WORDS_AND_GAPS) || [] : [...text];
    let index = 0;
    return segments.map(segment => {
      const start = index;
      index += segment.length;
      return { segment, index: start, input: text, isWordLike: /[\p{L}\p{N}]/u.test(segment) };
    });
  }
}
