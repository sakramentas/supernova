// SPDX-License-Identifier: MIT
//
// relList of <link> and <a>. Loaders ask it whether the browser knows modulepreload.
import { defineMembers } from './define.js';

const SUPPORTED = /^(stylesheet|icon|modulepreload)$/;

const relList = element => {
  const read = () => (element.getAttribute('rel') || '').split(/\s+/).filter(Boolean);
  const write = tokens => element.setAttribute('rel', tokens.join(' '));
  return {
    supports: token => SUPPORTED.test(token),
    contains: token => read().includes(token),
    add: (...tokens) => write([...new Set([...read(), ...tokens])]),
    remove: (...tokens) => write(read().filter(token => !tokens.includes(token))),
    get length() {
      return read().length;
    },
    toString: () => read().join(' '),
  };
};

const linkMembers = {
  get relList() {
    return relList(this);
  },
};

export const installLinkList = () => {
  defineMembers(globalThis.HTMLLinkElement.prototype, linkMembers);
  defineMembers(globalThis.HTMLAnchorElement.prototype, linkMembers);
};
