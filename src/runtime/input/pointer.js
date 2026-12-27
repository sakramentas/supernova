// SPDX-License-Identifier: MIT
//
// The finger. The page hears pointer, touch and mouse events, since each site listens to another
// kind of them.
import { fire } from '../dom/events.js';
import { scrollTop } from '../dom/geometry.js';
import { elementWithNumber } from '../dom/node-numbers.js';
import {
  isDialogControl,
  isDialogField,
  isDialogOpen,
  pressDialogButton,
} from '../page/dialogs.js';
import { click } from './click.js';
import { actForPerson, moveFocus } from './focus.js';

/** @type {Element | null} The element on which the finger lies */
let pressedElement = null;

let isTouched = false;

/** Whether a person has touched this page: only then may it play a video by itself. */
export const hasBeenTouched = () => isTouched;

/** What a PointerEvent or MouseEvent says about a finger at this place in the window. */
export const eventPropertiesAt = (x, y) => ({
  clientX: x,
  clientY: y,
  pageX: x,
  pageY: y + scrollTop(),
  screenX: x,
  screenY: y,
  offsetX: x,
  offsetY: y,
  button: 0,
  buttons: 1,
  detail: 1,
  which: 1,
  pointerId: 1,
  pointerType: 'touch',
  isPrimary: true,
  ctrlKey: false,
  shiftKey: false,
  altKey: false,
  metaKey: false,
});

/** What a TouchEvent says. isDown: the finger is still on the screen. */
const touchProperties = (element, x, y, isDown) => {
  const touches = [{ identifier: 1, target: element, clientX: x, clientY: y, pageX: x, pageY: y }];
  const remaining = isDown ? touches : [];
  return { touches: remaining, targetTouches: remaining, changedTouches: touches };
};

const touchDialog = element => {
  if (!isDialogField(element)) {
    pressDialogButton(element);
    return;
  }
  isTouched = true;
  actForPerson(() => moveFocus(element));
};

const press = (element, x, y) => {
  pressedElement = element;
  fire(element, 'pointerdown', eventPropertiesAt(x, y));
  const accepted = fire(element, 'touchstart', touchProperties(element, x, y, true));
  if (!accepted) return true;
  for (let node = element; node; node = node.parentElement) {
    if (node.style?.touchAction === 'none') return true;
  }
  return false;
};

/** The finger has scrolled the page: it was no tap. */
const cancel = (x, y) => {
  const element = pressedElement;
  pressedElement = null;
  if (!element) return;
  fire(element, 'pointercancel', eventPropertiesAt(x, y));
  fire(element, 'touchcancel', touchProperties(element, x, y, false));
};

const release = (element, x, y) => {
  pressedElement = null;
  isTouched = true;
  const point = eventPropertiesAt(x, y);
  fire(element, 'pointerup', point);
  if (!fire(element, 'touchend', touchProperties(element, x, y, false))) return;
  fire(element, 'mousedown', point);
  fire(element, 'mouseup', point);
  click(element, point);
};

/** Hook pointerEvent */
export const receivePointer = (kind, number, x, y) => {
  // A map may have replaced the original tile during a drag. Keep dispatching to the
  // original target so that pointer and touch events describe a single gesture.
  const element = kind === 'down' || isDialogOpen() ? elementWithNumber(number) : pressedElement;
  if (isDialogOpen()) {
    // The page behind the dialog feels nothing.
    if (kind === 'up' && element && isDialogControl(element)) touchDialog(element);
  } else if (!element) {
    if (kind === 'up') moveFocus(null);
  } else if (kind === 'down') {
    return press(element, x, y);
  } else if (kind === 'move') {
    fire(element, 'pointermove', eventPropertiesAt(x, y));
    return !fire(element, 'touchmove', touchProperties(element, x, y, true));
  } else if (kind === 'end') {
    pressedElement = null;
    isTouched = true;
    fire(element, 'pointerup', { ...eventPropertiesAt(x, y), buttons: 0 });
    fire(element, 'touchend', touchProperties(element, x, y, false));
  } else if (kind === 'cancel') {
    cancel(x, y);
  } else {
    actForPerson(() => release(element, x, y));
  }
};
