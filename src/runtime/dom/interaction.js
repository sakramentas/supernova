// SPDX-License-Identifier: MIT
//
// The members of elements with which a script does what a person can do.
import { click } from '../input/click.js';
import { moveFocus } from '../input/focus.js';
import { page } from '../page/state.js';
import { defineMembers } from './define.js';

const focusMembers = {
  focus() {
    moveFocus(this);
  },
  blur() {
    if (page.focused === this) moveFocus(null);
  },
};

const elementMembers = {
  /**
   * Known gap: linkedom gives HTMLElement a click() of its own, which hides this one and only
   * sends the event. So a script's click() on an HTML element follows no link, sends no form and
   * checks no box.
   */
  click() {
    click(this);
  },

  setPointerCapture() {},
  releasePointerCapture() {},

  /** There are no animations by scripts: they are over at once. */
  animate() {
    return { finished: Promise.resolve(), cancel() {}, addEventListener() {} };
  },
};

export const installInteraction = () => {
  defineMembers(globalThis.Element.prototype, elementMembers);
  defineMembers(globalThis.Element.prototype, focusMembers);
  // linkedom gives HTMLElement a blur() of its own, which would hide ours.
  defineMembers(globalThis.HTMLElement.prototype, focusMembers);
};
