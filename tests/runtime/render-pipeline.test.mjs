// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { visit } from './helpers/browser.mjs';

const env = { TRACE_RENDER: '1', VERIFY_PAINT: '1' };

test('responsive images share a decode and each finish once', async () => {
  // Lossless solid red, 12x8 and 18x8.
  const narrow = 'data:image/webp;base64,UklGRhwAAABXRUJQVlA4TA8AAAAvC8ABAAcQ/Y/+ByKi/wEA';
  const wide = 'data:image/webp;base64,UklGRhwAAABXRUJQVlA4TA8AAAAvEcABAAcQ/Y/+ByKi/wEA';
  const { pageLog, log } = await visit(`
    <picture>
      <source type="image/avif" srcset="bad.avif">
      <source media="(max-aspect-ratio: 1/2)" srcset="${narrow}">
      <source type="image/webp" sizes="100vw" srcset="${narrow} 400w, ${wide} 800w">
      <img id="a" src="bad.jpg">
    </picture>
    <img id="b" src="${wide}">
    <img id="c" src="data:image/webp;base64,UklGRg==">
    <script>
    for (const img of document.querySelectorAll('img')) {
      for (const type of ['load','error']) img.addEventListener(type, () =>
        console.log(img.id,type,img.complete,img.naturalWidth,img.naturalHeight));
    }
    </script>`);
  assert.deepEqual(
    pageLog.sort(),
    ['a load true 18 8', 'b load true 18 8', 'c error true 0 0'],
    log,
  );
  assert.doesNotMatch(log, /fetch .*bad\.(avif|jpg)/);
});

test('one update for repeated text edits, then a full snapshot for a new subtree', async () => {
  const { pageLog, log } = await visit(
    `
    <div id="total">123</div>
    <script>
      const total = document.querySelector('#total');
      const width = () => total.getBoundingClientRect().width;
      width();
      for(let i = 0; i < 100; i++) total.textContent = String(i + 200);
      width();
      console.log(total.textContent);
      total.innerHTML = '<span>new value</span>';
      width();
      console.log(total.firstChild.localName, total.textContent);
    </script>`,
    { env, steps: ['stats'] },
  );
  assert.deepEqual(pageLog, ['299', 'span new value'], log);
  assert.match(log, /\[render\] snapshots=\d+ words=1 /, log);
});

test('sticky and fixed controls stay on top, paint matches a fresh frame', async () => {
  const { pageLog, log } = await visit(
    `
    <style>
    body{margin:0}
    header,footer{background:#ffee88;height:60px;width:100%}
    header{position:sticky;top:0;z-index:10}
    footer{position:fixed;bottom:0;z-index:11}
    section{height:120px;background:#556688;border-bottom:3px solid #222}
    </style>
    <header>title</header>${'<section>body</section>'.repeat(32)}<footer>menu</footer>
    <script>
      for (const el of document.querySelectorAll('header,footer'))
        el.addEventListener('click',()=>console.log(el.localName,el.getBoundingClientRect().top,window.scrollY > 0));
      setTimeout(()=>window.scrollTo(0,421),25);
    </script>`,
    { env, steps: ['wait:240', 'tap:120,102', 'tap:120,816', 'stats'] },
  );
  assert.deepEqual(pageLog, ['header 0 true', 'footer 732 true'], log);
  assert.match(log, /\[verify\]/);
  assert.doesNotMatch(log, / [1-9]\d* lines wrong/);
});

test('a map can claim a drag on its first touchmove without scrolling the document', async () => {
  const { pageLog, log } = await visit(
    `
    <div id="map" style="height:3000px">map</div>
    <script>
      const map=document.querySelector('#map');
      let moves=0;
      map.addEventListener('touchmove',e=>{e.preventDefault(); moves++;});
      map.addEventListener('touchend',()=> console.log(moves>1, window.scrollY));
      map.addEventListener('click',()=> console.log('unexpected click'));
    </script>`,
    { steps: ['wait:220', 'drag:420,400,100,250', 'wait:150'] },
  );
  assert.deepEqual(pageLog, ['true 0'], log);
});

test('animation callbacks can cancel a peer and enqueue work for the next frame', async () => {
  const { pageLog, log } = await visit(`<script>
    requestAnimationFrame(t=>{
      cancelAnimationFrame(skip);
      requestAnimationFrame(next=> console.log(next>t));
      console.log('first');
    });
    const skip=requestAnimationFrame(()=>console.log('unexpected frame'));
    for(let i=0;i<500;i++) clearTimeout(setTimeout(()=>console.log('unexpected timer'),60000));
    </script>`);
  assert.deepEqual(pageLog, ['first', 'true'], log);
});

test('XPath and detached HTML documents', async () => {
  const { pageLog, log } = await visit(`<div>first</div><div>second</div><script>
    const doc=document.implementation.createHTMLDocument('sandbox');
    console.log(doc.title,!!doc.body);
    const nodes=document.evaluate('//div',document,null,XPathResult.ORDERED_NODE_SNAPSHOT_TYPE,null);
    console.log(nodes.snapshotLength,nodes.snapshotItem(1).textContent);
    </script>`);
  assert.deepEqual(pageLog, ['sandbox true', '2 second'], log);
});

test('absolute pixel moves keep the tree and update hit testing, mixed edits rebuild', async () => {
  const { pageLog, log } = await visit(
    `
    <div id="pane" style="position:absolute;left:5px;top:10px;height:120px;width:200px;background:red">start</div>
    <script>
      const pane=document.getElementById('pane');
      const read=()=>console.log(pane.getBoundingClientRect().left,pane.getBoundingClientRect().top);
      read();
      pane.style.left='130px';pane.style.top='210px';pane.style.left='150px';read();
      pane.addEventListener('click',()=>{
        console.log('hit');
        pane.style.left='50px';pane.style.background='orange';read();
      });
    </script>`,
    { env, steps: ['tap:190,310', 'stats'] },
  );
  assert.deepEqual(pageLog, ['5 10', '150 210', 'hit', '50 210'], log);
  assert.match(log, /\[render\].*moves=1/, log);
  assert.doesNotMatch(log, / [1-9]\d* lines wrong/);
});

test('an open menu and a wide shadow of a fixed bar are painted whole', async () => {
  const bar = 'position:sticky;top:0;z-index:5;height:50px;background:#263;color:#fff';
  const rows = `<script>
    for (let i = 0; i < 60; i++) document.body.insertAdjacentHTML('beforeend', '<p>Row ' + i);
  </script>`;
  const pages = [
    `<header style="${bar}">Menu
       <div style="position:absolute;top:50px;left:20px;width:300px;height:180px;background:#fff">
         open</div></header>${rows}`,
    `<header style="${bar};box-shadow:0 20px 30px #000">Shadow</header>${rows}`,
    `<header style="${bar}">High menu
       <div style="position:absolute;top:50px;left:0;width:300px;height:500px;background:#fff">
         open</div></header>${rows}`,
  ];
  const visits = pages.map(page =>
    visit(page, { env, steps: ['drag:370,700,370,300', 'wait:300', 'drag:370,700,370,650'] }),
  );
  for (const { log } of await Promise.all(visits)) {
    assert.match(log, / 0 lines wrong/);
    // One line may differ where two parts of the page meet; a menu that is cut off has many.
    assert.doesNotMatch(log, / ([2-9]|\d\d+) lines wrong/);
  }
});
