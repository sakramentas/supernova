// SPDX-License-Identifier: MIT
//
// Runs the runtime (build/runtime.js, `make stage`) in Node.js, with functions in the place of the
// engine's. That is quick and shows what the runtime tells the engine, but nothing is laid out:
// every element has no size.
import { readFileSync } from 'node:fs';
import { resolve } from 'node:path';
import { setImmediate as nextTurn } from 'node:timers/promises';
import vm from 'node:vm';

const build = resolve(import.meta.dirname, '../../../build');
const runtime = new vm.Script(readFileSync(resolve(build, 'runtime.js'), 'utf8'));
const entities = readFileSync(resolve(build, 'entities.bin'));

const toArrayBuffer = bytes =>
  bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + bytes.byteLength);
const encodeUtf8 = text => toArrayBuffer(Buffer.from(text));
const decodeUtf8 = bytes => Buffer.from(bytes).toString();

/**
 * Starts the runtime for a page.
 * @param {string} url
 * @param {string} html
 * @param {Record<string, string>} [files]  The files in the data folder. Written ones are added.
 * @param {boolean} [isStandIn]  One of our own pages at the address of something else
 * @returns A page with
 *   hooks: what the engine calls; window: the global object of the page;
 *   log: what the page has written with console.log; files: see above;
 *   calls: [name, ...arguments] of what the runtime has asked the engine for;
 *   advance(ms): lets time pass, with all that happens in it;
 *   answer(url, text): the network brings this for every request of the address so far
 */
export const startRuntime = async (url, html, files = {}, isStandIn = false) => {
  const calls = [];
  const log = [];
  const sheets = [];
  const record =
    name =>
    (...args) => {
      calls.push([name, ...args]);
    };
  let clock = 1000;

  const native = {
    ...Object.fromEntries(
      [
        'setDocument',
        'showStyleSheets',
        'dropStyleSheet',
        'setAddress',
        'setImage',
        'scrollTo',
        'fetch',
        'navigate',
        'showKeyboard',
        'showList',
        'media',
        'finishImport',
      ].map(name => [name, record(name)]),
    ),
    lowerCss: css => css,
    addStyleSheet: css => sheets.push(css),
    userAgent: () => 'Mozilla/5.0 (Windows CE 7; ARM; Mobile) Supernova/0.0.0',
    elementBox: () => null,
    viewport: () => [748, 800, 0, 800],
    readFile(name) {
      if (name === 'entities.bin') return toArrayBuffer(entities);
      return Object.hasOwn(files, name) ? encodeUtf8(files[name]) : null;
    },
    writeFile(name, text) {
      files[name] = text;
      return true;
    },
    cookies: () => '',
    goBack: () => false,
    siteApps: () => '{"apps":[]}',
    siteApp: () => 1,
    evalScript(code, name) {
      try {
        vm.runInContext(code, context, { filename: name });
        return true;
      } catch (error) {
        log.push(String(error));
        return false;
      }
    },
    firstError: () => '',
    log(line) {
      log.push(line.replace(/^\[page\] /, ''));
    },
    now: () => clock,
    fillRandom() {},
    decodeUtf8,
    encodeUtf8,
  };

  const context = vm.createContext({ __native: native, atob, btoa }); // QuickJS has these two
  runtime.runInContext(context);
  const hooks = context.__hooks;
  delete context.__native; // as the engine does it
  delete context.__hooks;

  const advance = async ms => {
    const end = clock + ms;
    do {
      await nextTurn(); // for the promises
      clock = Math.min(end, clock + Math.max(1, hooks.runTimers(clock)));
      hooks.renderDocument();
    } while (clock < end);
    await nextTurn();
  };
  const answer = (address, text) => {
    const bytes = Buffer.from(text);
    const buffer = vm.runInContext(`new ArrayBuffer(${bytes.length})`, context); // the page's own kind
    new Uint8Array(buffer).set(bytes);
    for (const [name, id, , requested] of calls) {
      if (name === 'fetch' && requested === address) hooks.fetchDone(id, 200, '', buffer);
    }
  };
  hooks.startPage(url, html, isStandIn);
  await advance(50);
  return { hooks, window: context, log, files, calls, advance, answer };
};
