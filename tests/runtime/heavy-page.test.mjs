// SPDX-License-Identifier: MIT
//
// Pages that ask too much of a small computer. In a car the whole unit suffers if the browser does
// not cope with them.
import assert from 'node:assert/strict';
import { describe, test } from 'node:test';
import { visit } from './helpers/browser.mjs';
import { startRuntime } from './helpers/runtime.mjs';

const PRESS_HOME = 'press:115,30,900';
const START_PAGE = /^open app:\/\/local\/home\.html$/m;

const callsOf = (page, name) =>
  page.calls.filter(([called]) => called === name).map(([, ...args]) => args);

describe('a page that never comes to an end', { concurrency: 2 }, () => {
  // The finger comes when the script has begun: the step "press" does not wait for the engine.
  test('is left at once with a finger on Home', async () => {
    const html = `<!doctype html><p>text</p>
      <script>setTimeout(() => { for (;;); }, 1000)</script>`;
    const started = Date.now();
    const { log } = await visit(html, { steps: [PRESS_HOME, 'wait:300'] });
    assert.match(log, START_PAGE);
    assert.ok(Date.now() - started < 10000, `${Date.now() - started} ms`);
  });

  test('is left at once, too, if its promises never end', async () => {
    const html = `<!doctype html><p>text</p><script>
      const again = () => Promise.resolve().then(again);
      setTimeout(again, 1000);</script>`;
    const { log } = await visit(html, { steps: [PRESS_HOME, 'wait:300'] });
    assert.match(log, START_PAGE);
  });

  test('that fills the memory is given up, and the browser goes on', async () => {
    const html = `<!doctype html><p>text</p><script>
      const all = [];
      setInterval(() => { for (let i = 0; i < 20000; i++) all.push({ i, text: 'x' + i }); }, 5);
      </script>`;
    const { log } = await visit(html, { steps: ['wait:4000', 'tap:115,30', 'wait:500'] });
    assert.match(log, /needs too much memory: it is given up/);
    assert.match(log, START_PAGE);
  });
});

describe('the scripts of a page', () => {
  const html = `<p id=text>text</p><style>p { color: red }</style><script>
    setInterval(() => console.log('tick'), 100);
    addEventListener('click', () => console.log('click'));</script>`;

  const start = async layoutIsHopeless => {
    const page = await startRuntime('https://example.org/', html);
    await page.advance(100);
    page.hooks.stopPageScripts(layoutIsHopeless);
    await page.advance(1000);
    return page;
  };

  test('can be stopped; the page stays and a dialog tells why', async () => {
    const page = await start(false);
    assert.deepEqual(page.log, ['tick']); // from before
    const [shown] = callsOf(page, 'setDocument').at(-1);
    assert.match(shown, /too much for the car/);
    assert.match(shown, /its scripts have been stopped/);
    assert.match(shown, />text</);
    assert.equal(callsOf(page, 'showStyleSheets').at(-1)[0].length, 2);
  });

  test('are stopped and its styles left out if its layout does not end', async () => {
    const page = await start(true);
    const [shown] = callsOf(page, 'setDocument').at(-1);
    assert.match(shown, /without its design/);
    assert.equal(callsOf(page, 'showStyleSheets').at(-1)[0].length, 1);
  });
});

describe('the layout', { concurrency: 2 }, () => {
  test('of boxes in boxes in boxes takes no longer with every one', async () => {
    const DEPTH = 40;
    const inside = '<div class=box><div class=row>'.repeat(DEPTH) + 'x';
    const html = `<!doctype html><style>
        .box { display: flex; flex-direction: column } .row { display: grid } </style>${inside}
      <script>document.body.offsetHeight; console.log('ready');</script>`;
    const { pageLog, log } = await visit(html, { steps: ['wait:300'] });
    assert.deepEqual(pageLog, ['ready'], log);
  });

  test('of a page that hides itself is empty, and a finger may move there', async () => {
    const html = `<!doctype html><style>html { display: none }</style><p>text</p>`;
    const { log } = await visit(html, { steps: ['drag:300,700,300,200', 'tap:300,300', 'stats'] });
    assert.match(log, /page \d+ px/);
  });

  test('makes one box of many spaces, but keeps them where they count', async () => {
    const html = `<!doctype html><style>* { margin: 0; font: 20px monospace }</style>
      <p id=a>one \n \t two</p><p id=b>one two</p><pre id=c>one \n \t two</pre>
      <p id=d style="white-space: pre-line">one \n \t two</p>
      <p><span id=e>one   </span></p><p style="white-space: pre-wrap"><span id=f>one   </span></p>
      <script>
        const width = element => element.getBoundingClientRect().width;
        const height = element => element.getBoundingClientRect().height;
        console.log(height(a) === height(b), height(c) === 2 * height(b),
          height(d) === 2 * height(b), width(f) > width(e));
        a.style.whiteSpace = 'pre';
        console.log(height(a) === 2 * height(b));
      </script>`;
    const { pageLog, log } = await visit(html);
    assert.deepEqual(pageLog, ['true true true true', 'true'], log);
  });
});

describe('style sheets', () => {
  test('count in their order, whatever happens to them', async () => {
    const html = `<!doctype html><style id=a>#box { width: 10px }</style>
      <link id=link rel=stylesheet href=/sheet.css media=print>
      <style id=b>#box { width: 20px; height: 5px } @media (max-width: 1px) { #box { width: 1px } }
      </style><div id=box></div><script>
        const tell = what => console.log(what, box.offsetWidth, box.offsetHeight);
        addEventListener('load', () => {
          tell('two sheets');
          document.head.append(a);
          tell('the first one last');
          a.textContent = '#box { width: 30px }';
          tell('another text');
          link.media = 'all';
          tell('a sheet between them');
          a.remove();
          tell('one less');
          b.remove();
          tell('only the link');
          document.head.prepend(b);
          tell('one back, in front');
        });
      </script>`;
    const { pageLog, log } = await visit(html, {
      files: { '/sheet.css': '#box { width: 40px; height: 7px } .none { color: red }' },
    });
    assert.deepEqual(
      pageLog,
      [
        'two sheets 20 5',
        'the first one last 10 5',
        'another text 30 5',
        'a sheet between them 30 5',
        'one less 20 5',
        'only the link 40 7',
        'one back, in front 40 7',
      ],
      log,
    );
  });

  test('may have layers that come in another order later', async () => {
    const html = `<!doctype html><style id=a>@layer one { p { width: 10px } }</style>
      <style id=b>@layer two { p { width: 20px } }</style><p id=box>x</p><script>
        console.log(box.offsetWidth);
        document.head.append(a);
        console.log(box.offsetWidth);
      </script>`;
    const { pageLog, log } = await visit(html);
    assert.deepEqual(pageLog, ['20', '10'], log);
  });
});
