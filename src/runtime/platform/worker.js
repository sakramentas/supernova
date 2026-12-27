// SPDX-License-Identifier: MIT
// Classic workers backed by independent QuickJS runtimes. A turn runs when the page timer
// queue yields. No script runs in the page's realm and no reference crosses between heaps.
import { EventTarget } from 'linkedom';
import { fireAtObject } from '../dom/events.js';
import { native } from '../native.js';
import { page } from '../page/state.js';
import { URL } from '../net/url.js';
import { request } from '../net/requests.js';
import { objectFor } from '../net/object-urls.js';
import { createDomException } from './dom-exception.js';
import { navigator } from './navigator.js';
import { clearTimer, runLater, setTimeout } from './timers.js';
import workerScope from './worker-scope.js?text';

const PARTS_OF_LOCATION = [
  'href',
  'origin',
  'protocol',
  'host',
  'hostname',
  'port',
  'pathname',
  'search',
  'hash',
];

let lastId = 0;
const states = new WeakMap();

/** The script that runs before that of the page. Its value is the function for turns. */
const bootstrapFor = url => {
  const location = Object.fromEntries(PARTS_OF_LOCATION.map(part => [part, url[part]]));
  const { userAgent, platform, language, languages, onLine, hardwareConcurrency } = navigator;
  const forWorker = { userAgent, platform, language, languages, onLine, hardwareConcurrency };
  return `${workerScope};prepareWorker(${JSON.stringify(location)},${JSON.stringify(forWorker)})`;
};

/** One turn of a worker: it starts, receives a message, or looks at its timers. */
const step = (worker, state) => {
  if (!states.has(worker)) return;
  clearTimer(state.timer);
  const isFirst = state.source !== null;
  const input = isFirst ? state.source : (state.queue.shift() ?? {});
  state.source = null;
  const bootstrap = isFirst ? bootstrapFor(state.url) : null;
  const answer = native.workerTurn(state.id, input, bootstrap);
  if (answer === null) {
    worker.terminate();
    fireAtObject(worker, 'error', { message: 'Worker failed or reached its resource limit' });
    return;
  }
  for (const line of answer.logs) native.log('[page worker] ' + line);
  for (const message of answer.errors) {
    native.log('[page worker error] ' + message);
    fireAtObject(worker, 'error', { message });
  }
  for (const data of answer.messages) {
    if (!states.has(worker)) return;
    fireAtObject(worker, 'message', { data });
  }
  if (answer.isClosed) worker.terminate();
  if (!states.has(worker)) return;
  state.scheduled = false;
  if (state.queue.length) schedule(worker, state);
  else if (answer.wait !== null) {
    state.timer = setTimeout(() => schedule(worker, state), answer.wait);
  }
};

const schedule = (worker, state) => {
  if (state.scheduled) return;
  state.scheduled = true;
  runLater(() => step(worker, state));
};

// Fetch on the page's existing request path. The isolated worker itself has no network APIs.
const load = async (worker, state, url) => {
  try {
    const { status, headers, body } = await request('GET', url, '', null, true);
    if (!states.has(worker)) return;
    if (
      status < 200 ||
      status >= 300 ||
      !body ||
      body.byteLength > 1024 * 1024 ||
      !/^content-type:\s*(?:text|application)\/(?:x-)?(?:java|ecma)script(?:;|\s|$)/im.test(headers)
    )
      throw new TypeError('Invalid worker response');
    state.source = native.decodeUtf8(body);
    state.scheduled = false;
    schedule(worker, state);
  } catch {
    if (!states.has(worker)) return;
    worker.terminate();
    fireAtObject(worker, 'error', { message: 'Could not load worker script' });
  }
};

export class Worker extends EventTarget {
  constructor(url, options = {}) {
    super();
    if (options.type && options.type !== 'classic')
      throw createDomException('NotSupportedError', 'Module workers are unsupported');
    const blob = objectFor(url);
    const target = new URL(url, page.baseHref || page.url);
    if (
      !blob &&
      (!/^https?:$/.test(target.protocol) ||
        target.origin !== new URL(page.url).origin ||
        target.username ||
        target.password ||
        /[\\\r\n\0]/.test(String(url)))
    )
      throw createDomException('SecurityError', 'The worker must belong to this page');
    if (blob && blob.size > 1024 * 1024)
      throw createDomException('QuotaExceededError', 'Worker script is too large');
    const state = {
      id: ++lastId,
      source: blob ? native.decodeUtf8(blob._bytes) : null,
      queue: [],
      scheduled: !blob,
      timer: 0,
      url: target,
    };
    states.set(this, state);
    if (blob) schedule(this, state);
    else load(this, state, target.href);
  }

  postMessage(data, transfer) {
    const state = states.get(this);
    if (!state) return;
    const list = Array.from(transfer?.transfer ?? transfer ?? []);
    if (
      list.length > 64 ||
      new Set(list).size !== list.length ||
      list.some(value => !(value instanceof ArrayBuffer))
    )
      throw createDomException('DataCloneError', 'Expected unique ArrayBuffers');
    if (state.queue.length >= 64)
      throw createDomException('QuotaExceededError', 'Worker message limit');
    try {
      state.queue.push(native.copyMessage({ data }, list));
    } catch {
      throw createDomException('DataCloneError', 'Cannot clone worker message');
    }
    schedule(this, state);
  }

  terminate() {
    const state = states.get(this);
    if (state) {
      states.delete(this);
      clearTimer(state.timer);
      native.workerTurn(state.id, null, null);
    }
  }
}
