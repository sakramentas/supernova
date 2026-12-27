// SPDX-License-Identifier: MIT
//
// Where elements are and how large. The engine does the layout; asking it makes it lay out the
// document first if something has changed, so a page that measures while it changes is slow.
import { native } from '../native.js';
import { page } from '../page/state.js';
import { renderIfChanged } from '../page/render.js';
import { defineMembers } from './define.js';
import { existingNumberOf } from './node-numbers.js';

export const viewportWidth = () => native.viewport()[0];
export const viewportHeight = () => native.viewport()[1];
export const scrollTop = () => native.viewport()[2];
const documentHeight = () => native.viewport()[3];

/** The element's place in the window. All zero if it is not shown. */
export const boundsOf = element => {
  // An element gets its number when it is rendered for the first time.
  if (!existingNumberOf(element) && element.isConnected) renderIfChanged();
  const number = existingNumberOf(element);
  const [x, y, width, height] = (number && native.elementBox(number)) || [0, 0, 0, 0];
  return {
    x,
    y,
    left: x,
    top: y,
    width,
    height,
    right: x + width,
    bottom: y + height,
    toJSON() {
      return this;
    },
  };
};

const isRoot = element => element === page.document.documentElement;

/** Only the document scrolls. The members for the scrolling of other elements do nothing. */
const elementMembers = {
  getBoundingClientRect() {
    return boundsOf(this);
  },
  getClientRects() {
    return [boundsOf(this)];
  },
  get offsetParent() {
    return page.document.body;
  },
  get offsetLeft() {
    return Math.round(boundsOf(this).left);
  },
  get offsetTop() {
    return Math.round(boundsOf(this).top + scrollTop());
  },
  get offsetWidth() {
    return Math.round(boundsOf(this).width);
  },
  get offsetHeight() {
    return Math.round(boundsOf(this).height);
  },
  get clientWidth() {
    return Math.round(isRoot(this) ? viewportWidth() : boundsOf(this).width);
  },
  get clientHeight() {
    return Math.round(isRoot(this) ? viewportHeight() : boundsOf(this).height);
  },
  get scrollWidth() {
    return this.clientWidth;
  },
  get scrollHeight() {
    const isDocument = isRoot(this) || this === page.document.body;
    return Math.round(isDocument ? documentHeight() : boundsOf(this).height);
  },
  scrollLeft: 0,
  get scrollTop() {
    return isRoot(this) ? scrollTop() : 0;
  },
  set scrollTop(y) {
    if (isRoot(this)) native.scrollTo(y);
  },
  scrollTo() {},
  scrollIntoView() {
    native.scrollTo(boundsOf(this).top + scrollTop());
  },
};

export const installGeometry = () => {
  defineMembers(globalThis.Element.prototype, elementMembers);
};
