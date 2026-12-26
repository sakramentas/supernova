// SPDX-License-Identifier: MIT
//
// The page's console. Its lines go to the log of the host.
import { native } from '../native.js';

const LONGEST_OBJECT = 400; // characters of JSON

const describeObject = object => {
  try {
    return JSON.stringify(object).slice(0, LONGEST_OBJECT);
  } catch {
    return String(object); // it contains itself, for instance
  }
};

const describe = value => {
  if (typeof value === 'string') return value;
  if (value instanceof Error) return `${value}\n${value.stack || ''}`;
  if (typeof value === 'object' && value) return describeObject(value);
  return String(value);
};

const logAs =
  label =>
  (...values) =>
    native.log(`[page${label}] ${values.map(describe).join(' ')}`);

const log = logAs('');
const logAssertion = logAs(' assert');

/** Logs something that went wrong in the page. */
export const logError = logAs(' error');

export const pageConsole = {
  log,
  info: log,
  debug: log,
  warn: logAs(' warns'),
  error: logError,
  trace: log,
  group: log,
  groupEnd() {},
  table: log,
  time() {},
  timeEnd() {},
  assert: (condition, ...values) => condition || logAssertion(...values),
};
