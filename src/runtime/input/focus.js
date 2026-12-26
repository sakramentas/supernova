// SPDX-License-Identifier: MIT
//
// The focus. The keyboard comes up for a field only if a person has touched something: a page that
// takes the focus by itself when it opens would otherwise be covered at once.
import { fire } from '../dom/events.js';
import { isEditableField } from '../dom/form-fields.js';
import { markChanged } from '../page/changes.js';
import { page } from '../page/state.js';
import { closeKeyboard, isKeyboardOpenFor, openKeyboard } from './keyboard.js';

/** True while the page works on something that a person has done. */
let isPersonActing = false;

/** Runs what a touch or a key leads to. */
export const actForPerson = action => {
  const before = isPersonActing;
  isPersonActing = true;
  try {
    return action();
  } finally {
    isPersonActing = before;
  }
};

/** What a field held when it got the focus. When it loses it, "change" tells of a difference. */
const valueAtFocus = new WeakMap();

/** The value is known to the page already: no "change" when the focus goes. */
export const rememberValue = field => {
  valueAtFocus.set(field, field.value);
};

const fireLeaving = element => {
  const before = valueAtFocus.get(element);
  if (before !== undefined && before !== element.value) fire(element, 'change');
  fire(element, 'blur', {}, false);
  fire(element, 'focusout');
};

const fireEntering = element => {
  rememberValue(element);
  fire(element, 'focus', {}, false);
  fire(element, 'focusin');
};

const openKeyboardForPerson = field => {
  if (isPersonActing && !isKeyboardOpenFor(field)) openKeyboard(field);
};

/** element: null if nothing is to have the focus */
export const moveFocus = element => {
  const previous = page.focused;
  if (previous === element) {
    // A script may have given it the focus before the person touched it.
    if (isEditableField(element)) openKeyboardForPerson(element);
    return;
  }
  page.focused = element;
  markChanged();
  if (previous) fireLeaving(previous);
  if (element) fireEntering(element);
  if (page.focused !== element) return; // the page has moved it on

  if (isEditableField(element)) openKeyboardForPerson(element);
  else if (previous) closeKeyboard();
};
