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
   a.width=1024;a.height=2048;
   console.log(!!a.getContext('2d'),b.getContext('2d'));
   a.width=a.height=16;
   console.log(!!b.getContext('2d'));
  </script>`);
  assert.deepEqual(pageLog, ['true null', 'true'], log);
});

test('a detached image can feed the canvas and paths survive text and image draws', async () => {
  const { pageLog, log } = await visit(
    `<canvas></canvas><script>
   const img=new Image();
   const ctx=document.querySelector('canvas').getContext('2d');
   img.onload=()=>{
    ctx.beginPath();ctx.rect(31,5,8,8);
    ctx.drawImage(img,0,0,12,8,0,0,24,16);
    ctx.font="bold 16px sans-serif";
    console.log(ctx.measureText("Road").width>10);
    ctx.fillText("Road",2,44);
    ctx.fillStyle="#00ff00";ctx.fill();
    console.log(...ctx.getImageData(10,6,1,1).data);
    console.log(...ctx.getImageData(33,8,1,1).data);
   };
   img.src="data:image/webp;base64,UklGRhwAAABXRUJQVlA4TA8AAAAvC8ABAAcQ/Y/+ByKi/wEA";
 </script>`,
    { steps: ['wait:130'] },
  );
  assert.deepEqual(pageLog, ['true', '255 0 0 255', '0 255 0 255'], log);
});
test('a network image prevents pixel reads, including through a second canvas', async () => {
  const { pageLog, log } = await visit(
    `<canvas id="one"></canvas><canvas id="two"></canvas><script>
   const a=document.getElementById('one'),b=document.getElementById('two');
   const img=new Image();
   img.onload=()=>{
     a.getContext('2d').drawImage(img,0,0);
     b.getContext('2d').drawImage(a,0,0);
     try { b.getContext('2d').getImageData(0,0,1,1) }catch(e){console.log(e.name)}
   };
   img.src='/tiny.webp';
 </script>`,
    {
      files: {
        '/tiny.webp': Buffer.from('UklGRhwAAABXRUJQVlA4TA8AAAAvC8ABAAcQ/Y/+ByKi/wEA', 'base64'),
      },
      steps: ['wait:180'],
    },
  );
  assert.deepEqual(pageLog, ['SecurityError'], log);
});

test('gradients, dashes, rounded shapes and the even-odd rule', async () => {
  const { pageLog, log } = await visit(
    `<canvas id=c width=100 height=100></canvas><script>
    const g = c.getContext('2d');
    const read = (x, y) => [...g.getImageData(x, y, 1, 1).data].join();
    const fresh = () => { c.width = 100; };

    const across = g.createLinearGradient(0, 0, 100, 0);
    across.addColorStop(0, '#f00');
    across.addColorStop(1, 'rgb(0, 0, 255)');
    g.fillStyle = across;
    g.fillRect(0, 0, 100, 100);
    const redness = x => {
      const [red, , blue] = g.getImageData(x, 50, 1, 1).data;
      return red - blue;
    };
    console.log('gradient', redness(0) > 240, Math.abs(redness(50)) < 12, redness(99) < -240);

    fresh();
    g.lineWidth = 10;
    g.setLineDash([20, 10, 5]);
    g.lineDashOffset = 0;
    console.log('dashes', g.getLineDash().join(), g.lineDashOffset);
    g.setLineDash([20, 20]);
    g.save();
    g.setLineDash([]);
    g.restore();
    g.moveTo(0, 50);
    g.lineTo(100, 50);
    g.stroke();
    console.log('dash and gap', read(10, 50), read(30, 50), read(50, 50));

    fresh();
    g.beginPath();
    g.rect(0, 0, 100, 100);
    g.rect(25, 25, 50, 50);
    g.fill('evenodd');
    console.log('hole', read(5, 5), read(50, 50));

    fresh();
    g.beginPath();
    g.roundRect(0, 0, 100, 100, 40);
    g.fill();
    console.log('round corner', read(2, 2), read(97, 97), read(50, 2), read(2, 50));

    fresh();
    g.beginPath();
    g.ellipse(50, 50, 40, 20, 0, 0, Math.PI);
    g.stroke();
    console.log('half an ellipse, no line from the corner', read(20, 20), read(50, 70) !== '0,0,0,0');

    g.fillStyle = null;
    g.lineCap = 'nonsense';
    console.log('kept', g.fillStyle, g.lineCap, g.createPattern());
    </script>`,
  );
  assert.deepEqual(
    pageLog,
    [
      'gradient true true true',
      'dashes 20,10,5,20,10,5 0',
      'dash and gap 0,0,0,255 0,0,0,0 0,0,0,255',
      'hole 0,0,0,255 0,0,0,0',
      'round corner 0,0,0,0 0,0,0,0 0,0,0,255 0,0,0,255',
      'half an ellipse, no line from the corner 0,0,0,0 true',
      'kept #000000 butt null',
    ],
    log,
  );
});
