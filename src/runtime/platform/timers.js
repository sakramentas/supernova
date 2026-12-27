// SPDX-License-Identifier: MIT
//
// setTimeout, setInterval and requestAnimationFrame. The engine calls runTimers all the time and
// is told when the next call is due.
import { native } from '../native.js';
import { runGuarded } from '../dom/events.js';
import { changes } from '../page/changes.js';

const SHORTEST_INTERVAL = 4; // ms, as in the HTML standard
const FRAME_TIME = 16; // ms
const LONGEST_WAIT = 1000; // ms

export const now = () => native.now();

const startedAt = now();

/** performance.now(): milliseconds since the page began */
export const timeSinceStart = () => now() - startedAt;

/** @type {Map<number, {due: number, callback: Function | string, args: any[], interval: number}>} */
const timers = new Map();
let lastId = 0; // of timers and animation frames
let frameRequests = [];
let lastFrameAt = 0;

const addTimer = (callback, delay, args, repeats) => {
  const id = ++lastId;
  const wait = Math.max(repeats ? SHORTEST_INTERVAL : 0, +delay || 0);
  timers.set(id, { due: now() + wait, callback, args, interval: repeats ? wait : 0 });
  return id;
};

export const setTimeout = (callback, delay, ...args) => addTimer(callback, delay, args, false);

export const setInterval = (callback, delay, ...args) => addTimer(callback, delay, args, true);

/** For a page whose scripts are stopped */
export const clearAllTimers = () => {
  timers.clear();
  frameRequests = [];
};

export const clearTimer = id => {
  timers.delete(id);
};

/** Runs `callback` soon, but not within the present call. */
export const runLater = callback => addTimer(callback, 0, [], false);

export const requestAnimationFrame = callback => {
  const id = ++lastId;
  frameRequests.push({ id, callback });
  return id;
};

export const cancelAnimationFrame = id => {
  for (const request of frameRequests) if (request.id === id) request.callback = null;
};

const runDueTimers = time => {
  // A copy: the callbacks add and remove timers.
  for (const [id, timer] of [...timers]) {
    if (timer.due > time || !timers.has(id)) continue;
    if (timer.interval) timer.due = Math.max(time, timer.due + timer.interval);
    else timers.delete(id);

    if (typeof timer.callback === 'function') runGuarded(timer.callback, ...timer.args);
    else native.evalScript(String(timer.callback), 'timer', 0);
  }
};

const runAnimationFrame = time => {
  lastFrameAt = time;
  const requests = frameRequests;
  frameRequests = [];
  for (const { callback } of requests) if (callback) runGuarded(callback, time - startedAt);
};

/** Hook runTimers */
export const runTimers = time => {
  runDueTimers(time);
  if (frameRequests.length && time - lastFrameAt >= FRAME_TIME - 1) runAnimationFrame(time);

  if (changes.dirty) return 0;
  let wait = LONGEST_WAIT;
  if (frameRequests.length) wait = Math.max(1, lastFrameAt + FRAME_TIME - time);
  for (const timer of timers.values()) wait = Math.min(wait, timer.due - time);
  return Math.max(0, wait) | 0;
};
