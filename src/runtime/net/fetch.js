// SPDX-License-Identifier: MIT
import { absoluteUrl } from './addresses.js';
import { Headers } from './headers.js';
import { encodeRequestBody } from './request-body.js';
import { request as sendRequest } from './requests.js';
import { Request, Response } from './response.js';

const rejectWhenAborted = signal =>
  new Promise((_, reject) => {
    signal.addEventListener('abort', () => reject(signal.reason));
  });

/**
 * An aborted request goes on in the background, only its answer is thrown away: the host has no
 * way to stop one.
 */
export const fetch = async (input, options = {}) => {
  const request = new Request(input, options);
  const { signal } = request;
  if (signal?.aborted) throw signal.reason;

  const headers = new Headers(request.headers);
  const body = encodeRequestBody(request.body, headers);
  const url = absoluteUrl(request.url);
  const answer = sendRequest(request.method.toUpperCase(), url, headers._toLines(), body, false);
  const {
    status,
    headers: lines,
    body: bytes,
  } = await (signal ? Promise.race([answer, rejectWhenAborted(signal)]) : answer);
  return new Response(bytes, { status, headers: lines, url });
};
