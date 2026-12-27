// SPDX-License-Identifier: MIT
//
// Draws the page: writes the document as HTML and hands it to the engine, which lays it out and
// paints it. Text-only updates can skip this walk. Canvas pixels stay in the engine.
//
// The HTML differs from the page's own in these points:
//   - elements have their number (data-n), by which the engine names them (dom/node-numbers.js);
//   - what is not shown is left out: scripts, metadata, hidden fields;
//   - style sheets go to the engine separately, because reading them again takes long;
//   - <canvas>, <iframe>, <video> and <audio> are replaced by something the engine can draw;
//   - our own dialogs stand at the end of the body.
import { END, NEXT, START, VALUE } from 'linkedom-symbols';
import { native } from '../native.js';
import { canvasId } from '../dom/canvas.js';
import { typedTextOf } from '../dom/form-fields.js';
import {
  beginRendering,
  registerElement,
  existingNumberOf,
  elementWithNumber,
} from '../dom/node-numbers.js';
import { absoluteUrl } from '../net/addresses.js';
import { URL } from '../net/url.js';
import { updateAddressBar } from './address-bar.js';
import { renderBlankPageNotice } from './blank-page-notice.js';
import { changes } from './changes.js';
import { prepareStyleAttribute } from './css-text.js';
import { renderDialog } from './dialogs.js';
import { escapeHtml } from './escape-html.js';
import { observeImage } from './images.js';
import { loadLink } from './links.js';
import { renderBackdrop } from './overlay.js';
import { runAddedScript } from './scripts.js';
import { page } from './state.js';
import { isRenderingHeld, sheetOfStyleElement, sheetsOfLink } from './style-sheets.js';

const NODE_END = -1; // linkedom's mark for the end of an element
const ELEMENT = 1;
const ATTRIBUTE = 2;
const TEXT = 3;

const VOID_ELEMENTS = new Set([
  'area',
  'base',
  'br',
  'col',
  'embed',
  'hr',
  'img',
  'input',
  'link',
  'meta',
  'source',
  'track',
  'wbr',
]);

const INVISIBLE_ELEMENTS = new Set([
  'script',
  'noscript',
  'template',
  'link',
  'meta',
  'base',
  'title',
  'object',
]);

/**
 * What browsers do by default and the engine's own sheet does not. In a layer, and in the first
 * one, it gives way to every rule of the page.
 */
const DEFAULT_STYLES = '@layer browser-defaults{[hidden]{display:none}}';

/** The number of its sheet, or 0 */
let defaultSheet = 0;

const FRAME_MIN_SIZE = 40; // px: smaller ones are for counting visitors
const FRAME_MAX_HEIGHT = 420; // px
const FRAME_DEFAULT_HEIGHT = 120; // px

/** The engine wants the document again with the next renderIfChanged(). */
export const renderAnew = () => {
  changes.dirty = true;
};

/** Adds the element's attributes to the parts of its start tag, except those in `without`. */
const writeAttributes = (html, element, without) => {
  let attribute = element[NEXT];
  for (; attribute?.nodeType === ATTRIBUTE; attribute = attribute[NEXT]) {
    const { name } = attribute;
    if (without?.includes(name) || (page.isPlain && name === 'style')) continue;
    const value = String(attribute[VALUE]);
    const shownValue = name === 'style' ? prepareStyleAttribute(value) : value;
    html.push(' ', name, '="', escapeHtml(shownValue), '"');
  }
};

/** The class and style of an element that is replaced by another one; ours come before its own. */
const replacementAttributes = (element, style) => {
  const className = escapeHtml(element.className || '');
  const styles = escapeHtml(`${style};${element.getAttribute('style') || ''}`);
  return `data-n="${registerElement(element)}" class="${className}" style="${styles}"`;
};

