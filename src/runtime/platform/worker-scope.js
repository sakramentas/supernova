// SPDX-License-Identifier: MIT
//
// What a worker finds around itself. This file is not a part of the runtime: build.mjs hands its
// text to platform/worker.js, and it runs inside the worker's own QuickJS runtime before the script
// of the page. It can use nothing of the page. All that goes out is the answer to a turn, a plain
// object that the engine copies.
//
// QuickJS itself brings performance, queueMicrotask, atob and btoa.

/* global copyMessage */

/** Returns the function that runs a turn. */
globalThis.prepareWorker = (location, navigator) => {
  const MAX_MESSAGES = 64;
  const MAX_TIMERS = 1000;

  const snapshot = copyMessage;
  delete globalThis.copyMessage;
  delete globalThis.prepareWorker;

  const newAnswer = () => ({ messages: [], logs: [], errors: [], isClosed: false, wait: null });
  let answer = newAnswer();

  const define = (name, value) =>
    Object.defineProperty(globalThis, name, {
      value,
      writable: true,
      configurable: true,
      enumerable: false,
    });

  const reportError = error => answer.errors.push(String(error?.message ?? error));

  // ---- events ----

  const listeners = new Map();
  define('onmessage', null);
  define('addEventListener', (type, listener) => {
    if (!listeners.has(type)) listeners.set(type, new Set());
    if (listener) listeners.get(type).add(listener);
  });
  define('removeEventListener', (type, listener) => listeners.get(type)?.delete(listener));

  const receive = data => {
    const event = {
      type: 'message',
      data,
      origin: '',
      ports: [],
      target: globalThis,
      currentTarget: globalThis,
      preventDefault() {},
      stopPropagation() {},
      stopImmediatePropagation() {},
    };
    for (const listener of [globalThis.onmessage, ...(listeners.get('message') ?? [])]) {
      try {
        if (typeof listener === 'function') listener.call(globalThis, event);
        else listener?.handleEvent?.(event);
      } catch (error) {
        reportError(error);
      }
    }
  };

  const toTransferList = transfer => {
    const list = Array.from(transfer?.transfer ?? transfer ?? []);
    const isValid =
      list.length <= 64 &&
      new Set(list).size === list.length &&
      list.every(value => value instanceof ArrayBuffer);
    if (!isValid) throw new TypeError('Expected unique ArrayBuffers');
    return list;
  };

  define('postMessage', (data, transfer) => {
    if (answer.messages.length >= MAX_MESSAGES) throw new RangeError('Too many messages');
    answer.messages.push(snapshot(data, toTransferList(transfer)));
  });
  define('structuredClone', (data, options) => snapshot(data, toTransferList(options)));
  define('close', () => {
    answer.isClosed = true;
  });

  // ---- timers ----

  const timers = new Map();
  let lastTimer = 0;
  const addTimer = (callback, delay, args, repeats) => {
    if (timers.size >= MAX_TIMERS) throw new RangeError('Too many timers');
    const wait = Math.max(repeats ? 4 : 0, +delay || 0);
    timers.set(++lastTimer, { callback, args, due: Date.now() + wait, wait, repeats });
    return lastTimer;
  };
  const clearTimer = id => timers.delete(id);
  define('setTimeout', (callback, delay, ...args) => addTimer(callback, delay, args, false));
  define('setInterval', (callback, delay, ...args) => addTimer(callback, delay, args, true));
  define('clearTimeout', clearTimer);
  define('clearInterval', clearTimer);

  const runDueTimers = () => {
    const now = Date.now();
    const due = [...timers].filter(([, timer]) => timer.due <= now);
    due.sort(
      ([firstId, first], [secondId, second]) => first.due - second.due || firstId - secondId,
    );
    for (const [id, timer] of due) {
      if (!timers.has(id)) continue; // another one has cleared it
      if (timer.repeats) timer.due = now + timer.wait;
      else timers.delete(id);
      try {
        if (typeof timer.callback === 'function') timer.callback(...timer.args);
      } catch (error) {
        reportError(error);
      }
    }
  };

  /** In how many milliseconds the next timer is due; null if there is none */
  const timeToNextTimer = () => {
    if (!timers.size) return null;
    return Math.max(0, Math.min(...[...timers.values()].map(timer => timer.due)) - Date.now());
  };

  // ---- text ----

  const CHUNK = 4096;
  const toBytes = data => {
    if (!data) return new Uint8Array(0);
    if (data instanceof ArrayBuffer) return new Uint8Array(data);
    return new Uint8Array(data.buffer, data.byteOffset, data.byteLength);
  };
  define(
    'TextEncoder',
    class TextEncoder {
      encoding = 'utf-8';
      encode(text = '') {
        const binary = unescape(encodeURIComponent(String(text).toWellFormed()));
        return Uint8Array.from(binary, character => character.charCodeAt(0));
      }
    },
  );
  define(
    'TextDecoder',
    class TextDecoder {
      encoding = 'utf-8';
      decode(data) {
        const bytes = toBytes(data);
        let binary = '';
        for (let i = 0; i < bytes.length; i += CHUNK) {
          binary += String.fromCharCode(...bytes.subarray(i, i + CHUNK));
        }
        try {
          return decodeURIComponent(escape(binary)).replace(/^\ufeff/, '');
        } catch {
          return binary; // it is not UTF-8
        }
      }
    },
  );

  // ---- the rest ----

  const describe = value => {
    if (typeof value === 'object' && value && !(value instanceof Error)) {
      try {
        return JSON.stringify(value).slice(0, 400);
      } catch {
        return String(value);
      }
    }
    return String(value);
  };
  const log = (...values) => {
    if (answer.logs.length < MAX_MESSAGES) {
      answer.logs.push(values.map(describe).join(' ').slice(0, 1000));
    }
  };
  const nothing = () => {};
  define('console', {
    log,
    info: log,
    debug: log,
    warn: log,
    error: log,
    trace: log,
    table: log,
    group: log,
    groupEnd: nothing,
    time: nothing,
    timeEnd: nothing,
    assert: (condition, ...values) => condition || log('assert', ...values),
  });

  // Not by the names of classes: the build shortens those.
  for (const name of ['WorkerGlobalScope', 'DedicatedWorkerGlobalScope']) {
    define(
      name,
      class {
        static [Symbol.hasInstance](object) {
          return object === globalThis;
        }
      },
    );
  }
  define('self', globalThis);
  define('name', '');
  define('location', { ...location, toString: () => location.href });
  define('navigator', navigator);
  // Many scripts find out by this name that they are in a worker.
  define('importScripts', () => {
    throw new Error('importScripts is not supported');
  });

  /**
   * One turn. input: { data } for a message, {} to look at the timers, undefined to take the
   * answer. error: what the script of the page has thrown while it was loaded.
   */
  return (input, error) => {
    if (error !== undefined) {
      reportError(error);
    } else if (input !== undefined) {
      if ('data' in input) receive(input.data);
      runDueTimers();
    } else {
      const result = { ...answer, wait: timeToNextTimer() };
      answer = newAnswer();
      return result;
    }
  };
};
