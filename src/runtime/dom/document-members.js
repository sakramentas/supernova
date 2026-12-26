// SPDX-License-Identifier: MIT
//
// The members of `document` that linkedom does not have.
import { native } from '../native.js';
import { isBuiltInUrl } from '../net/addresses.js';
import { locationProperty } from '../page/navigation.js';
import { page } from '../page/state.js';
import { currentScript } from '../page/scripts.js';
import { defineMembers } from './define.js';

/**
 * What document.write brings comes after the script that writes it, or at the end of the page.
 * linkedom has the whole document already, so nothing can be put into the parser's input.
 */
const write = html => {
  const script = currentScript();
  if (script) script.insertAdjacentHTML('afterend', html);
  else page.document.body.insertAdjacentHTML('beforeend', html);
};

export const installDocumentMembers = () => {
  const document = page.document;
  defineMembers(document, {
    get currentScript() {
      return currentScript();
    },
    get activeElement() {
      return page.focused || document.body;
    },
    get readyState() {
      return page.readyState;
    },
    get cookie() {
      return isBuiltInUrl(page.url) ? '' : native.cookies(page.url);
    },
    set cookie(cookie) {
      if (!isBuiltInUrl(page.url)) native.cookies(page.url, String(cookie));
    },
    get baseURI() {
      return page.baseHref || page.url;
    },
    get URL() {
      return page.url;
    },
  });
  Object.defineProperty(document, 'location', locationProperty);
  Object.assign(document, {
    referrer: '',
    hidden: false,
    visibilityState: 'visible',
    fonts: { ready: Promise.resolve(), add() {}, load: async () => [] },
    hasFocus: () => true,
    elementFromPoint: () => null,
    execCommand: () => false,
    write,
    writeln: write,
  });
};
