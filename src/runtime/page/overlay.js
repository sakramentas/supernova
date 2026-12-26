// SPDX-License-Identifier: MIT
//
// The HTML of what we draw above a page: a dark layer and a card with text and buttons. The
// elements have a name of their own, so that no style sheet of the page can reach them.
import { registerElement } from '../dom/node-numbers.js';
import { escapeHtml } from './escape-html.js';

const TAG = 'supernova-box';
const TOP_LAYER = 2147483647; // the highest z-index
const MODAL_BACKDROP_LAYER = TOP_LAYER - 47; // the engine puts modal dialogs right above it

export const SMALL_PRINT = 'font-size:18px;color:#93a1bd';

const element = (style, content, attributes = '') =>
  `<${TAG}${attributes} style="${style}">${content}</${TAG}>`;

const backdrop = (opacity, layer) =>
  element(
    'display:block;position:fixed;left:0;top:0;width:100%;height:100%;' +
      `z-index:${layer};background:rgba(0,0,0,${opacity})`,
    '',
  );

/** Darkens what is behind a <dialog> of the page. */
export const renderBackdrop = opacity => backdrop(opacity, MODAL_BACKDROP_LAYER);

const CARD_STYLE =
  `display:block;position:fixed;box-sizing:border-box;left:40px;right:40px;top:56px;` +
  `z-index:${TOP_LAYER};padding:28px;border-radius:20px;background:#161e30;color:#f2f5fb;` +
  'font-size:23px;line-height:1.45;text-align:left;text-transform:none;letter-spacing:normal';

export const renderCard = content => element(CARD_STYLE, content);

/** A card that has to be answered before the page can be used again */
export const renderModalCard = content => backdrop(0.62, TOP_LAYER) + renderCard(content);

/** text: plain text; its line breaks are kept. */
export const renderParagraph = (text, style = '') =>
  element(`display:block;margin:0 0 18px;${style}`, escapeHtml(text).replace(/\n/g, '<br>'));

/** button: the element that a tap will be reported for. */
export const renderButton = (button, label, isPrimary) =>
  element(
    'display:inline-block;box-sizing:border-box;margin:0 0 0 14px;padding:16px 28px;' +
      'border-radius:14px;font-size:22px;line-height:1.3;font-weight:600;color:#fff;' +
      `background:${isPrimary ? '#2f7fe0' : '#2b3550'}`,
    escapeHtml(label),
    ` data-n="${registerElement(button)}"`,
  );

export const renderButtonRow = buttons =>
  element('display:block;text-align:right', buttons.join(''));

export const renderTextField = (field, isFocused) =>
  `<input data-n="${registerElement(field)}" type="text"${isFocused ? ' data-focus="1"' : ''}` +
  ` value="${escapeHtml(field.value)}" style="display:block;box-sizing:border-box;width:100%;` +
  'margin:0 0 20px;padding:14px 16px;border:1px solid #4a5878;border-radius:12px;' +
  'background:#0b111d;color:#fff;font-size:22px;line-height:1.3">';
