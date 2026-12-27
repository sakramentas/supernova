// SPDX-License-Identifier: MIT
//
// Small sites that need what big ones need, opened and touched in the desktop program. Each page
// tells with console.log what it has seen.
import assert from 'node:assert/strict';
import { describe, test } from 'node:test';
import { browse, visit } from './helpers/browser.mjs';

/** A button of 200 x 60 px at the top of the page is touched there. */
const TAP_BUTTON = 'tap:100,94';

const BUTTON_STYLE = '<style>*{margin:0}button{display:block;width:200px;height:60px}</style>';

/** name, page, what its log is to be, { steps, files } as in visit() */
const logs = (name, html, expected, options) =>
  test(name, async () => {
    const { pageLog, log } = await visit(html, options);
    assert.deepEqual(
      pageLog.filter(line => !line.startsWith('import: ')),
      expected,
      log,
    );
  });

// Two at a time: every test starts a program.
describe('a page', { concurrency: 2 }, () => {
  describe('layout and scrolling', () => {
    logs(
      'main, address, details and search are blocks',
      `<!doctype html><style>* { margin: 0 }</style>
       <main>a</main><address>b</address><details>c</details><search>d</search><script>
         setTimeout(() => console.log(...[...document.body.children].slice(0, 4)
           .map(element => element.getBoundingClientRect().width)), 100);
       </script>`,
      ['748 748 748 748'],
    );

    logs(
      'what document.write brings stays in the order of the calls, and its scripts run',
      `<!doctype html><p>a</p><script>
         for (const word of ['b', 'c', 'd']) document.write('<p>' + word + '</p>');
         document.write('<script>console.log("written")<\\/script>', '<p>e</p>');
       </script><p>f</p><script>
         document.write('<p>g</p>');
         setTimeout(() => console.log(...[...document.querySelectorAll('p')].map(p => p.textContent)), 100);
       </script>`,
      ['written', 'a b c d e f g'],
    );

    logs(
      'an element with position: fixed keeps its place, and the page hears of the scrolling once',
      `<!doctype html><style>* { margin: 0 }</style>
       <p id=bar style="position: fixed; top: 10px; height: 40px">bar</p>
       <p id=text style="padding-top: 300px">text</p><p style="height: 5000px">long</p><script>
         addEventListener('scroll', () => console.log(
           scrollY, bar.getBoundingClientRect().top, text.getBoundingClientRect().top));
         setTimeout(() => scrollTo(0, 500), 100);
       </script>`,
      ['500 10 -500'],
      { steps: ['wait:300'] },
    );

    logs(
      'words in a text and rows of a table have a place and a size',
      `<!doctype html><style>* { margin: 0 } td { width: 50px; height: 30px; padding: 0 }</style>
       <p style="font-size: 20px; padding-left: 40px">
         <a id=link>word</a> and <span id=long>${'a long text '.repeat(12)}</span></p>
       <table cellspacing=0 style="position: absolute; top: 200px"><tr><td>a<td>b
       <tr id=row><td>c<td>d</table><script>
         setTimeout(() => {
           const word = link.getBoundingClientRect();
           const lines = long.getBoundingClientRect();
           const { x, y, width, height } = row.getBoundingClientRect();
           console.log(word.x, word.width > 40 && word.width < 60, lines.x,
             lines.height > 1.5 * word.height, x, y, width, height);
         }, 100);
       </script>`,
      ['40 true 40 true 0 230 100 30'],
    );

    logs(
      'a hyphen that only says where to break a word takes no room',
      `<!doctype html><span id=a>car</span><br><span id=b>c&shy;a&shy;r</span><script>
         setTimeout(() => console.log(a.offsetWidth === b.offsetWidth, a.offsetWidth > 10), 100);
       </script>`,
      ['true true'],
    );
  });

  describe('forms', () => {
    // React keeps a field like this one: it knows only values that were set through the property
    // of the class, and believes an "input" event only if the value is another one.
    logs(
      'a field that a library watches gets what a person types',
      `<!doctype html><style>*{margin:0}</style>
       <form id=f><input id=i name=who style="display:block;height:60px;width:400px">
         <button style="display:block;height:60px;width:200px">ok</button></form>
       <script>
         const own = Object.getOwnPropertyDescriptor(HTMLInputElement.prototype, 'value');
         let known = i.value;
         Object.defineProperty(i, 'value', {
           configurable: true,
           get() { return own.get.call(this); },
           set(value) { known = '' + value; own.set.call(this, value); },
         });
         let state = '';
         i.addEventListener('input', () => {
           const { value } = i;
           if (value !== known) { known = value; state = value; }
           i.value = state;
         });
         f.addEventListener('submit', event => {
           event.preventDefault();
           console.log(state, f.elements.namedItem('who').value, new FormData(f).get('who'),
             f.elements.length, 'oninput' in document);
         });
       </script>`,
      ['ana ana ana 2 true'],
      { steps: [TAP_BUTTON, 'type:ana', 'tap:34,506', 'wait:200', 'tap:100,154', 'wait:300'] },
    );

    logs(
      'the keyboard opens for a field that a script has given the focus before',
      `<!doctype html><style>*{margin:0}</style>
       <input id=i style="display:block;height:60px;width:400px">
       <script>
         i.focus();
         i.oninput = () => console.log(i.value);
       </script>`,
      ['a'],
      { steps: [TAP_BUTTON, 'type:a', 'wait:200'] },
    );

    logs(
      'reset() brings back what a field held at first',
      `<!doctype html><form id=f><input id=i value=first></form>
       <script>i.value = 'other'; f.reset(); console.log(i.value);</script>`,
      ['first'],
    );
  });

  describe('scripts', () => {
    logs(
      'modules: preloaded, imported, and imported later',
      `<!doctype html><link rel=modulepreload href=/a.mjs>
       <script type=module>
         import { a } from '/a.mjs';
         console.log(a, 'before');
         const later = await import('/b.mjs');
         console.log(later.b, later.default);
         import('/none.mjs').catch(error => console.log(error.name));
       </script>`,
      ['a before', 'ab 7', 'TypeError'],
      {
        steps: ['wait:900'],
        files: {
          '/a.mjs': `export const a = 'a';`,
          '/b.mjs': `import { a } from './a.mjs'; export const b = a + 'b'; export default 7;`,
        },
      },
    );

    logs(
      'a preload for a module that is there already does no harm',
      `<!doctype html><script type=module src=/a.mjs></script>
       <script>
         addEventListener('load', () => {
           const link = document.createElement('link');
           link.rel = 'modulepreload';
           link.href = '/a.mjs';
           link.onload = () => console.log('preloaded');
           document.head.append(link);
         });
       </script>`,
      ['module', 'preloaded'],
      { steps: ['wait:300'], files: { '/a.mjs': `console.log('module')` } },
    );

    logs(
      'a script that another one adds while the page starts is run',
      `<!doctype html>
       <script>
         const script = document.createElement('script');
         script.src = '/added.js';
         script.onload = () => console.log('loaded');
         document.head.append(script);
       </script>
       <script>console.log(document.body.offsetHeight === 0)</script>
       <script>console.log('last')</script>`,
      ['true', 'last', 'added', 'loaded'],
      { steps: ['wait:300'], files: { '/added.js': `console.log('added')` } },
    );
  });

  describe('the network', () => {
    logs(
      'a WebSocket fails like one on a day without a network',
      `<!doctype html><script>
         const socket = new WebSocket('wss://' + location.host + '/x');
         socket.onerror = () => console.log('error', socket.readyState);
         socket.onclose = event => console.log('close', event.code, event.wasClean);
       </script>`,
      ['error 3', 'close 1006 false'],
      { steps: ['wait:500'] },
    );

    logs(
      'an answer can be read piece by piece and a request aborted',
      `<!doctype html><script type=module>
         const response = await fetch('/say');
         const controller = new AbortController();
         const aborted = fetch('/slow', { signal: controller.signal }).catch(error => error.name);
         controller.abort();
         const decoder = new TextDecoder();
         const reader = response.body.getReader();
         let text = '';
         for (;;) {
           const { done, value } = await reader.read();
           if (done) break;
           text += decoder.decode(value, { stream: true });
         }
         console.log(text, await aborted);
       </script>`,
      ['ol\u00e1 AbortError'],
      { steps: ['wait:600'], files: { '/say': 'ol\u00e1' } },
    );
  });

  describe('dialogs of ours', () => {
    const CANCEL = 'tap:506,266';
    const YES = 'tap:632,266';

    logs(
      'confirm() says no at first and yes when the tap is repeated',
      `<!doctype html>${BUTTON_STYLE}<button id=b>x</button><script>
         b.onclick = () => console.log(confirm('Sure?') ? 'did it' : 'did not');
       </script>`,
      ['did not', 'did not', 'did it'],
      { steps: [TAP_BUTTON, 'wait:200', CANCEL, 'wait:200', TAP_BUTTON, 'wait:200', YES] },
    );

    logs(
      'a question without a tap is answered with no',
      `<!doctype html><script>
         console.log(confirm('Sure?'), prompt('Name?'), alert('hi'));
       </script>`,
      ['false null undefined'],
      { steps: ['wait:300'] },
    );
  });

  describe('layout', () => {
    logs(
      'sizes and places of elements',
      `<!doctype html>
       <style>
         * { margin: 0 }
         #outer { position: relative; height: 200px }
         #fill { position: absolute; inset: 0; display: flex; align-items: flex-end }
         #half { height: 50%; width: 10px }
         #ratio { aspect-ratio: 2/1; width: 100px }
         #grid { display: grid; place-items: center; height: 100px; width: 100px }
         #middle { width: 20px; height: 20px }
         #right { text-align: right; width: 200px }
         #label { display: inline-block; padding: 10px 30px }
       </style>
       <div id=outer><div id=fill><div id=half></div></div></div>
       <div id=ratio></div>
       <div id=grid><div id=middle></div></div>
       <div id=right><span id=label>x</span></div>
       <details id=more><summary>a</summary><p id=hidden>b</p></details>
       <script>
         addEventListener('load', () => {
           const box = element => element.getBoundingClientRect();
           console.log('half', box(half).height, box(half).top);
           console.log('ratio', box(ratio).height);
           console.log('middle', box(middle).left);
           console.log('label', box(label).right);
           console.log('closed details', box(hidden).height);
           more.open = true;
           setTimeout(() => console.log('open details', box(hidden).height > 0), 50);
         });
       </script>`,
      [
        'half 100 100',
        'ratio 50',
        'middle 40',
        'label 200',
        'closed details 0',
        'open details true',
      ],
      { steps: ['wait:600'] },
    );

    logs(
      'a modal dialog of the page is in the middle and closes with its form',
      `<!doctype html>${BUTTON_STYLE}<button id=b>x</button>
       <dialog id=d style="border:0;padding:0;margin:auto;width:300px;height:100px">
         <form method=dialog><button value=yes>y</button></form></dialog>
       <script>
         b.onclick = () => {
           d.showModal();
           setTimeout(() => {
             const { left, width } = d.getBoundingClientRect();
             console.log(d.open, left, width);
           }, 50);
         };
         d.onclose = () => console.log('closed', d.returnValue, d.open);
       </script>`,
      ['true 224 300', 'closed yes false'],
      { steps: [TAP_BUTTON, 'wait:300', 'tap:300,430', 'wait:300'] },
    );

    logs(
      'hidden: the property is the attribute, and the element is not shown',
      `<!doctype html><style>.flex { display: flex }</style>
       <p id=a hidden>a</p><p id=b>b</p><p id=c class=flex hidden>c</p>
       <script>
         const tell = () => console.log(a.offsetHeight > 0, b.offsetHeight > 0);
         tell();
         a.hidden = false;
         b.hidden = true;
         tell();
         console.log(a.hasAttribute('hidden'), b.hasAttribute('hidden'));
         console.log('a rule of the page wins', c.offsetHeight > 0);
       </script>`,
      ['false true', 'true false', 'false true', 'a rule of the page wins true'],
    );
  });

  describe('the document', () => {
    logs(
      'a page without html, head and body gets them',
      `<!doctype html><meta charset=utf-8><title>t</title><p id=p>one</p><script>
         document.body.append('two');
         console.log(document.head.children.length, document.body.contains(p));
         console.log(document.documentElement.localName, document.title);
         console.log(document.body.firstChild === p);
       </script>`,
      ['2 true', 'html t', 'true'],
    );

    logs(
      'what comes after the body is put into it',
      `<html lang=pt><title>t</title><body class=x><p>one</p></body></html><script>
         console.log(document.head.children.length, document.body.className);
         console.log(document.body.lastElementChild.localName, document.documentElement.lang);
       </script>`,
      ['1 x', 'script pt'],
    );

    logs(
      'elements can be put together in the short ways',
      `<!doctype html><div id=list><i>old</i></div><script>
         const item = text =>
           Object.assign(document.createElement('b'), { textContent: text, className: 'item' });
         list.replaceChildren(item('1'), 'text');
         list.append(item('2'), item('3'));
         console.log(list.innerHTML);
         console.log([...list.children].at(-1).textContent);
       </script>`,
      ['<b class="item">1</b>text<b class="item">2</b><b class="item">3</b>', '3'],
    );

    logs(
      'a canvas supports 2D contexts and declines WebGL',
      `<!doctype html><canvas id=c></canvas><script>
         console.log(c instanceof HTMLCanvasElement, c.getContext('2d') instanceof CanvasRenderingContext2D, c.getContext('webgl'));
       </script>`,
      ['true true null'],
    );

    logs(
      'structuredClone copies what is within',
      `<!doctype html><script>
         const original = { list: [1, new Date(0)] };
         const copy = structuredClone(original);
         console.log(copy.list !== original.list, copy.list[1].getTime());
       </script>`,
      ['true 0'],
    );
  });

  describe('its address', () => {
    logs(
      'location.hash goes to a place in the page, with or without "#"',
      `<!doctype html><script>
         addEventListener('hashchange', event => console.log('changed', new URL(event.newURL).hash));
         location.hash = 'add';
         console.log(location.pathname, location.hash);
         location.hash = '#other';
         location.hash = '';
         console.log(location.href === location.origin + '/', history.length);
       </script>`,
      ['changed #add', '/ #add', 'changed #other', 'changed', 'true 4'],
    );

    test('window.location = address opens that page', async () => {
      const { log } = await visit(`<!doctype html><script>location = '/next'</script>`);
      assert.match(log, /^open http:\/\/127\.0\.0\.1:\d+\/next$/m);
    });
  });
});

describe('a page of ours', () => {
  test('shows the icon that it has made, and does not look for it in the internet', async () => {
    // The same address twice: the save page counts from 1 for every site.
    const page = `<!doctype html><p id=place></p><script>
      const show = letter => {
        supernova.previewIcon('icon:1', null, letter, 0xff7738ed);
        place.innerHTML = '<img src="icon:1">';
        return place.firstChild.offsetWidth > 16;
      };
      setTimeout(() => console.log(show('A'), show('B')), 100);
    </script>`;
    const { pageLog, log } = await browse('app://local/icon.html', [], { 'icon.html': page });
    assert.deepEqual(pageLog, ['true true'], log);
    assert.doesNotMatch(log, /fetch icon/);
  });

  test('sets the language, which is stored as a file', async () => {
    const html = `<!doctype html><script>
      console.log(supernova.language());
      supernova.setLanguage('pt-BR');
      console.log(navigator.language, (0.5).toLocaleString());
    </script>`;
    const { pageLog, dataFiles } = await browse('app://local/test.html', [], { 'test.html': html });
    assert.deepEqual(pageLog, ['en-US', 'pt-BR 0,5']);
    assert.equal(dataFiles['language.txt'], 'pt-BR');
  });
});
