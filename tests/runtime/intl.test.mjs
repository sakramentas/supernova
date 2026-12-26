// SPDX-License-Identifier: MIT
//
// Compares our small Intl (src/runtime/platform/intl) with the one of Node.js.
import assert from 'node:assert/strict';
import { describe, test } from 'node:test';

const nodesIntl = globalThis.Intl;

// The modules expect the engine's functions. With no file to read, the language is the usual one.
globalThis.__native = { readFile: () => null };
const { installIntl } = await import('../../src/runtime/platform/intl/install.js');
installIntl();
const ourIntl = globalThis.Intl;

const DATE = new Date(Date.UTC(2026, 11, 26, 15, 4, 5));

/** Kinds of space do not matter: Node.js uses several. */
const withPlainSpaces = text => text.replace(/\s/g, ' ');

/** format: what a page would do with Intl; it returns a text. */
const agrees = (name, format) =>
  test(name, () =>
    assert.equal(withPlainSpaces(format(ourIntl)), withPlainSpaces(format(nodesIntl))),
  );

/** Formats DATE in UTC, so that the result is the same in every time zone. */
const date = (locale, options) => intl =>
  new intl.DateTimeFormat(locale, { timeZone: 'UTC', ...options }).format(DATE);

const number = (locale, options, value) => intl =>
  new intl.NumberFormat(locale, options).format(value);

describe('NumberFormat', () => {
  agrees('groups thousands in English', number('en-US', {}, 1234567.891));
  agrees('uses a comma for the point in Portuguese', number('pt-BR', {}, -1234.5));
  agrees('currency', number('en-US', { style: 'currency', currency: 'USD' }, 5));
  agrees('percent', number('pt-BR', { style: 'percent' }, 0.256));
  agrees('compact notation', number('en-US', { notation: 'compact' }, 15400000));
  agrees('minimumFractionDigits', number('en-US', { minimumFractionDigits: 2 }, 3));
  agrees('NaN', number('en-US', {}, NaN));
  test('a small negative number does not become "-0"', () => {
    assert.equal(number('en-US', { maximumFractionDigits: 0 }, -0.2)(ourIntl), '0');
  });
  agrees('can be called without new', intl => intl.NumberFormat('en-US').format(1000));
});

describe('DateTimeFormat', () => {
  agrees('month first in the USA', date('en-US'));
  agrees('day first in Brazil', date('pt-BR'));
  agrees('day first in Britain', date('en-GB'));
  agrees('dateStyle long in Portuguese', date('pt-BR', { dateStyle: 'long' }));
  agrees('dateStyle long in Britain', date('en-GB', { dateStyle: 'long' }));
  agrees('dateStyle medium in English', date('en-US', { dateStyle: 'medium' }));
  agrees('dateStyle full in Portuguese', date('pt-BR', { dateStyle: 'full' }));
  agrees('month and year', date('en-US', { month: 'long', year: 'numeric' }));
  agrees('24 hours in Portuguese', date('pt-BR', { hour: '2-digit', minute: '2-digit' }));
  agrees('AM and PM in English', date('en-US', { hour: 'numeric', minute: '2-digit' }));
  agrees(
    'weekday, day, month and year',
    date('en-US', { weekday: 'long', day: 'numeric', month: 'long', year: 'numeric' }),
  );
});

describe('RelativeTimeFormat', () => {
  const relative = (locale, options, value, unit) => intl =>
    new intl.RelativeTimeFormat(locale, options).format(value, unit);

  agrees(
    'in the past, with a unit in the plural',
    relative('en', { numeric: 'always' }, -3, 'days'),
  );
  agrees('in the future in Portuguese', relative('pt-BR', {}, 1, 'hour'));
  agrees('"yesterday" with numeric auto', relative('en', { numeric: 'auto' }, -1, 'day'));
  agrees('no word for five days', relative('en', { numeric: 'auto' }, 5, 'day'));
});

describe('PluralRules', () => {
  const category = (locale, options, value) => intl =>
    new intl.PluralRules(locale, options).select(value);

  agrees('one in English', category('en', {}, 1));
  agrees('two in English', category('en', {}, 2));
  agrees('22nd in English', category('en', { type: 'ordinal' }, 22));
  agrees('zero in Portuguese is singular', category('pt-BR', {}, 0));
});

describe('ListFormat', () => {
  agrees('three items in English', intl => new intl.ListFormat('en').format(['a', 'b', 'c']));
  agrees('"or" in Portuguese', intl =>
    new intl.ListFormat('pt-BR', { type: 'disjunction' }).format(['a', 'b']),
  );
});

describe('Collator', () => {
  const sorted = (locale, options, words) => intl =>
    [...words].sort(new intl.Collator(locale, options).compare).join();

  agrees('sorts by letters', sorted('pt', {}, ['z', 'a', 'e']));
  agrees('puts an accented letter beside the plain one', sorted('pt', {}, ['z', 'é', 'a']));
  agrees('sorts by numbers', sorted('en', { numeric: true }, ['9', '10', '8']));
});

describe('toLocaleString', () => {
  test('Date: day, month, year and time in Portuguese', () => {
    assert.match(DATE.toLocaleString('pt-BR'), /^26\/12\/2026, \d\d:\d\d:05$/);
  });
  test('Date: a date that is none', () => {
    assert.equal(new Date(NaN).toLocaleString(), 'Invalid Date');
  });
  test('Number: without a locale it is the English of the USA', () => {
    assert.equal((1234.5).toLocaleString(), '1,234.5');
  });
});
