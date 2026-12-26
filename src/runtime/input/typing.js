// SPDX-License-Identifier: MIT
//
// What the browser's keyboard writes, and the choice from a <select>'s list. The page hears the
// same events as from a real keyboard.
import { native } from '../native.js';
import { fire } from '../dom/events.js';
import { optionsOf, optionValue, setValueAsPerson } from '../dom/form-fields.js';
import { submitForm } from '../dom/forms.js';
import { existingNumberOf } from '../dom/node-numbers.js';
import { markChanged } from '../page/changes.js';
import { answerDialog, isDialogControl, runTap } from '../page/dialogs.js';
import { renderIfChanged } from '../page/render.js';
import { page } from '../page/state.js';
import { actForPerson, moveFocus, rememberValue } from './focus.js';
import { noteKeyboardClosed } from './keyboard.js';

const KEY_CODES = { Backspace: 8, Enter: 13, Delete: 46 };

/** @type {Element | null} The <select> whose list is open */
let openSelect = null;

export const openListOf = select => {
  const options = optionsOf(select);
  renderIfChanged();
  openSelect = select;
  native.showList(
    options.map(option => option.textContent.trim()),
    options.findIndex(option => optionValue(option) === select.value),
    existingNumberOf(select),
  );
};

const choose = index => {
  const select = openSelect;
  openSelect = null;
  const option = select && optionsOf(select)[index];
  if (!option || option.hasAttribute('disabled')) return;
  setValueAsPerson(select, optionValue(option));
  rememberValue(select);
  markChanged();
  moveFocus(null);
  fire(select, 'input');
  fire(select, 'change');
};

const keyProperties = key => {
  const isCharacter = key.length === 1;
  const code = KEY_CODES[key] || (isCharacter ? key.toUpperCase().charCodeAt(0) : 0);
  return { key, keyCode: code, which: code, code: '' };
};

const pressEnter = field => {
  const key = keyProperties('Enter');
  const isAllowed = fire(field, 'keydown', key) && fire(field, 'keypress', key);
  const form = field.closest('form');
  if (isAllowed && form) runTap(form, () => submitForm(form, null));
  fire(field, 'keyup', key);
};

/** Returns what the field holds after the page has had its say, or '' if the focus has moved. */
const typeInto = (field, text, key) => {
  const isDeleting = key in KEY_CODES;
  const properties = keyProperties(key);
  const change = {
    data: isDeleting ? null : key,
    inputType: isDeleting ? 'deleteContentBackward' : 'insertText',
  };
  const maxLength = +field.getAttribute('maxlength') || Infinity;

  const isKeyAllowed = fire(field, 'keydown', properties);
  const isInputAllowed = fire(field, 'beforeinput', change);
  if (isKeyAllowed && isInputAllowed && text.length <= maxLength) {
    setValueAsPerson(field, text);
    fire(field, 'input', change);
  }
  fire(field, 'keyup', properties);
  return page.focused === field ? String(field.value ?? '') : '';
};

/** Hook textTyped. text: all that stands in the keyboard's line; key: what made it so */
export const receiveTyping = (text, key) => {
  if (key === 'chosen') {
    choose(+text);
    return undefined;
  }
  if (key === 'blur') {
    noteKeyboardClosed();
    if (page.focused) moveFocus(null);
    return undefined;
  }
  const field = page.focused;
  if (!field) return '';
  if (key !== 'Enter') return actForPerson(() => typeInto(field, text, key));

  if (isDialogControl(field)) {
    answerDialog(true);
  } else {
    actForPerson(() => pressEnter(field));
    if (page.focused === field) moveFocus(null);
  }
  return undefined;
};
