// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { visit } from './helpers/browser.mjs';

test('classic blob worker has a private global and receives a snapshot after revocation', async () => {
  const { pageLog, log } = await visit(
    `<script>
    const code = "onmessage = async e => { await 0; postMessage([e.data.x,typeof document,typeof __native,typeof parentValue]) }";
    const url=URL.createObjectURL(new Blob([code],{type:'text/javascript'}));
    const worker=new Worker(url);
    window.parentValue='private';
    URL.revokeObjectURL(url);
    worker.onerror=()=>console.log('failed');
    worker.onmessage=e=>{console.log(...e.data);worker.terminate()};
    const d={x:41};worker.postMessage(d);d.x=42;
    fetch(url).catch(()=>console.log('revoked'));
  </script>`,
    { steps: ['wait:180'] },
  );
  assert.deepEqual(pageLog, ['revoked', '41 undefined undefined undefined'], log);
});

test('a runaway worker is stopped and a replacement can run', async () => {
  const { pageLog, log } = await visit(
    `<script>
   const start = code=>new Worker(URL.createObjectURL(new Blob([code])));
   const stuck=start("for(;;){}");
   const paused=start("onmessage = () => postMessage(1)");
   stuck.onerror=()=>{console.log('stopped');start("postMessage(42)").onmessage=e=>console.log(e.data)};
 </script>`,
    { steps: ['wait:3000'] },
  );
  assert.deepEqual(pageLog, ['stopped', '42'], log);
});

test('worker messages copy typed arrays, preserve cycles and detach transferred buffers', async () => {
  const { pageLog, log } = await visit(
    `<script>
   const code = "onmessage=({data})=>{data.bytes[0]++;postMessage(data,[data.bytes.buffer]);postMessage(data.bytes.byteLength)}";
   const worker = new Worker(URL.createObjectURL(new Blob([code])));
   const obj={bytes:new Uint8Array([39,9])};obj.self=obj;
   worker.onmessage=({data})=>{
      if(typeof data==='number') console.log('sender',data);
      else console.log(data.self===data,data.bytes instanceof Uint8Array,...data.bytes);
   };
   worker.onerror=()=>console.log('failed');
   worker.postMessage(obj,[obj.bytes.buffer]);
   console.log('detached',obj.bytes.byteLength);
 </script>`,
    { steps: ['wait:170'] },
  );
  assert.deepEqual(pageLog, ['detached 0', 'true true 40 9', 'sender 0'], log);
});

test('same-origin classic worker waits for its script and rejects other origins and HTML', async () => {
  const { pageLog, log } = await visit(
    `<script>
    const w=new Worker('/worker.js');w.onmessage=e=>console.log(e.data);w.postMessage(7);
    try{new Worker('https://example.org/foreign.js')} catch(e){console.log(e.name)}
    const invalid = new Worker('/wrong');invalid.onerror=()=>console.log('bad mime');
 </script>`,
    {
      files: { '/worker.js': 'onmessage=e=>postMessage(e.data*3)', '/wrong': 'postMessage(43)' },
      steps: ['wait:270'],
    },
  );
  assert.deepEqual(pageLog.sort(), ['21', 'SecurityError', 'bad mime'], log);
});

/** Runs the code in a worker, sends it 21 and returns what the page then logs. */
const askWorker = async (code, { wait = 400 } = {}) => {
  const { pageLog } = await visit(
    `<script>
      const code = ${JSON.stringify(code)};
      const worker = new Worker(URL.createObjectURL(new Blob([code])));
      worker.onmessage = e => console.log(e.data);
      worker.onerror = e => console.log('error', e.message);
      worker.postMessage(21);
    </script>`,
    { steps: [`wait:${wait}`] },
  );
  return pageLog;
};

test('a worker finds what ordinary scripts expect around them', async () => {
  const answer = 'onmessage = e => postMessage(e.data * 2);';
  const cases = {
    timers: 'onmessage = e => setTimeout(value => postMessage(value * 2), 5, e.data)',
    interval: `let n = 0;
      const id = setInterval(() => { if (++n === 3) { clearInterval(id); postMessage(42); } }, 10)`,
    text: `const text = new TextDecoder().decode(new TextEncoder().encode('4\u20ac2'));
      onmessage = () => postMessage(+text.replace('\u20ac', ''))`,
    place: `if (!(self instanceof WorkerGlobalScope) || !location.href.startsWith('blob:')) throw 1;
      if (!navigator.userAgent || typeof importScripts !== 'function') throw 2; ${answer}`,
    clock: `if (!(performance.now() >= 0)) throw 1; ${answer}`,
    listener: `addEventListener('message', { handleEvent: e => postMessage(e.data * 2) })`,
    close: 'onmessage = e => { postMessage(e.data * 2); close(); }',
    work: `onmessage = e => { const end = Date.now() + 100; while (Date.now() < end); postMessage(42); }`,
  };
  const entries = Object.entries(cases);
  const answers = await Promise.all(entries.map(([, code]) => askWorker(code)));
  const byName = Object.fromEntries(entries.map(([name], i) => [name, answers[i]]));
  assert.deepEqual(byName, Object.fromEntries(entries.map(([name]) => [name, ['42']])));
});

test('the page hears of an error in a worker, which lives on; its console is in the log', async () => {
  assert.deepEqual(
    await askWorker(
      `onmessage = () => { setTimeout(() => postMessage('alive'), 5); throw Error('no') }`,
    ),
    ['error no', 'alive'],
  );
  assert.deepEqual(await askWorker(`setTimeout(() => postMessage('alive'), 5); undefinedName()`), [
    'error undefinedName is not defined',
    'alive',
  ]);
  const { log } = await visit(
    `<script>new Worker(URL.createObjectURL(new Blob(["console.log('hello', { a: 1 })"])))</script>`,
  );
  assert.match(log, /\[page worker\] hello {"a":1}/);
});
