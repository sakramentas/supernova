// SPDX-License-Identifier: MIT
import { EventTarget } from 'linkedom';
import { native } from '../native.js';
import { fireAtObject } from '../dom/events.js';
import { absoluteUrl } from './addresses.js';
import { Blob } from './blob.js';
import { Headers } from './headers.js';
import { encodeRequestBody } from './request-body.js';
import { request } from './requests.js';

const parseJson = text => {
  try {
    return JSON.parse(text);
  } catch {
    return null;
  }
};

/** Always asynchronous, whatever open() is told: the engine cannot wait for an answer. */
export class XMLHttpRequest extends EventTarget {
  _requestHeaders = new Headers();
  /** @type {Headers | null} Null until the answer is there */
  _responseHeaders = null;
  _isAborted = false;

  constructor() {
    super();
    this.readyState = 0;
    this.status = 0;
    this.responseText = '';
    this.response = null;
    this.responseType = '';
    this.upload = {};
  }

  open(method, url) {
    this._method = method.toUpperCase();
    this._url = absoluteUrl(url);
    this._changeState(1);
  }

  setRequestHeader(name, value) {
    this._requestHeaders.append(name, value);
  }

  getResponseHeader(name) {
    return this._responseHeaders ? this._responseHeaders.get(name) : null;
  }

  getAllResponseHeaders() {
    return this._responseHeaders ? this._responseHeaders._toLines() : '';
  }

  overrideMimeType() {}

  abort() {
    this._isAborted = true;
  }

  send(data) {
    const body = encodeRequestBody(data, this._requestHeaders);
    request(this._method, this._url, this._requestHeaders._toLines(), body, false).then(
      answer => {
        if (!this._isAborted) this._finish(answer);
      },
      () => {
        if (!this._isAborted) this._fail();
      },
    );
  }

  _changeState(state) {
    this.readyState = state;
    fireAtObject(this, 'readystatechange');
  }

  _finish({ status, headers, body }) {
    this.status = status;
    this.statusText = '';
    this.responseURL = this._url;
    this._responseHeaders = new Headers(headers);
    this._readBody(body);
    this._changeState(2);
    this._changeState(3);
    this._changeState(4);
    fireAtObject(this, 'load');
    fireAtObject(this, 'loadend');
  }

  _fail() {
    this._changeState(4);
    fireAtObject(this, 'error');
    fireAtObject(this, 'loadend');
  }

  _readBody(body) {
    switch (this.responseType) {
      case '':
      case 'text':
        this.responseText = native.decodeUtf8(body);
        this.response = this.responseText;
        break;
      case 'json':
        this.responseText = native.decodeUtf8(body);
        this.response = parseJson(this.responseText);
        break;
      case 'arraybuffer':
        this.response = body;
        break;
      case 'blob':
        this.response = new Blob([body]);
        break;
    }
  }
}
