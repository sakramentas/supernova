// SPDX-License-Identifier: MIT
import { formEntries } from '../dom/forms.js';
import { now } from '../platform/timers.js';
import { Blob } from './blob.js';
import { URLSearchParams } from './url.js';

const entriesOf = (source, submitter) => {
  if (!source) return [];
  return source instanceof URLSearchParams ? source : formEntries(source, submitter);
};

export class FormData {
  /** @type {[string, string | Blob][]} */
  _entries = [];

  /** source: a <form>, or a query (for Response.formData) */
  constructor(source, submitter) {
    for (const [name, value] of entriesOf(source, submitter)) this.append(name, value);
  }

  append(name, value, fileName) {
    if (value instanceof Blob) {
      const file = Object.assign(value, { name: fileName || value.name || 'blob' });
      this._entries.push([String(name), file]);
    } else {
      this._entries.push([String(name), String(value)]);
    }
  }

  /** The new entry takes the place of the first one with this name. */
  set(name, value, fileName) {
    const index = this._entries.findIndex(([key]) => key === name);
    this.delete(name);
    this.append(name, value, fileName);
    if (index >= 0) this._entries.splice(index, 0, this._entries.pop());
  }

  get(name) {
    return this._entries.find(([key]) => key === name)?.[1] ?? null;
  }

  getAll(name) {
    return this._entries.filter(([key]) => key === name).map(([, value]) => value);
  }

  has(name) {
    return this._entries.some(([key]) => key === name);
  }

  delete(name) {
    this._entries = this._entries.filter(([key]) => key !== name);
  }

  forEach(callback) {
    for (const [name, value] of this._entries) callback(value, name, this);
  }

  entries() {
    return this._entries.map(entry => [...entry])[Symbol.iterator]();
  }

  keys() {
    return this._entries.map(([name]) => name)[Symbol.iterator]();
  }

  values() {
    return this._entries.map(([, value]) => value)[Symbol.iterator]();
  }

  [Symbol.iterator]() {
    return this.entries();
  }
}

const escapeName = name => String(name).replace(/"/g, '%22').replace(/\r?\n/g, '%0A');

let lastBoundary = 0;

/** @returns {Blob} The form as multipart/form-data, with its type */
export const encodeMultipart = formData => {
  const boundary = `----supernova${++lastBoundary}-${now()}`;
  const parts = [];
  for (const [name, value] of formData) {
    parts.push(`--${boundary}\r\nContent-Disposition: form-data; name="${escapeName(name)}"`);
    if (value instanceof Blob) {
      const type = value.type || 'application/octet-stream';
      parts.push(`; filename="${escapeName(value.name)}"\r\nContent-Type: ${type}`);
    }
    parts.push('\r\n\r\n', value, '\r\n');
  }
  parts.push(`--${boundary}--\r\n`);
  return new Blob(parts, { type: 'multipart/form-data; boundary=' + boundary });
};
