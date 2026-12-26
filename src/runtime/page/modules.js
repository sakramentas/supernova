// SPDX-License-Identifier: MIT
//
// ES modules. The engine asks for the text of a module in the middle of its work and cannot wait
// for it. So everything that a module imports is brought before it is started. What a page may
// want later, with import(), comes when it is wanted: it can be megabytes that this visit never
// uses.
import { native } from '../native.js';
import { absoluteUrl } from '../net/addresses.js';
import { requestText } from '../net/requests.js';
import { logError } from '../platform/console.js';

/**
 * Modules whose text has come, by address. The text is null once the engine has read it.
 * @type {Map<string, { text: string | null, imports: string[] }>}
 */
const modules = new Map();

/** Texts that are on their way @type {Map<string, Promise<string>>} */
const requests = new Map();

/** The imports of <script type=importmap>. Its scopes and names that end with "/" do not work. */
const importMap = {};

export const readImportMap = document => {
  const script = document.querySelector('script[type=importmap]');
  if (!script) return;
  try {
    const { imports = {} } = JSON.parse(script.textContent);
    for (const [name, url] of Object.entries(imports)) importMap[name] = absoluteUrl(url);
  } catch (error) {
    logError(error);
  }
};

/** Hook resolveModule: the address of what the module `from` calls `name`. */
export const resolveModule = (from, name) => {
  const isAddress = /^[./]/.test(name) || name.includes(':');
  if (!isAddress) return importMap[name] || name;
  // The name of a classic script ("timer", "link") is no address to count from.
  return from.includes(':') ? absoluteUrl(name, from) : absoluteUrl(name);
};

const IMPORT_OR_EXPORT = /(?:import|export)\s*(?:[\w*${}\s,]+from\s*)?["']([^"']+)["']/y;

/**
 * The names that a module imports, in their order. A script can have megabytes, so the regular
 * expression is only tried where one of the two words begins a statement.
 */
const findImports = text => {
  const found = [];
  for (const word of ['import', 'export']) {
    let index = text.indexOf(word);
    for (; index >= 0; index = text.indexOf(word, index + word.length)) {
      if (index > 0 && !';} \n\r\t'.includes(text[index - 1])) continue;
      IMPORT_OR_EXPORT.lastIndex = index;
      const match = IMPORT_OR_EXPORT.exec(text);
      if (match) found.push({ index, name: match[1] });
    }
  }
  return found.sort((first, second) => first.index - second.index).map(({ name }) => name);
};

const requestModule = url => {
  let text = requests.get(url);
  if (!text) {
    text = requestText(url);
    requests.set(url, text);
    text.catch(() => requests.delete(url)); // it may be tried again
  }
  return text;
};

/** For <link rel=modulepreload>: brings the text, but not what it imports. */
export const preloadModule = async url => {
  if (!modules.has(url)) await requestModule(url);
};

/**
 * Brings a module with everything that it imports.
 * @param {string} [text]  The text of a module that stands in the page itself
 */
export const loadModule = async (url, text, visited = new Set()) => {
  if (visited.has(url)) return;
  visited.add(url);
  if (!modules.has(url)) {
    const source = text ?? (await requestModule(url));
    // Another module may have brought it while this one waited.
    if (!modules.has(url)) {
      const imports = findImports(source).map(name => resolveModule(url, name));
      modules.set(url, { text: source, imports });
    }
    requests.delete(url);
  }
  const { imports } = modules.get(url);
  await Promise.all(imports.map(imported => loadModule(imported, undefined, visited)));
};

/** Hook moduleSource. The engine reads a module once; the text is not needed after that. */
export const takeModuleSource = url => {
  const module = modules.get(url);
  if (!module) return null;
  const { text } = module;
  module.text = null;
  return text;
};

/** Hook importModule: a script has called import(). */
export const importModule = async (from, name, token) => {
  const url = resolveModule(from, name);
  try {
    await loadModule(url);
  } catch (error) {
    native.log('[page] import: ' + error);
    token.reject(new TypeError('Failed to fetch dynamically imported module: ' + url));
    return;
  }
  native.finishImport(from, name, token);
};
