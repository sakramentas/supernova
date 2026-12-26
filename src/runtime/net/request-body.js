// SPDX-License-Identifier: MIT
import { Blob, toArrayBuffer } from './blob.js';
import { encodeMultipart, FormData } from './form-data.js';
import { URLSearchParams } from './url.js';

const contentTypeOf = body => {
  if (typeof body === 'string') return 'text/plain;charset=UTF-8';
  if (body instanceof URLSearchParams) return 'application/x-www-form-urlencoded;charset=UTF-8';
  if (body instanceof Blob) return body.type;
  return '';
};

/**
 * The bytes that a request sends, or null. Adds the Content-Type that belongs to them, unless the
 * page has given one. A form always gets ours, because only we know the boundary in it.
 */
export const encodeRequestBody = (body, headers) => {
  if (body instanceof FormData) {
    const encoded = encodeMultipart(body);
    headers.set('content-type', encoded.type);
    return toArrayBuffer(encoded);
  }
  const type = contentTypeOf(body);
  if (type && !headers.has('content-type')) headers.set('content-type', type);
  return toArrayBuffer(body);
};
