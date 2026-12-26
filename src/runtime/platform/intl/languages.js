// SPDX-License-Identifier: MIT
//
// How numbers, dates and lists are written in the languages that our Intl knows. A locale in
// another language gets the English way.

/**
 * @typedef {object} Conventions
 * @property {string[]} months
 * @property {string[]} weekdays  Beginning with Sunday
 * @property {string} abbreviationEnd  What follows the first three letters of a name
 * @property {string} groupSeparator
 * @property {string} decimalSeparator
 * @property {string} currencyGap  What stands between "$" and the number
 * @property {{ billion: string, million: string, thousand: string }} compactSuffixes
 * @property {boolean} isDayFirst
 * @property {boolean} hasTwelveHours
 * @property {{ day: string, month: string, year: string }} usualDate  For a date without options
 * @property {(part: string, hasDay: boolean) => string} separatorBefore
 *   What stands before "month", "day" or "year" if the month is written as a word
 * @property {string} and
 * @property {string} or
 * @property {boolean} hasSerialComma  "a, b, and c"
 * @property {(n: number) => boolean} isSingular
 * @property {(n: number) => string} ordinalCategory  "one" for 1st, "two" for 2nd...
 * @property {(time: string) => string} past
 * @property {(time: string) => string} future
 * @property {Record<string, string[]>} relativeNames  For one before, now and one after
 * @property {Record<string, [string, string]>} units  Singular and plural
 */

const ORDINAL_CATEGORIES = { 1: 'one', 2: 'two', 3: 'few' };

/** @type {Conventions} */
const ENGLISH = {
  months: [
    'January',
    'February',
    'March',
    'April',
    'May',
    'June',
    'July',
    'August',
    'September',
    'October',
    'November',
    'December',
  ],
  weekdays: ['Sunday', 'Monday', 'Tuesday', 'Wednesday', 'Thursday', 'Friday', 'Saturday'],
  abbreviationEnd: '',
  groupSeparator: ',',
  decimalSeparator: '.',
  currencyGap: '',
  compactSuffixes: { billion: 'B', million: 'M', thousand: 'K' },
  isDayFirst: false,
  hasTwelveHours: true,
  usualDate: { day: 'numeric', month: 'numeric', year: 'numeric' },
  separatorBefore: (part, hasDay) => (part === 'year' && hasDay ? ', ' : ' '),
  and: ' and ',
  or: ' or ',
  hasSerialComma: true,
  isSingular: n => n === 1,
  ordinalCategory(n) {
    const isTeen = n % 100 > 10 && n % 100 < 14;
    return (!isTeen && ORDINAL_CATEGORIES[n % 10]) || 'other';
  },
  past: time => `${time} ago`,
  future: time => `in ${time}`,
  relativeNames: { day: ['yesterday', 'today', 'tomorrow'] },
  units: {
    second: ['second', 'seconds'],
    minute: ['minute', 'minutes'],
    hour: ['hour', 'hours'],
    day: ['day', 'days'],
    week: ['week', 'weeks'],
    month: ['month', 'months'],
    quarter: ['quarter', 'quarters'],
    year: ['year', 'years'],
  },
};

/** @type {Conventions} */
const BRITISH_ENGLISH = {
  ...ENGLISH,
  isDayFirst: true,
  hasTwelveHours: false,
  usualDate: { day: '2-digit', month: '2-digit', year: 'numeric' },
  separatorBefore: () => ' ',
};

/** @type {Conventions} */
const PORTUGUESE = {
  months: [
    'janeiro',
    'fevereiro',
    'março',
    'abril',
    'maio',
    'junho',
    'julho',
    'agosto',
    'setembro',
    'outubro',
    'novembro',
    'dezembro',
  ],
  weekdays: [
    'domingo',
    'segunda-feira',
    'terça-feira',
    'quarta-feira',
    'quinta-feira',
    'sexta-feira',
    'sábado',
  ],
  abbreviationEnd: '.',
  groupSeparator: '.',
  decimalSeparator: ',',
  currencyGap: ' ',
  compactSuffixes: { billion: ' bi', million: ' mi', thousand: ' mil' },
  isDayFirst: true,
  hasTwelveHours: false,
  usualDate: { day: '2-digit', month: '2-digit', year: 'numeric' },
  separatorBefore: () => ' de ',
  and: ' e ',
  or: ' ou ',
  hasSerialComma: false,
  isSingular: n => n < 2,
  ordinalCategory: () => 'other',
  past: time => `há ${time}`,
  future: time => `em ${time}`,
  relativeNames: { day: ['ontem', 'hoje', 'amanhã'] },
  units: {
    second: ['segundo', 'segundos'],
    minute: ['minuto', 'minutos'],
    hour: ['hora', 'horas'],
    day: ['dia', 'dias'],
    week: ['semana', 'semanas'],
    month: ['mês', 'meses'],
    quarter: ['trimestre', 'trimestres'],
    year: ['ano', 'anos'],
  },
};

/** @returns {Conventions} */
export const conventionsOf = locale => {
  if (locale.startsWith('pt')) return PORTUGUESE;
  return locale.includes('-GB') ? BRITISH_ENGLISH : ENGLISH;
};
