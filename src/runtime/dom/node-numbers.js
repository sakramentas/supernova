// SPDX-License-Identifier: MIT
//
// The engine knows an element by a number: the attribute data-n in the HTML that it is given. An
// element keeps its number as long as it lives.

const NUMBER = Symbol('node number');

let lastNumber = 0;

/** @type {Map<number, Element>} The elements of the document as it was rendered last */
let rendered = new Map();

/** The element's number; it gets one if it has none. */
export const numberOf = element => (element[NUMBER] ||= ++lastNumber);

/** The element's number, or 0 if it has never been rendered. */
export const existingNumberOf = element => element[NUMBER] || 0;

/** A new rendering begins: elements that are no longer in the document are forgotten. */
export const beginRendering = () => {
  rendered = new Map();
};

/** Returns the number under which the element is about to be rendered. */
export const registerElement = element => {
  const number = numberOf(element);
  rendered.set(number, element);
  return number;
};

/** @returns {Element | undefined} */
export const elementWithNumber = number => rendered.get(number);
