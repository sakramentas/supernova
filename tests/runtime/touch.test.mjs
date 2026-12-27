// SPDX-License-Identifier: MIT
//
// Who gets the finger: the page, or the browser that scrolls it.
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { visit } from './helpers/browser.mjs';

const LONG_PAGE = `<meta name=viewport content="width=device-width">
  <div id=box style="height:3000px">long</div>
  <script>setTimeout(() => console.log(scrollY > 100), 1500)</script>`;

/** Whether a swipe scrolls the page although this code of the page calls preventDefault(). */
const scrollsWith = async listener => {
  const { pageLog, log } = await visit(`${LONG_PAGE}<script>${listener}</script>`, {
    steps: ['drag:370,700,370,300', 'wait:1500'],
  });
  assert.equal(pageLog.length, 1, log);
  return pageLog[0] === 'true';
};

test('a page cannot stop scrolling by accident, as in every browser', async () => {
  const stop = 'e => e.preventDefault()';
  const listeners = [
    `document.addEventListener('touchstart', ${stop})`,
    `document.addEventListener('touchmove', ${stop})`,
    `document.body.addEventListener('touchmove', ${stop})`,
    `document.body.setAttribute('ontouchmove', 'return false')`,
    `box.addEventListener('touchmove', ${stop}, { passive: true })`,
  ];
  assert.deepEqual(await Promise.all(listeners.map(scrollsWith)), [true, true, true, true, true]);
});

test('a page that means it keeps the finger for itself', async () => {
  const stop = 'e => e.preventDefault()';
  const listeners = [
    `document.addEventListener('touchmove', ${stop}, { passive: false })`,
    `box.addEventListener('touchmove', ${stop})`,
    `box.style.touchAction = 'none'`,
  ];
  assert.deepEqual(await Promise.all(listeners.map(scrollsWith)), [false, false, false]);
});

test('a pull from the upper edge brings the hidden toolbar back, even over a map or a game', async () => {
  const hideToolbar = 'tap:717,32';
  const reload = 'tap:585,32';
  const page = `<div style="height:800px;touch-action:none">map</div>
    <script>console.log('loaded')</script>`;
  const visitAsApp = steps =>
    visit(page, {
      asSiteApp: true,
      steps: [hideToolbar, 'wait:4000', ...steps, 'wait:300', reload, 'wait:800'],
    });
  const [pulled, dragged] = await Promise.all([
    visitAsApp(['drag:370,10,370,200']),
    visitAsApp(['drag:370,300,370,500']),
  ]);
  assert.deepEqual(pulled.pageLog, ['loaded', 'loaded'], pulled.log);
  assert.deepEqual(dragged.pageLog, ['loaded'], dragged.log);
});
