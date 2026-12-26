// SPDX-License-Identifier: MIT
//
// localStorage and sessionStorage. localStorage is a JSON file per host in the app's data folder.
import { native } from '../native.js';
import { isBuiltInUrl } from '../net/addresses.js';
import { URL } from '../net/url.js';
import { page } from '../page/state.js';
import { setTimeout } from './timers.js';

/** Our own pages share this one. The start page keeps the list of saved sites in it. */
const BUILT_IN_PAGES_FILE = 'storage.json';

const SAVE_DELAY = 500; // ms: a page often writes many items at once

/**
 * Writes what localStorage has not written yet. Null if there is nothing.
 * @type {(() => void) | null}
 */
let pendingSave = null;

/** A page that is left does not live long enough for the delay: a login stores and moves on. */
export const saveStorageNow = () => {
  const save = pendingSave;
  pendingSave = null;
  save?.();
};

const readItems = file => {
  try {
    return JSON.parse(native.decodeUtf8(native.readFile(file)));
  } catch {
    return {}; // nothing has been stored yet
  }
};

/** An item that a built-in page has put into its localStorage, or null. Any page may ask. */
export const readBuiltInItem = key => {
  const items = readItems(BUILT_IN_PAGES_FILE);
  return Object.hasOwn(items, key) ? items[key] : null;
};

class Storage {
  #items;
  #file;

  /** file: null for a storage that ends with the page */
  constructor(file) {
    this.#file = file;
    this.#items = file ? readItems(file) : {};
  }

  #saveSoon() {
    if (!this.#file || pendingSave) return;
    pendingSave = () => native.writeFile(this.#file, JSON.stringify(this.#items));
    setTimeout(saveStorageNow, SAVE_DELAY);
  }

  getItem(key) {
    return Object.hasOwn(this.#items, key) ? this.#items[key] : null;
  }

  setItem(key, value) {
    this.#items[key] = String(value);
    this.#saveSoon();
  }

  removeItem(key) {
    delete this.#items[key];
    this.#saveSoon();
  }

  clear() {
    this.#items = {};
    this.#saveSoon();
  }

  key(index) {
    return Object.keys(this.#items)[index] ?? null;
  }

  get length() {
    return Object.keys(this.#items).length;
  }
}

/** Lets a page write `localStorage.name` in place of `localStorage.getItem('name')`. */
const itemsAsProperties = {
  get(storage, key) {
    if (!(key in storage)) return storage.getItem(key) ?? undefined;
    const member = storage[key];
    return typeof member === 'function' ? member.bind(storage) : member;
  },
  set(storage, key, value) {
    if (key in storage) storage[key] = value;
    else storage.setItem(key, value);
    return true;
  },
  deleteProperty(storage, key) {
    storage.removeItem(key);
    return true;
  },
};

const createStorage = file => new Proxy(new Storage(file), itemsAsProperties);

const fileOfHost = url => `storage-${new URL(url).host.replace(/[^\w.-]/g, '_')}.json`;

export const createLocalStorage = () =>
  createStorage(isBuiltInUrl(page.url) ? BUILT_IN_PAGES_FILE : fileOfHost(page.url));

export const createSessionStorage = () => createStorage(null);
