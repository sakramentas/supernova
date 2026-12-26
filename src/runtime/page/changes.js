// SPDX-License-Identifier: MIT
//
// Notes down that the document has changed, so that it is rendered again.
//
// build.mjs adds lines to linkedom that write to the global `__change`. It has to exist before
// linkedom creates its first document, therefore main.js imports this module first.

/**
 * dirty: the document is not what is on the screen.
 * added: <script> and <link> elements that came into the document and have not been looked at.
 */
export const changes = { dirty: false, added: [] };

globalThis.__change = changes;

/** For changes that linkedom cannot see, such as the focus or a dialog of ours. */
export const markChanged = () => {
  changes.dirty = true;
};
