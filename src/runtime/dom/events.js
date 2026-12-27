// SPDX-License-Identifier: MIT
//
// Sending events to the page. linkedom does the way through the document; it knows nothing of the
// window, of handlers in attributes (onclick="...") and of errors in listeners, which is what this
// module adds.
import { EventTarget } from 'linkedom';
import { logError } from '../platform/console.js';
import { markChanged } from '../page/changes.js';
import { isDialogControl } from '../page/dialogs.js';
import { page } from '../page/state.js';
import { isPassive } from './passive-listeners.js';

/** Holds the listeners of the window. The global object cannot be an EventTarget itself. */
export const windowTarget = new EventTarget();

/** Calls a function of the page. An error in it is reported as in a browser, and goes no further. */
export const runGuarded = (callback, ...args) => {
  if (page.scriptsAreStopped) return undefined;
  try {
    return callback(...args);
  } catch (error) {
    logError(error);
    fireAtWindow('error', { message: String(error), error });
  }
};

/** properties: what the event has beyond a plain Event, such as `key`. */
const createEvent = (type, properties = {}, bubbles = true) => {
  const event = new globalThis.Event(type, { bubbles, cancelable: true });
  for (const name in properties) {
    try {
      event[name] = properties[name];
    } catch {
      Object.defineProperty(event, name, { value: properties[name] });
    }
  }
  return event;
};

const runHandlerAttribute = (element, event) => {
  const code = element.getAttribute?.('on' + event.type);
  if (!code) return;
  runGuarded(() => {
    const answer = new Function('event', code).call(element, event);
    if (answer === false && !isPassive(event.type, element)) event.preventDefault();
  });
};

/** For <body onload="...">, whose event is the window's. */
export const runBodyLoadHandler = body => runHandlerAttribute(body, createEvent('load'));

/**
 * Sends an event to an element and, if it bubbles, on to the window. Returns false if the page has
 * prevented the default action.
 */
export const fire = (element, type, properties, bubbles = true) => {
  if (isDialogControl(element)) {
    markChanged();
    return true; // our own dialog is none of the page's business
  }
  const event = createEvent(type, properties, bubbles);
  runGuarded(() => element.dispatchEvent(event));

  for (let target = element; target && !event.cancelBubble; target = target.parentElement) {
    runHandlerAttribute(target, event);
    if (!bubbles) break;
  }
  if (bubbles && !event.cancelBubble) {
    const forWindow = createEvent(type, { ...properties, target: element });
    runGuarded(() => windowTarget.dispatchEvent(forWindow));
  }
  return !event.defaultPrevented;
};

/** Sends an event that belongs to the window alone, such as "load" or "popstate". */
export const fireAtWindow = (type, properties) => {
  const event = createEvent(type, properties, false);
  runGuarded(() => windowTarget.dispatchEvent(event));
  const handler = globalThis['on' + type];
  if (typeof handler === 'function') runGuarded(handler, event);
};

/**
 * Sends an event to an object of ours that is not an element, such as an XMLHttpRequest: first to
 * its listeners, then to the function in its property on<type>.
 */
export const fireAtObject = (object, type, properties) => {
  const event = createEvent(type, properties, false);
  runGuarded(() => object.dispatchEvent(event));
  const handler = object['on' + type];
  if (typeof handler === 'function') runGuarded(() => handler.call(object, event));
};
