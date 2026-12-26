// SPDX-License-Identifier: MIT

/** For text and for attribute values in double quotes. */
export const escapeHtml = text => {
  if (!/[&<"]/.test(text)) return text; // most texts, and the test is cheap
  return text.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/"/g, '&quot;');
};
