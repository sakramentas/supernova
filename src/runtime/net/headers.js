// SPDX-License-Identifier: MIT

/** The lines of an answer, "name: value", as pairs. */
const parseLines = lines => {
  const pairs = [];
  for (const line of lines.split('\n')) {
    const colon = line.indexOf(':');
    if (colon > 0) pairs.push([line.slice(0, colon), line.slice(colon + 1).trim()]);
  }
  return pairs;
};

const pairsOf = init => {
  if (!init) return [];
  if (typeof init === 'string') return parseLines(init);
  return init[Symbol.iterator] ? init : Object.entries(init);
};

export class Headers {
  /** Names in small letters → values */
  _values = new Map();

  /** init: as in the standard, or the lines of an answer as one text. */
  constructor(init) {
    for (const [name, value] of pairsOf(init)) this.append(name, value);
  }

  append(name, value) {
    const key = name.toLowerCase();
    const earlier = this._values.get(key);
    this._values.set(key, earlier === undefined ? String(value) : `${earlier}, ${value}`);
  }

  set(name, value) {
    this._values.set(name.toLowerCase(), String(value));
  }

  get(name) {
    return this._values.get(name.toLowerCase()) ?? null;
  }

  has(name) {
    return this._values.has(name.toLowerCase());
  }

  delete(name) {
    this._values.delete(name.toLowerCase());
  }

  forEach(callback) {
    this._values.forEach((value, name) => callback(value, name, this));
  }

  entries() {
    return this._values.entries();
  }

  keys() {
    return this._values.keys();
  }

  values() {
    return this._values.values();
  }

  [Symbol.iterator]() {
    return this._values.entries();
  }

  /** The form in which the engine sends them. Not part of the standard. */
  _toLines() {
    return [...this._values].map(([name, value]) => `${name}: ${value}\r\n`).join('');
  }
}
