// SPDX-License-Identifier: MIT
//
// URL and URLSearchParams, as much of them as pages use. What is left out: the host name is taken
// as it is (no punycode, no check), and the only characters that are escaped in paths and queries
// are spaces.
//
// Here and in the other classes that pages see, internal members begin with an underscore. Private
// ones (#name) would fail behind a Proxy, and Vue wraps the objects of an app in proxies.

const decodeQueryText = text => {
  try {
    return decodeURIComponent(text.replace(/\+/g, ' '));
  } catch {
    return text; // a lone % sign, for instance
  }
};

const percentEscape = character => '%' + character.charCodeAt(0).toString(16).toUpperCase();

const encodeQueryText = text =>
  encodeURIComponent(text)
    .replace(/%20/g, '+')
    .replace(/[!'()~]/g, percentEscape);

/** @returns {[string, string][]} */
const parseQuery = query => {
  const pairs = [];
  for (const part of query.replace(/^\?/, '').split('&')) {
    if (!part) continue;
    const equals = part.indexOf('=');
    if (equals < 0) pairs.push([decodeQueryText(part), '']);
    else
      pairs.push([decodeQueryText(part.slice(0, equals)), decodeQueryText(part.slice(equals + 1))]);
  }
  return pairs;
};

export class URLSearchParams {
  /** @type {[string, string][]} */
  _pairs = [];
  /** Called after a change: a URL takes over its new query. */
  _onChange;

  constructor(init = '', onChange = undefined) {
    this._onChange = onChange;
    if (typeof init === 'string') {
      this._pairs = parseQuery(init);
      return;
    }
    const pairs = init[Symbol.iterator] ? init : Object.entries(init);
    for (const [name, value] of pairs) this._pairs.push([String(name), String(value)]);
  }

  get(name) {
    const pair = this._pairs.find(([key]) => key === name);
    return pair ? pair[1] : null;
  }

  getAll(name) {
    return this._pairs.filter(([key]) => key === name).map(([, value]) => value);
  }

  has(name) {
    return this._pairs.some(([key]) => key === name);
  }

  /** Changes the first pair with this name and removes the others. */
  set(name, value) {
    const first = this._pairs.findIndex(([key]) => key === name);
    if (first < 0) {
      this._pairs.push([name, String(value)]);
    } else {
      this._pairs[first][1] = String(value);
      this._pairs = this._pairs.filter(([key], index) => index <= first || key !== name);
    }
    this._onChange?.();
  }

  append(name, value) {
    this._pairs.push([String(name), String(value)]);
    this._onChange?.();
  }

  delete(name) {
    this._pairs = this._pairs.filter(([key]) => key !== name);
    this._onChange?.();
  }

  sort() {
    this._pairs.sort(([first], [second]) => (first < second ? -1 : 1));
    this._onChange?.();
  }

  forEach(callback) {
    for (const [name, value] of this._pairs) callback(value, name, this);
  }

  keys() {
    return this._pairs.map(([name]) => name)[Symbol.iterator]();
  }

  values() {
    return this._pairs.map(([, value]) => value)[Symbol.iterator]();
  }

  entries() {
    return this._pairs.map(pair => [...pair])[Symbol.iterator]();
  }

  [Symbol.iterator]() {
    return this.entries();
  }

  get size() {
    return this._pairs.length;
  }

  toString() {
    return this._pairs
      .map(([name, value]) => `${encodeQueryText(name)}=${encodeQueryText(value)}`)
      .join('&');
  }
}

const DEFAULT_PORTS = { 'http:': '80', 'https:': '443', 'ws:': '80', 'wss:': '443' };

/** protocol, authority (undefined without "//"), path, query, hash */
const URL_PARTS = /^([a-zA-Z][a-zA-Z0-9+.-]*:)?(?:\/\/([^/?#]*))?([^?#]*)(\?[^#]*)?(#.*)?$/s;

/** Host (an IPv6 address stands in brackets) and port */
const HOST_AND_PORT = /^(\[.*\]|[^:]*)(?::(\d*))?$/;

/** Takes "." and ".." out of a path. */
const normalizePath = path => {
  const segments = [];
  for (const segment of path.split('/').slice(1)) {
    if (segment === '..') segments.pop();
    else if (segment !== '.') segments.push(segment);
  }
  if (/\/\.{1,2}$/.test(path)) segments.push('');
  return '/' + segments.join('/');
};

const escapeSpaces = text => text.replace(/ /g, '%20');

const withPrefix = (text, prefix) => {
  if (text === '' || text === prefix) return '';
  return text.startsWith(prefix) ? text : prefix + text;
};

/** user:password@ or nothing */
const credentialsOf = ({ username, password }) => {
  if (!username) return '';
  return username + (password ? ':' + password : '') + '@';
};

/** Fills in what a relative address leaves out: [protocol, authority, path, query]. */
const resolveAgainst = (base, authority, path, query) => {
  if (authority !== undefined) return [base.protocol, authority, path, query];
  const sameAuthority = credentialsOf(base) + base.host;
  if (!path) return [base.protocol, sameAuthority, base.pathname, query || base.search];
  if (path[0] === '/') return [base.protocol, sameAuthority, path, query];
  const folder = base.pathname.replace(/[^/]*$/, '');
  return [base.protocol, sameAuthority, folder + path, query];
};

export class URL {
  _search = '';
  _hash = '';
  /** @type {URLSearchParams | null} Made when a page asks for it */
  _searchParams = null;
  /** For an address without "//", such as mailto: and data:, which is only a scheme and a text */
  _isOpaque = false;

  constructor(url, base) {
    let [, protocol, authority, path, query = '', hash = ''] = URL_PARTS.exec(String(url).trim());
    if (!protocol) {
      if (base === undefined) throw new TypeError('Invalid URL: ' + url);
      [protocol, authority, path, query] = resolveAgainst(new URL(base), authority, path, query);
    }
    this.protocol = protocol.toLowerCase();
    this._isOpaque = authority === undefined;
    this._readAuthority(authority || '');
    this.pathname = this._isOpaque ? path : escapeSpaces(normalizePath(path || '/'));
    this._search = query === '?' ? '' : escapeSpaces(query);
    this.hash = hash;
  }

  _readAuthority(authority) {
    const at = authority.lastIndexOf('@');
    const [username = '', password = ''] = at < 0 ? [] : authority.slice(0, at).split(':');
    const [, hostname = '', port = ''] = HOST_AND_PORT.exec(authority.slice(at + 1)) || [];
    this.username = username;
    this.password = password;
    this.hostname = hostname.toLowerCase();
    this.port = port === DEFAULT_PORTS[this.protocol] ? '' : port;
  }

  get host() {
    return this.hostname + (this.port ? ':' + this.port : '');
  }

  set host(host) {
    [this.hostname, this.port = ''] = host.split(':');
  }

  get origin() {
    const hasOrigin = DEFAULT_PORTS[this.protocol] || this.protocol === 'app:';
    return hasOrigin ? `${this.protocol}//${this.host}` : 'null';
  }

  get hash() {
    return this._hash;
  }

  set hash(hash) {
    this._hash = withPrefix(String(hash), '#');
  }

  get search() {
    return this._search;
  }

  set search(search) {
    this._search = withPrefix(String(search), '?');
    this._searchParams = null;
  }

  get searchParams() {
    if (!this._searchParams) {
      const parameters = new URLSearchParams(this._search, () => {
        this._search = withPrefix(parameters.toString(), '?');
      });
      this._searchParams = parameters;
    }
    return this._searchParams;
  }

  get href() {
    const authority = this._isOpaque ? '' : `//${credentialsOf(this)}${this.host}`;
    return this.protocol + authority + this.pathname + this._search + this._hash;
  }

  toString() {
    return this.href;
  }

  toJSON() {
    return this.href;
  }

  static canParse(url, base) {
    try {
      new URL(url, base);
      return true;
    } catch {
      return false;
    }
  }

  // Addresses for blobs do not exist here. Pages often make one without need, so it is not an error.
  static createObjectURL() {
    return 'blob:none';
  }

  static revokeObjectURL() {}
}
