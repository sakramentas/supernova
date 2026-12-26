// SPDX-License-Identifier: MIT
//
// The browser's keyboard. The engine draws it and scrolls the field into view.
import { native } from '../native.js';
import { existingNumberOf } from '../dom/node-numbers.js';
import { typeOf } from '../dom/form-fields.js';
import { renderIfChanged } from '../page/render.js';

/** The layouts, as native.showKeyboard knows them */
const KEYBOARD = { CLOSED: -1, TEXT: 0, ADDRESS: 1, PASSWORD: 2, NUMBER: 3 };

const LAYOUT_BY_TYPE = {
  url: KEYBOARD.ADDRESS,
  email: KEYBOARD.ADDRESS,
  password: KEYBOARD.PASSWORD,
  number: KEYBOARD.NUMBER,
  tel: KEYBOARD.NUMBER,
};

const LAYOUT_BY_INPUT_MODE = {
  url: KEYBOARD.ADDRESS,
  email: KEYBOARD.ADDRESS,
  numeric: KEYBOARD.NUMBER,
  decimal: KEYBOARD.NUMBER,
  tel: KEYBOARD.NUMBER,
};

/** @type {Element | null} The field for which the keyboard is open */
let fieldOfKeyboard = null;

export const isKeyboardOpenFor = field => fieldOfKeyboard === field;

const layoutFor = field =>
  LAYOUT_BY_TYPE[typeOf(field)] ??
  LAYOUT_BY_INPUT_MODE[field.getAttribute('inputmode')] ??
  KEYBOARD.TEXT;

export const openKeyboard = field => {
  renderIfChanged(); // a field that has just come has no place yet
  fieldOfKeyboard = field;
  native.showKeyboard(
    layoutFor(field),
    String(field.value ?? ''),
    field.getAttribute('placeholder') || field.getAttribute('aria-label') || '',
    existingNumberOf(field),
  );
};

export const closeKeyboard = () => {
  fieldOfKeyboard = null;
  native.showKeyboard(KEYBOARD.CLOSED);
};

/** The person has closed it. */
export const noteKeyboardClosed = () => {
  fieldOfKeyboard = null;
};
