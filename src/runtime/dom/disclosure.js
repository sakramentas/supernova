// SPDX-License-Identifier: MIT
//
// <details> and <dialog>. The engine places an open dialog; one that is modal has the attribute
// data-modal, for which page/render.js darkens what is behind it.
import { runLater } from '../platform/timers.js';
import { defineBooleanAttributes, defineMembers } from './define.js';
import { HTMLDialogElement } from './element-classes.js';
import { fire } from './events.js';

const dialogMembers = {
  returnValue: '',
  show() {
    this.open = true;
  },
  showModal() {
    this.setAttribute('data-modal', '');
    this.open = true;
  },
  close(returnValue) {
    if (!this.open) return;
    if (returnValue !== undefined) this.returnValue = String(returnValue);
    this.removeAttribute('data-modal');
    this.open = false;
    runLater(() => fire(this, 'close', {}, false));
  },
};

/** What a tap on a <summary> does. */
export const toggleDetails = details => {
  details.toggleAttribute('open');
  fire(details, 'toggle', {}, false);
};

export const installDisclosure = () => {
  globalThis.HTMLDialogElement = HTMLDialogElement;
  for (const { prototype } of [globalThis.HTMLDetailsElement, HTMLDialogElement]) {
    defineBooleanAttributes(prototype, { open: 'open' });
  }
  defineMembers(HTMLDialogElement.prototype, dialogMembers);
};
