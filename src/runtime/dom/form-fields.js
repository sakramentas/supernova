// SPDX-License-Identifier: MIT
//
// The members of <input>, <textarea>, <select> and <option> that linkedom does not have or has in
// a simpler form.
//
// What a person has typed or chosen is kept in the attributes (value, checked, selected), because
// the HTML that the engine draws is written from them. Only a <textarea> has no such attribute.
import { page } from '../page/state.js';
import { markChanged } from '../page/changes.js';
import { defineMembers } from './define.js';

const TYPED_TEXT = Symbol('typed text');
const INITIAL_VALUE = Symbol('initial value');

const TEXT_TYPES = new Set(['', 'text', 'search', 'url', 'email', 'tel', 'password', 'number']);

/** The type attribute in small letters, or an empty string. */
export const typeOf = element => (element.getAttribute('type') || '').toLowerCase();

/** An <input> into which one types. */
const isTextInput = element => element.localName === 'input' && TEXT_TYPES.has(typeOf(element));

/** An element for which the keyboard comes up. */
export const isEditableField = element =>
  !!element &&
  (element.localName === 'textarea' || isTextInput(element)) &&
  !element.hasAttribute('disabled') &&
  !element.hasAttribute('readonly');

export const isCheckable = element => /^(checkbox|radio)$/.test(typeOf(element));

/** Checks or unchecks a box. A radio button takes the mark away from the others of its name. */
export const setChecked = (input, isChecked) => {
  if (isChecked && input.getAttribute('type') === 'radio') {
    const group = `input[type=radio][name="${input.getAttribute('name')}"]`;
    for (const other of page.document.querySelectorAll(group)) other.removeAttribute('checked');
  }
  input.toggleAttribute('checked', isChecked);
};

/** What has been typed into a <textarea>, or undefined as long as it has its first text. */
export const typedTextOf = textarea => textarea[TYPED_TEXT];

/** For a form's reset. Boxes and lists keep what they have: their first state is not known. */
export const resetField = field => {
  if (field.localName === 'textarea') {
    field[TYPED_TEXT] = undefined;
    markChanged();
  } else if (isTextInput(field) && field[INITIAL_VALUE] !== undefined) {
    field.value = field[INITIAL_VALUE];
  }
};

/* ---- lists ---- */

export const optionValue = option => option.getAttribute('value') ?? option.textContent.trim();

export const optionsOf = select => [...select.querySelectorAll('option')];

/** The first option that is selected, or in a simple list the one that stands for none. */
const selectedOption = select => {
  const options = optionsOf(select);
  const selected = options.find(option => option.hasAttribute('selected'));
  if (selected || select.hasAttribute('multiple')) return selected;
  return options.find(option => !option.hasAttribute('disabled')) || options[0];
};

const selectOnly = (select, chosen) => {
  for (const option of optionsOf(select)) {
    if (option === chosen) option.setAttribute('selected', '');
    else if (option.hasAttribute('selected')) option.removeAttribute('selected');
  }
};

/* ---- what pages see ---- */

const inputMembers = {
  get checked() {
    return this.hasAttribute('checked');
  },
  set checked(value) {
    setChecked(this, !!value);
  },
  get value() {
    return this.getAttribute('value') ?? '';
  },
  set value(value) {
    if (this[INITIAL_VALUE] === undefined) this[INITIAL_VALUE] = this.getAttribute('value') ?? '';
    this.setAttribute('value', value ?? '');
  },
  get form() {
    return this.closest('form');
  },
  select() {},
  setSelectionRange() {},
};

const textareaMembers = {
  get value() {
    return this[TYPED_TEXT] ?? this.textContent;
  },
  set value(value) {
    this[TYPED_TEXT] = String(value ?? '');
    markChanged();
  },
};

const selectMembers = {
  get value() {
    const option = selectedOption(this);
    return option ? optionValue(option) : '';
  },
  set value(value) {
    selectOnly(
      this,
      optionsOf(this).find(option => optionValue(option) === String(value)),
    );
  },
  get options() {
    return optionsOf(this);
  },
  get length() {
    return optionsOf(this).length;
  },
  get selectedIndex() {
    return optionsOf(this).indexOf(selectedOption(this));
  },
  set selectedIndex(index) {
    selectOnly(this, optionsOf(this)[index]);
  },
  get selectedOptions() {
    const first = selectedOption(this);
    return optionsOf(this).filter(option => option === first || option.hasAttribute('selected'));
  },
  get form() {
    return this.closest('form');
  },
  add(option) {
    this.appendChild(option);
  },
};

const optionMembers = {
  get value() {
    return optionValue(this).trim();
  },
  set value(value) {
    this.setAttribute('value', value);
  },
  get text() {
    return this.textContent.trim();
  },
  get index() {
    const select = this.closest('select');
    return select ? optionsOf(select).indexOf(this) : 0;
  },
  get selected() {
    if (this.hasAttribute('selected')) return true;
    const select = this.closest('select');
    return !!select && selectedOption(select) === this;
  },
  set selected(value) {
    const select = this.closest('select');
    if (value && select && !select.hasAttribute('multiple')) selectOnly(select, this);
    else this.toggleAttribute('selected', !!value);
  },
};

export const installFormFields = () => {
  defineMembers(globalThis.HTMLInputElement.prototype, inputMembers);
  defineMembers(globalThis.HTMLTextAreaElement.prototype, textareaMembers);
  defineMembers(globalThis.HTMLSelectElement.prototype, selectMembers);
  defineMembers(globalThis.HTMLOptionElement.prototype, optionMembers);
};

const fieldClass = field => {
  if (field.localName === 'textarea') return globalThis.HTMLTextAreaElement;
  if (field.localName === 'select') return globalThis.HTMLSelectElement;
  return globalThis.HTMLInputElement;
};

/**
 * Sets the value as a person does. This goes past the page's own setter: React puts one on every
 * field, to tell its own changes from a person's.
 */
export const setValueAsPerson = (field, value) => {
  const { set } = Object.getOwnPropertyDescriptor(fieldClass(field).prototype, 'value');
  set.call(field, value);
};