const writeCanvas = (html, canvas) => {
  const id = canvasId(canvas);
  html.push(
    '<canvas data-n="',
    registerElement(canvas),
    '" width="',
    canvas.width,
    '" height="',
    canvas.height,
    '"',
  );
  if (id) html.push(' src="canvas:', id, '"');
  writeAttributes(html, canvas, ['src', 'width', 'height']);
  html.push('></canvas>');
};

/** A page within the page cannot be shown: in its place is a card that leads there. */
const renderFrame = frame => {
  const source = frame.getAttribute('src');
  if (!source) return ''; // an empty one, which a script would fill
  const url = absoluteUrl(source);
  const width = parseInt(frame.getAttribute('width'));
  const height = parseInt(frame.getAttribute('height'));
  if (!/^https?:/.test(url) || width < FRAME_MIN_SIZE || height < FRAME_MIN_SIZE) return '';

  const hasWidthInPixels = width > 0 && !frame.getAttribute('width').includes('%');
  const cardWidth = hasWidthInPixels ? `${width}px` : '100%';
  const cardHeight = height > 0 ? Math.min(height, FRAME_MAX_HEIGHT) : FRAME_DEFAULT_HEIGHT;
  const style =
    'display:inline-block;box-sizing:border-box;max-width:100%;overflow:hidden;' +
    'background:#151b28;color:#fff;font-size:20px;line-height:1.4;padding:22px;' +
    'border-radius:12px;text-decoration:none;' +
    `width:${cardWidth};min-height:${cardHeight}px`;
  const title = escapeHtml(frame.getAttribute('title') || 'Open this part of the page');
  const host = escapeHtml(new URL(url).host);
  return (
    `<a ${replacementAttributes(frame, style)}>\u25b6 ${title}<br>` +
    `<span style="color:#93a0b8">${host}</span></a>`
  );
};

/** The engine draws a video as a picture with the address "video:" and the element's number. */
const writeMedia = (html, element) => {
  const number = registerElement(element);
  html.push('<', element.localName, ` data-n="${number}" src="video:${number}"`);
  const poster = element.getAttribute('poster');
  if (poster) html.push(` poster="${escapeHtml(absoluteUrl(poster))}"`);
  writeAttributes(html, element, ['src', 'poster']);
  html.push('></', element.localName, '>');
};

const isHiddenField = element =>
  element.localName === 'input' && /^hidden$/i.test(element.getAttribute('type') || '');

const writeOrdinaryElement = (html, element) => {
  const name = element.localName;
  if (name === 'dialog' && element.hasAttribute('data-modal')) html.push(renderBackdrop(0.5));
  html.push('<', name, ' data-n="', registerElement(element), '"');
  if (name === 'img') {
    const source = observeImage(element);
    if (source) html.push(' src="', escapeHtml(source), '"');
    writeAttributes(html, element, ['src', 'srcset', 'sizes']);
  } else {
    writeAttributes(html, element);
  }
  if (element === page.focused) html.push(' data-focus="1"');
  html.push('>');
  if (VOID_ELEMENTS.has(name)) return false;

  const typedText = name === 'textarea' ? typedTextOf(element) : undefined;
  if (typedText === undefined) return true;
  html.push(escapeHtml(typedText), '</textarea>');
  return false;
};

const addSheets = (sheets, element, numbers) => {
  const media = element.getAttribute('media') || '';
  for (const number of numbers) {
    sheets.numbers.push(number);
    sheets.media.push(media === 'all' ? '' : media);
  }
};

const showSheets = ({ numbers, media }) => {
  defaultSheet ||= native.addStyleSheet(DEFAULT_STYLES);
  if (page.isPlain) native.showStyleSheets([defaultSheet], ['']);
  else native.showStyleSheets([defaultSheet, ...numbers], ['', ...media]);
};

/**
 * Writes the start of an element, or all of it.
 * @param {string[]} html  Where the parts of the page are collected
 * @param {{ numbers: number[], media: string[] }} sheets  Where its style sheets are collected
 * @returns {boolean} Whether its content and its end tag are still to be written
 */
