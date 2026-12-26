// SPDX-License-Identifier: MIT
//
// A click: what the page hears and what then happens by itself, such as following a link.
import { toggleDetails } from '../dom/disclosure.js';
import { fire } from '../dom/events.js';
import { isCheckable, isEditableField, setChecked, typeOf } from '../dom/form-fields.js';
import { submitForm } from '../dom/forms.js';
import { runTap } from '../page/dialogs.js';
import { navigateTo } from '../page/navigation.js';
import { page } from '../page/state.js';
import { isMediaElement, startTouchedMedia } from '../video/media-element.js';
import { moveFocus } from './focus.js';
import { eventPropertiesAt } from './pointer.js';
import { openListOf } from './typing.js';

const INTERACTIVE = /^(a|button|input|label|select|textarea|summary|option)$/;

/** The element that a click on this one is meant for: a click on the text of a link is the link's. */
const clickTarget = element => {
  for (let candidate = element; candidate; candidate = candidate.parentElement) {
    if (INTERACTIVE.test(candidate.localName)) return candidate;
  }
  return element;
};

const labelledField = label => {
  const id = label.getAttribute('for');
  return id ? page.document.getElementById(id) : label.querySelector('input,select,textarea');
};

/** The page finds the box changed already, but it may still prevent that. */
const clickBox = (box, element, point) => {
  const wasChecked = box.checked;
  setChecked(box, typeOf(box) === 'radio' || !wasChecked);
  moveFocus(null);
  if (!fire(element, 'click', point)) {
    // Known gap: another radio button that has lost its mark does not get it back.
    setChecked(box, wasChecked);
  } else if (wasChecked !== box.checked) {
    fire(box, 'input');
    fire(box, 'change');
  }
};

const isSubmitButton = element => {
  const type = typeOf(element);
  if (element.localName === 'button') return !type || type === 'submit';
  return element.localName === 'input' && (type === 'submit' || type === 'image');
};

const runDefaultAction = target => {
  if (target.localName === 'a') {
    if (target.hasAttribute('href')) navigateTo(target.getAttribute('href'));
  } else if (target.localName === 'select') {
    openListOf(target);
  } else if (target.localName === 'summary') {
    toggleDetails(target.parentElement);
  } else if (isSubmitButton(target)) {
    const form = target.closest('form');
    if (form) submitForm(form, target);
  }
};

const performClick = (element, point) => {
  const target = clickTarget(element);

  if (isMediaElement(target)) {
    moveFocus(null);
    if (fire(element, 'click', point)) startTouchedMedia(target);
    return;
  }
  if (target.localName === 'iframe') {
    navigateTo(target.getAttribute('src')); // the card that stands in its place
    return;
  }
  if (target.localName === 'label') {
    const field = labelledField(target);
    if (fire(element, 'click', point) && field) click(field, point);
    return;
  }
  if (target.hasAttribute('disabled')) return;
  if (target.localName === 'input' && isCheckable(target)) {
    clickBox(target, element, point);
    return;
  }
  const takesFocus = isEditableField(target) || target.localName === 'select';
  moveFocus(takesFocus ? target : null);
  if (fire(element, 'click', point)) runDefaultAction(target);
};

/** point: where the finger was, as the properties of the event */
export const click = (element, point = eventPropertiesAt(0, 0)) =>
  runTap(element, () => performClick(element, point));
