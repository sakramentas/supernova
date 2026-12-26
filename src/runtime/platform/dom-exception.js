// SPDX-License-Identifier: MIT

/** An error with one of the names that the web's standards define, such as "AbortError". */
export const createDomException = (name, message) => {
  try {
    return new globalThis.DOMException(message, name);
  } catch {
    return Object.assign(new Error(message), { name });
  }
};