const writeElement = (html, sheets, element) => {
  switch (element.localName) {
    case 'style':
      addSheets(sheets, element, [sheetOfStyleElement(element)]);
      return false;
    case 'link':
      addSheets(sheets, element, sheetsOfLink(element));
      return false;
    case 'canvas':
      writeCanvas(html, element);
      return false;
    case 'iframe':
      html.push(renderFrame(element));
      return false;
    case 'video':
    case 'audio':
      writeMedia(html, element);
      return false;
  }
  if (INVISIBLE_ELEMENTS.has(element.localName) || isHiddenField(element)) return false;
  return writeOrdinaryElement(html, element);
};

/** What stands above the page: a dialog of ours, or the notice that the page could not start. */
const renderOverlay = () => renderDialog() || renderBlankPageNotice();

const renderDocument = () => {
  const html = ['<!DOCTYPE html>'];
  const sheets = { numbers: [], media: [] };
  let hasBodyEnd = false;
  beginRendering();

  // linkedom keeps the whole tree as one chain: the start of an element, its attributes, what is
  // in it, its end.
  for (let node = page.document[NEXT]; node; node = node[NEXT]) {
    switch (node.nodeType) {
      case TEXT:
        html.push(escapeHtml(node[VALUE]));
        break;
      case ELEMENT:
        if (!writeElement(html, sheets, node)) node = node[END];
        break;
      case NODE_END: {
        const name = node[START].localName;
        if (!name || name[0] === '#') break; // the end of the document or of a shadow root
        if (name === 'body' && !hasBodyEnd) {
          html.push(renderOverlay());
          hasBodyEnd = true;
        }
        html.push('</', name, '>');
      }
    }
  }
  if (!hasBodyEnd) html.push(renderOverlay());

  showSheets(sheets);
  return html.join('');
};

const loadAddedElements = () => {
  while (changes.added.length) {
    const element = changes.added.shift();
    if (!element.isConnected) continue;
    if (element.localName === 'script') runAddedScript(element);
    else loadLink(element);
  }
};

// A retained text update must preserve tokenization, attributes, generated content and the
// set of renderable nodes. A single unsupported mutation sends the complete snapshot instead.
const patchWords = leaves => {
  if (!leaves || !leaves.length || !native.patchWords) return false;
  const batch = [];
  for (const parent of leaves) {
    const id = existingNumberOf(parent);
    const child = parent.firstChild;
    if (
      !id ||
      elementWithNumber(id) !== parent ||
      !parent.isConnected ||
      child?.nodeType !== TEXT ||
      child !== parent.lastChild ||
      !/^[A-Za-z0-9]{1,64}$/.test(child[VALUE]) ||
      !/^(span|div|b|p|em|strong|i|small|td|th|output|h[1-6])$/.test(parent.localName)
    )
      return false;
    batch.push(id, child[VALUE]);
  }
  return native.patchWords(batch);
};

const pixel = /^-?(?:[0-9]+[.]?)?[0-9]+px$/;
const moveBoxes = moves => {
  if (!native.moveBoxes || page.isPlain) return false;
  const batch = [];
  for (const [element, [left, top]] of moves) {
    const id = existingNumberOf(element);
    const offsets = [left, top, element.style.left, element.style.top];
    if (
      !id ||
      !element.isConnected ||
      elementWithNumber(id) !== element ||
      !offsets.every(value => value?.length <= 24 && pixel.test(value))
    )
      return false;
    batch.push(id, ...offsets.map(parseFloat));
  }
  return native.moveBoxes(batch);
};

/** Hook renderDocument */
export const renderIfChanged = () => {
  if (!page.document || isRenderingHeld()) return;
  loadAddedElements();
  if (!changes.dirty) return;
  const update = changes.take();
  const retained = update?.moves ? moveBoxes(update.moves) : patchWords(update?.leaves);
  if (!retained) native.setDocument(renderDocument());
  updateAddressBar();
};
