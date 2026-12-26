// SPDX-License-Identifier: MIT
//
// Forms: what they contain and how they are sent.
import { native } from '../native.js';
import { absoluteUrl, isBuiltInUrl } from '../net/addresses.js';
import { URLSearchParams } from '../net/url.js';
import { navigateTo } from '../page/navigation.js';
import { page } from '../page/state.js';
import { defineMembers } from './define.js';
import { fire } from './events.js';
import { isCheckable, resetField, typeOf } from './form-fields.js';

const controlsOf = form => [
  ...form.querySelectorAll('input,textarea,select,button,output,fieldset'),
];

/** A field whose value is sent. Files cannot be chosen on the unit, so there are none to send. */
const isSuccessful = control =>
  /^(input|textarea|select)$/.test(control.localName) &&
  !!control.getAttribute('name') &&
  !control.hasAttribute('disabled') &&
  !/^(submit|button|image|reset|file)$/.test(typeOf(control)) &&
  (!isCheckable(control) || control.checked);

const valueToSend = control =>
  isCheckable(control) ? (control.getAttribute('value') ?? 'on') : (control.value ?? '');

/**
 * The names and values that a form sends.
 * @param {Element} [submitter]  The button that sends it; its own value goes along.
 * @returns {[string, string][]}
 */
export const formEntries = (form, submitter) => {
  const entries = controlsOf(form)
    .filter(isSuccessful)
    .map(control => [control.getAttribute('name'), valueToSend(control)]);
  const submitterName = submitter?.getAttribute('name');
  if (submitterName) entries.push([submitterName, submitter.getAttribute('value') || '']);
  return entries;
};

const sendWithPost = (form, url, entries) => {
  if (isBuiltInUrl(url)) return;
  if (/multipart/i.test(form.getAttribute('enctype') || '')) {
    native.log('[page] this form is sent without its files');
  }
  native.navigate(url, 0, String(new URLSearchParams(entries)));
};

/** Sends a form without asking the page: form.submit() */
const sendForm = (form, submitter) => {
  const setting = name => submitter?.getAttribute('form' + name) || form.getAttribute(name);
  const action = setting('action') || page.url;
  const entries = formEntries(form, submitter);
  switch ((setting('method') || 'get').toLowerCase()) {
    case 'get':
      navigateTo(`${action.replace(/[?#].*/, '')}?${new URLSearchParams(entries)}`);
      break;
    case 'post':
      sendWithPost(form, absoluteUrl(action), entries);
      break;
    case 'dialog':
      form.closest('dialog')?.close(submitter?.getAttribute('value') ?? undefined);
      break;
  }
};

/** Sends a form as a person does. The page may prevent it. submitter: the button, or null. */
export const submitForm = (form, submitter) => {
  if (fire(form, 'submit', { submitter })) sendForm(form, submitter);
};

const formMembers = {
  /** An array with the extras of an HTMLFormControlsCollection: form.elements.email */
  get elements() {
    const controls = controlsOf(this).filter(control => typeOf(control) !== 'image');
    controls.namedItem = name =>
      controls.find(control => control.id === name || control.getAttribute('name') === name) ||
      null;
    controls.item = index => controls[index] ?? null;
    return new Proxy(controls, {
      get(target, key) {
        if (key in target || typeof key !== 'string') return target[key];
        return target.namedItem(key) ?? undefined;
      },
    });
  },
  get length() {
    return this.elements.length;
  },
  submit() {
    sendForm(this, null);
  },
  requestSubmit(submitter) {
    submitForm(this, submitter || null);
  },
  reset() {
    if (fire(this, 'reset')) controlsOf(this).forEach(resetField);
  },
  // Fields are not checked before they are sent; the server has to do that anyway.
  checkValidity() {
    return true;
  },
  reportValidity() {
    return true;
  },
};

export const installForms = () => {
  defineMembers(globalThis.HTMLFormElement.prototype, formMembers);
};
