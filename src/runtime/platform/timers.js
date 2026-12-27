// SPDX-License-Identifier: MIT
// Deadlines and animation frames have separate queues. A flood of zero-delay timers must not
// prevent a frame, a touch or the video player from getting a turn.
import { native } from '../native.js';
import { runGuarded } from '../dom/events.js';
import { changes } from '../page/changes.js';

const FRAME_MS = 1000 / 60;
const SLICE_MS = 4;
const MAX_TASKS = 64;
const LONGEST_WAIT = 1000;

export const now = () => native.now();
const startedAt = now();
export const timeSinceStart = () => (now() - startedAt) >>> 0;

let lastId = 0;
let nextFrame = 0;
const timers = new Map();
const heap = [];
const frames = new Map();

const earlier = (a, b) => a.due < b.due || (a.due === b.due && a.id < b.id);

const push = task => {
  let i = heap.length;
  while (i) {
    const parent = (i - 1) >> 1;
    if (!earlier(task, heap[parent])) break;
    heap[i] = heap[parent];
    i = parent;
  }
  heap[i] = task;
};

const pop = () => {
  const first = heap[0];
  const end = heap.pop();
  if (heap.length) {
    let i = 0;
    for (;;) {
      let child = i * 2 + 1;
      if (child >= heap.length) break;
      if (child + 1 < heap.length && earlier(heap[child + 1], heap[child])) ++child;
      if (!earlier(heap[child], end)) break;
      heap[i] = heap[child];
      i = child;
    }
    heap[i] = end;
  }
  return first;
};

const addTimer = (callback, delay, args, repeats) => {
  const id = ++lastId;
  const wait = Math.max(repeats ? 4 : 0, +delay || 0);
  const task = { id, due: timeSinceStart() + wait, callback, args, interval: repeats ? wait : 0 };
  timers.set(id, task);
  push(task);
  return id;
};

export const setTimeout = (callback, delay, ...args) => addTimer(callback, delay, args, false);
export const setInterval = (callback, delay, ...args) => addTimer(callback, delay, args, true);
export const runLater = callback => addTimer(callback, 0, [], false);

export const clearAllTimers = () => {
  timers.clear();
  heap.length = 0;
  frames.clear();
};

export const clearTimer = id => {
  const task = timers.get(id);
  if (!task) return;
  timers.delete(id);
  // Release closures immediately. Periodically compact a heap full of cancelled future timers.
  task.callback = task.args = null;
  if (heap.length > timers.size * 2 + 64) {
    heap.length = 0;
    for (const active of timers.values()) push(active);
  }
};

export const requestAnimationFrame = callback => {
  const id = ++lastId;
  frames.set(id, callback);
  return id;
};

export const cancelAnimationFrame = id => frames.delete(id);

const runDueTimers = time => {
  const fence = lastId;
  for (let i = 0; i < MAX_TASKS && heap.length && heap[0].due <= time; ++i) {
    if (heap[0].id > fence || (i && timeSinceStart() - time >= SLICE_MS)) break;
    const task = pop();
    if (!timers.has(task.id)) continue;
    if (task.interval) {
      task.due = Math.max(time + 1, task.due + task.interval);
      push(task);
    } else {
      timers.delete(task.id);
    }
    if (typeof task.callback === 'function') runGuarded(task.callback, ...task.args);
    else native.evalScript(String(task.callback), 'timer', 0);
  }
};

const runFrame = time => {
  // All callbacks in this frame see the same timestamp. New requests belong to the next one.
  const fence = lastId;
  nextFrame = Math.max(nextFrame + FRAME_MS, time + FRAME_MS - 1);
  for (const [id, callback] of frames) {
    if (id > fence) break;
    frames.delete(id);
    runGuarded(callback, time);
  }
};

export const runTimers = ticks => {
  const time = (ticks - startedAt) >>> 0;
  runDueTimers(time);
  if (frames.size && time >= nextFrame) runFrame(time);
  if (changes.dirty) return 0;
  const end = timeSinceStart();
  const due = Math.min(heap[0]?.due ?? Infinity, frames.size ? nextFrame : Infinity);
  return Math.max(0, Math.min(LONGEST_WAIT, Math.ceil(due - end)));
};
