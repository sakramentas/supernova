// SPDX-License-Identifier: MIT
//
// The members of `document` that linkedom does not have.
import { DOMParser } from 'linkedom';
/* global require */
import { native } from '../native.js';
import { isBuiltInUrl } from '../net/addresses.js';
import { locationProperty } from '../page/navigation.js';
import { page } from '../page/state.js';
import { currentScript } from '../page/scripts.js';
import { defineMembers } from './define.js';

/** Script → the last node that it has written @type {WeakMap<Element, Node>} */
const lastWritten = new WeakMap();

/**
 * What document.write brings comes after the script that writes it, in the order of the calls, or
 * at the end of the page. linkedom has the whole document already, so nothing can be put into the
 * parser's input.
 */
const write = (...texts) => {
  const { document } = page;
  const script = currentScript();
  const content = document.createRange().createContextualFragment(texts.join(''));
  const last = content.lastChild;
  if (!last) return;
  if (!script?.parentNode) {
    document.body.append(content);
    return;
  }
  const earlier = lastWritten.get(script);
  const place = earlier?.parentNode ? earlier : script;
  place.parentNode.insertBefore(content, place.nextSibling);
  lastWritten.set(script, last);
};

export const installDocumentMembers = () => {
  const document = page.document;
  // An inert document for template parsing. It never enters the page loader or runs scripts.
  const implementation = {
    createHTMLDocument(title) {
      const result = new DOMParser().parseFromString(
        '<!doctype html><html><head></head><body></body></html>',
        'text/html',
      );
      if (title !== undefined) {
        const node = result.createElement('title');
        node.textContent = String(title);
        result.head.appendChild(node);
      }
      return result;
    },
  };
  // esbuild bundles this CommonJS module but initializes its parser only on first use.
  const xpath = () => require('xpath');
  Object.defineProperty(globalThis, 'XPathResult', {
    configurable: true,
    get() {
      const value = xpath().XPathResult;
      Object.defineProperty(globalThis, 'XPathResult', {
        value,
        configurable: true,
        writable: true,
      });
      return value;
    },
  });
  const createExpression = (source, resolver) => {
    const ns = typeof resolver === 'function' ? { lookupNamespaceURI: resolver } : resolver;
    const expression = xpath().createExpression(source, ns);
    // linkedom gives HTML elements the XHTML namespace. Unprefixed HTML tests match these too.
    expression.context.isHtml = true;
    return expression;
  };
  defineMembers(globalThis.Document.prototype, {
    implementation,
    get styleSheets() {
      const sheets = [];
      for (const owner of this.querySelectorAll('style,link[rel="stylesheet"]')) {
        if (!owner.sheet) continue;
        const sheet = owner.sheet;
        sheet.ownerNode = owner;
        sheets.push(sheet);
      }
      sheets.item = index => sheets[index] || null;
      return sheets;
    },
    createExpression,
    createNSResolver(node) {
      return xpath().createNSResolver(node);
    },
    evaluate(expression, context, resolver = null, type = 0, result = null) {
      return createExpression(expression, resolver).evaluate(context, type, result);
    },
  });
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
    writeln: (...texts) => write(...texts, '\n'),
  });
};
