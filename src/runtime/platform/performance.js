// SPDX-License-Identifier: MIT
//
// The clock of `performance`. Nothing is measured: its lists are empty.
import { timeSinceStart } from './timers.js';

const TIMING_NAMES = [
  'navigationStart',
  'fetchStart',
  'requestStart',
  'responseStart',
  'responseEnd',
  'domLoading',
  'domInteractive',
  'domContentLoadedEventStart',
  'domComplete',
  'loadEventStart',
];

const timeOrigin = Date.now();

export const performance = {
  now: timeSinceStart,
  timeOrigin,
  /** The older way to ask, which some scripts still use: everything happened at once. */
  timing: Object.fromEntries(TIMING_NAMES.map(name => [name, timeOrigin])),
  navigation: { type: 0, redirectCount: 0 },
  mark() {},
  measure() {},
  clearMarks() {},
  clearMeasures() {},
  getEntries: () => [],
  getEntriesByType: () => [],
  getEntriesByName: () => [],
  addEventListener() {},
};
