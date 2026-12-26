// SPDX-License-Identifier: MIT
//
// Dates in the unit's own time or, on request, in UTC. Other time zones are not known: the option
// timeZone has no influence unless it is UTC.
import { Formatter } from './formatter.js';

const DATE_STYLES = {
  full: { weekday: 'long', day: 'numeric', month: 'long', year: 'numeric' },
  long: { day: 'numeric', month: 'long', year: 'numeric' },
  medium: { day: 'numeric', month: 'short', year: 'numeric' },
  short: { day: '2-digit', month: '2-digit', year: '2-digit' },
};

const SHORT_TIME = { hour: '2-digit', minute: '2-digit' };
const USUAL_TIME = { ...SHORT_TIME, second: '2-digit' };

const FIELDS = ['weekday', 'year', 'month', 'day', 'hour', 'minute', 'second'];

const twoDigits = number => String(number).padStart(2, '0');

const numeral = (number, style) => (style === '2-digit' ? twoDigits(number % 100) : String(number));

/** What a date is written with if the page does not say it */
const usualFields = (defaults, { usualDate }) => {
  if (defaults === 'date') return usualDate;
  if (defaults === 'time') return USUAL_TIME;
  return { ...usualDate, ...USUAL_TIME };
};

/** Collects the parts of the text. */
class Parts {
  constructor() {
    this.list = [];
  }

  add(type, value) {
    this.list.push({ type, value: String(value) });
  }

  /** Not before the first part */
  separate(text) {
    if (this.list.length) this.add('literal', text);
  }
}

export class DateTimeFormat extends Formatter {
  _name = 'DateTimeFormat';

  /** defaults: "date", "time" or "all". The toLocale...String functions need the last two. */
  constructor(locales, options, defaults = 'date') {
    super(locales, options);
    this._defaults = defaults;
  }

  format(value) {
    return this.formatToParts(value)
      .map(part => part.value)
      .join('');
  }

  formatToParts(value) {
    const date = value === undefined ? new Date() : new Date(value);
    if (Number.isNaN(+date)) throw new RangeError('Invalid time value');
    const prefix = /^(UTC|GMT)$/i.test(this._options.timeZone || '') ? 'getUTC' : 'get';
    const read = field => date[prefix + field]();
    const fields = this._fields();

    const parts = new Parts();
    this._addDate(parts, fields, read);
    if (fields.hour || fields.minute || fields.second) this._addTime(parts, fields, read);
    return parts.list;
  }

  /** The options, with the styles and the defaults written out */
  _fields() {
    const options = this._options;
    const { dateStyle, timeStyle } = options;
    const date = DATE_STYLES[dateStyle];
    const time = timeStyle && (timeStyle === 'short' ? SHORT_TIME : USUAL_TIME);
    if (date || time) return { ...options, ...date, ...time };
    if (FIELDS.some(field => options[field])) return options;
    return { ...options, ...usualFields(this._defaults, this._conventions) };
  }

  _abbreviate(name) {
    return name.slice(0, 3) + this._conventions.abbreviationEnd;
  }

  _month(number, style) {
    const name = this._conventions.months[number];
    if (style === 'long') return name;
    if (style === 'short') return this._abbreviate(name);
    if (style === 'narrow') return name[0].toUpperCase();
    return numeral(number + 1, style);
  }

  _addDate(parts, { weekday, day, month, year }, read) {
    const { weekdays, isDayFirst, separatorBefore } = this._conventions;
    if (weekday) {
      const name = weekdays[read('Day')];
      parts.add('weekday', weekday === 'long' ? name : this._abbreviate(name));
      if (day || month || year) parts.add('literal', ', ');
    }
    const texts = {
      day: day && numeral(read('Date'), day),
      month: month && this._month(read('Month'), month),
      year: year && numeral(read('FullYear'), year),
    };
    const order = isDayFirst ? ['day', 'month', 'year'] : ['month', 'day', 'year'];
    const isMonthInWords = /long|short|narrow/.test(month);
    order
      .filter(part => texts[part])
      .forEach((part, index) => {
        if (index) parts.add('literal', isMonthInWords ? separatorBefore(part, !!day) : '/');
        parts.add(part, texts[part]);
      });
  }

  _hasTwelveHours({ hour12, hourCycle }) {
    if (hour12 !== undefined && hour12 !== null) return hour12;
    return hourCycle ? /h1[12]/.test(hourCycle) : this._conventions.hasTwelveHours;
  }

  _addTime(parts, fields, read) {
    const { hour, minute, second } = fields;
    const hasTwelveHours = this._hasTwelveHours(fields);
    const hours = read('Hours');
    parts.separate(', ');
    if (hour) {
      if (!hasTwelveHours) parts.add('hour', twoDigits(hours));
      else parts.add('hour', numeral(hours % 12 || 12, hour));
    }
    if (minute) {
      if (hour) parts.add('literal', ':');
      parts.add('minute', twoDigits(read('Minutes')));
    }
    if (second) {
      if (hour || minute) parts.add('literal', ':');
      parts.add('second', twoDigits(read('Seconds')));
    }
    if (hour && hasTwelveHours) {
      parts.add('literal', ' ');
      parts.add('dayPeriod', hours < 12 ? 'AM' : 'PM');
    }
  }
}
