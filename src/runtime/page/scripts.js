// SPDX-License-Identifier: MIT
//
// The <script> elements of the page: those that are there from the beginning and those that
// scripts add later.
import { native } from '../native.js';
import { fire } from '../dom/events.js';
import { absoluteUrl } from '../net/addresses.js';
import { requestResource } from '../net/requests.js';
import { runLater } from '../platform/timers.js';
import { loadModule, takeModuleSource } from './modules.js';
import { page } from './state.js';

/** Scripts that have been started or are waiting for it @type {WeakSet<Element>} */
const startedScripts = new WeakSet();

let inlineScripts = 0;

/** @type {Element | null} */
let runningScript = null;

/**
 * Scripts that came into the document while its own scripts were still being run. They wait until
 * those are done. Null after that.
 * @type {Element[] | null}
 */
let addedEarly = [];

/** document.currentScript */
export const currentScript = () => runningScript;

const isModule = script => script.getAttribute('type') === 'module';

/** Not a block of data, and not a script for browsers without modules. */
const isExecutable = script => {
  if (script.hasAttribute('nomodule')) return false;
  const type = (script.getAttribute('type') || '').toLowerCase();
  return !type || type === 'module' || /javascript|ecmascript/.test(type);
};

/** Brings the text of a script. Returns a function that runs it. */
const prepareScript = async script => {
  const source = script.getAttribute('src');
  const url = source ? absoluteUrl(source) : `${page.url}#script${++inlineScripts}`;

  if (isModule(script)) {
    await loadModule(url, source ? undefined : script.textContent);
    return () => {
      const text = takeModuleSource(url);
      if (text !== null) native.evalScript(text, url, 1); // else it has run already
    };
  }
  if (!source) {
    const text = script.textContent;
    return () => native.evalScript(text, url, 0);
  }
  const bytes = await requestResource(url);
  return () => native.evalScript(native.decodeUtf8(bytes), url, 0);
};

const runAsCurrent = (script, run) => {
  if (page.scriptsAreStopped) return;
  runningScript = script;
  try {
    run();
  } finally {
    runningScript = null;
  }
};

/** Runs a script that another one has put into the document. */
export const runAddedScript = async script => {
  if (startedScripts.has(script) || !isExecutable(script)) return;
  if (addedEarly) {
    addedEarly.push(script);
    return;
  }
  startedScripts.add(script);
  try {
    runAsCurrent(script, await prepareScript(script));
    fire(script, 'load', {}, false);
  } catch (error) {
    native.log('[page] script: ' + error);
    fire(script, 'error', {}, false);
  }
};

/** Modules and scripts with `defer` run after the others. */
const isDeferred = script =>
  isModule(script) || (script.hasAttribute('src') && script.hasAttribute('defer'));

/**
 * Asks for all scripts of the document at once. Returns a function that runs them, one after the
 * other in the order that the standard wants.
 */
export const requestDocumentScripts = document => {
  const scripts = [...document.querySelectorAll('script')].filter(isExecutable);
  const prepared = new Map();
  for (const script of scripts) {
    startedScripts.add(script);
    const logFailure = error => () => native.log('[page] script: ' + error);
    prepared.set(script, prepareScript(script).catch(logFailure));
  }
  const inOrder = [...scripts.filter(script => !isDeferred(script)), ...scripts.filter(isDeferred)];

  return async () => {
    for (const script of inOrder) {
      runAsCurrent(script, await prepared.get(script));
      // Whatever the script has promised is done before the next one runs.
      await new Promise(runLater);
    }
    const waiting = addedEarly;
    addedEarly = null;
    waiting.forEach(runAddedScript);
  };
};
