// SPDX-License-Identifier: MIT
//
// The properties onclick, oninput... of the document and the window. Elements have them from
// linkedom.
//
// React asks for `'oninput' in document` to find out whether a browser tells about typing. Without
// it, React falls back to a way that was made for Internet Explorer 9.

const DOCUMENT_ONLY = ['onreadystatechange', 'onvisibilitychange', 'onselectionchange'];

const WINDOW_ONLY = [
  'onpopstate',
  'onhashchange',
  'onmessage',
  'onbeforeunload',
  'onunload',
  'onpagehide',
  'onpageshow',
  'ononline',
  'onoffline',
  'onstorage',
  'onunhandledrejection',
  'onlanguagechange',
];

/** Document → { onclick: function... } @type {WeakMap<Document, Record<string, Function | null>>} */
const handlersOf = new WeakMap();

const setHandler = (target, property, value) => {
  let handlers = handlersOf.get(target);
  if (!handlers) handlersOf.set(target, (handlers = {}));
  const type = property.slice('on'.length);
  if (handlers[property]) target.removeEventListener(type, handlers[property]);
  handlers[property] = typeof value === 'function' ? value : null;
  if (handlers[property]) target.addEventListener(type, value);
};

const defineOnDocument = property => {
  Object.defineProperty(globalThis.Document.prototype, property, {
    get() {
      return handlersOf.get(this)?.[property] || null;
    },
    set(value) {
      setHandler(this, property, value);
    },
    configurable: true,
  });
};

export const installHandlerProperties = () => {
  const common = Object.getOwnPropertyNames(globalThis.HTMLElement.prototype).filter(name =>
    /^on[a-z]+$/.test(name),
  );
  [...common, ...DOCUMENT_ONLY].forEach(defineOnDocument);

  // Those of the window are plain variables; fireAtWindow looks for them.
  for (const property of [...common, ...WINDOW_ONLY]) {
    if (!(property in globalThis)) globalThis[property] = null;
  }
};
