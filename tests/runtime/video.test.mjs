// SPDX-License-Identifier: MIT
//
// What a page hears of its video while it plays in the desktop program.
import assert from 'node:assert/strict';
import { describe, test } from 'node:test';
import { visit } from './helpers/browser.mjs';

const PAGE = `<!doctype html>
  <style>* { margin: 0 }</style>
  <video id=film src="app://local/demos/sample.mp4" controls width=640></video>
  <script>
    for (const type of ['play', 'playing', 'pause'])
      film.addEventListener(type, () => console.log(type, film.paused));
  </script>`;

const PLAY = 'tap:320,244'; // the middle of the film
const CALL = 'call:1';
const END_OF_CALL = 'call:0';

const eventsOf = async steps => {
  const { pageLog, log } = await visit(PAGE, { steps: ['wait:300', PLAY, 'wait:1200', ...steps] });
  assert.deepEqual(pageLog.slice(0, 2), ['play false', 'playing false'], log);
  return pageLog.slice(2);
};

describe('a call during a video', { concurrency: 2 }, () => {
  test('pauses it, and after the call it goes on', async () => {
    const events = await eventsOf([CALL, 'wait:600', END_OF_CALL, 'wait:600']);
    assert.deepEqual(events, ['pause true', 'play false', 'playing false']);
  });

  test('leaves it alone when somebody has paused it before', async () => {
    const events = await eventsOf([PLAY, 'wait:400', CALL, 'wait:400', END_OF_CALL, 'wait:600']);
    assert.deepEqual(events, ['pause true']);
  });
});
