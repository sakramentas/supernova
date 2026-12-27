// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { visit } from './helpers/browser.mjs';

test('the 2D surface retains pixels between frames, including clipped readback and alpha', async () => {
  const { pageLog, log } = await visit(
    `
  <canvas width="64" height="32"></canvas>
  <script>
   const el = document.querySelector('canvas'), g=el.getContext('2d');
   console.log(el.width,el.height,g===el.getContext('2d'));
   g.fillStyle='#ff3300';
   g.fillRect(0,0,64,32);
   const read = (x,y)=>console.log(...g.getImageData(x,y,1,1).data);
   read(1,1);
   g.save(); g.translate(4,4);g.clearRect(0,0,2,2);g.restore();
   read(4,4);
   read(0,0);
   g.putImageData(new ImageData(new Uint8ClampedArray([0,0,255,128]),1),0,0);
   console.log(...g.getImageData(-1,0,2,1).data);
   requestAnimationFrame(()=>{
      g.beginPath();g.arc(20,20,9,0,Math.PI*2);g.fillStyle='#00f';g.fill();
      read(20,20);
      requestAnimationFrame(()=>{el.width=64;read(20,20);console.log(g.fillStyle)});
   });
  </script>`,
    { steps: ['wait:120', 'stats'], env: { TRACE_RENDER: '1', VERIFY_PAINT: '1' } },
  );
  assert.deepEqual(
    pageLog,
    [
      '64 32 true',
      '255 51 0 255',
      '0 0 0 0',
      '255 51 0 255',
      '0 0 0 0 0 0 255 128',
      '0 0 255 255',
      '0 0 0 0',
      '#000000',
    ],
    log,
  );
  assert.doesNotMatch(log, / [1-9]\d* lines wrong/);
});
test('one page has a bounded surface budget and can release it by resizing', async () => {
  const { pageLog, log } = await visit(`<script>
   const a=document.createElement('canvas'), b=document.createElement('canvas');
   a.width=a.height=1024;
   console.log(!!a.getContext('2d'),b.getContext('2d'));
   a.width=a.height=16;
   console.log(!!b.getContext('2d'));
  </script>`);
  assert.deepEqual(pageLog, ['true null', 'true'], log);
});
