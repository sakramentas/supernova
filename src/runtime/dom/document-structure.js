// SPDX-License-Identifier: MIT
//
// A page may leave out <html>, <head> and <body>; the HTML standard says where they are to be
// added. linkedom does not add them: it makes up a body that is not within the document, so what a
// script puts there would never be seen.

const TEXT = 3;
const COMMENT = 8;
const DOCTYPE = 10;
const FOLLOWING = 4; // Node.DOCUMENT_POSITION_FOLLOWING

/** Elements that belong to the head as long as no other content has come. */
const HEAD_ELEMENTS = new Set([
  'meta',
  'title',
  'link',
  'style',
  'script',
  'base',
  'noscript',
  'template',
]);

const childNamed = (parent, name) => [...parent.children].find(child => child.localName === name);

/** Comments and white space, which may stand anywhere */
const isInsignificant = node =>
  node.nodeType === COMMENT || (node.nodeType === TEXT && !/\S/.test(node.data));

const wrapInHtml = (document, nodes) => {
  const html = document.createElement('html');
  for (const node of nodes) node.remove();
  document.appendChild(html);
  html.append(...nodes);
  return html;
};

/** Makes a head out of the first children of <html> that belong into one. */
const createHead = (html, body) => {
  const head = html.ownerDocument.createElement('head');
  const contents = [];
  for (const node of html.childNodes) {
    if (node === body) break;
    if (!isInsignificant(node) && !HEAD_ELEMENTS.has(node.localName)) break;
    contents.push(node);
  }
  html.insertBefore(head, html.firstChild);
  head.append(...contents);
  return head;
};

const comesBefore = (node, other) => (node.compareDocumentPosition(other) & FOLLOWING) !== 0;

/** Puts everything into the body that lies beside it. */
const collectIntoBody = (html, head, existingBody, nodesAfterHtml) => {
  const stray = [...html.childNodes].filter(
    node => node !== head && node !== existingBody && !(existingBody && isInsignificant(node)),
  );
  const before = existingBody ? stray.filter(node => comesBefore(node, existingBody)) : [];
  const after = stray.filter(node => !before.includes(node));

  const body = existingBody || html.ownerDocument.createElement('body');
  if (!existingBody) html.append(body);
  body.prepend(...before);
  body.append(...after, ...nodesAfterHtml);
};

/** Gives the document exactly one <html> with a <head> and a <body>, with everything in them. */
export const completeStructure = document => {
  let html = childNamed(document, 'html');
  let nodesOutside = [...document.childNodes].filter(
    node => node !== html && node.nodeType !== DOCTYPE && !(html && isInsignificant(node)),
  );
  let head = html && childNamed(html, 'head');
  let body = html && (childNamed(html, 'body') || childNamed(html, 'frameset'));
  const isComplete = head && body && !nodesOutside.length && html.lastElementChild === body;
  if (isComplete) return;

  if (!html) {
    html = wrapInHtml(document, nodesOutside);
    nodesOutside = [];
    head = childNamed(html, 'head');
    body = childNamed(html, 'body');
  }
  head ||= createHead(html, body);
  collectIntoBody(html, head, body, nodesOutside);
};
