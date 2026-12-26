// SPDX-License-Identifier: MIT
//
// What the engine can ask of the runtime (src/runtime/native.js), and what our own pages can.
import assert from 'node:assert/strict';
import { describe, test } from 'node:test';
import { startRuntime } from './helpers/runtime.mjs';

const SITE = 'https://example.org/page.html';
const HOME = 'app://local/home.html';

const callsOf = (page, name) =>
  page.calls.filter(([called]) => called === name).map(([, ...args]) => args);

const lastDocument = page => callsOf(page, 'setDocument').at(-1)[0];

describe('openFragment', () => {
  const html = `<p id=add>x</p><script>
    addEventListener('hashchange', event => console.log(event.newURL));</script>`;

  test('goes to a place in the open page, without loading it again', async () => {
    const page = await startRuntime(SITE, html);
    assert.equal(page.hooks.openFragment(`${SITE}#add`), true);
    assert.deepEqual(page.log, [`${SITE}#add`]);
    assert.deepEqual(callsOf(page, 'navigate'), []);
    assert.equal(page.window.location.href, `${SITE}#add`);
  });

  test('works again when the page is at another place already', async () => {
    const page = await startRuntime(`${SITE}#start`, html);
    assert.equal(page.hooks.openFragment(`${SITE}#add`), true);
    assert.equal(page.window.location.hash, '#add');
  });

  test('is nothing for another page', async () => {
    const page = await startRuntime(SITE, html);
    assert.equal(page.hooks.openFragment('https://example.org/other.html#add'), false);
    assert.equal(page.window.location.href, SITE);
  });

  test('is nothing for an address without a place', async () => {
    const page = await startRuntime(SITE, html);
    assert.equal(page.hooks.openFragment(SITE), false);
    assert.equal(page.hooks.openFragment(`${SITE}#`), false);
  });
});

describe('localStorage', () => {
  const FILE = 'storage-example.org.json';

  test('is written to its file a while after a change', async () => {
    const page = await startRuntime(SITE, `<script>localStorage.setItem('a', 1)</script>`);
    assert.equal(page.files[FILE], undefined);
    await page.advance(600);
    assert.deepEqual(JSON.parse(page.files[FILE]), { a: '1' });
  });

  test('is written at once when the page is left', async () => {
    const page = await startRuntime(SITE, `<script>localStorage.token = 'secret'</script>`);
    page.hooks.pageLeft();
    assert.deepEqual(JSON.parse(page.files[FILE]), { token: 'secret' });
  });

  test('takes what the page stores while it hears that it is left', async () => {
    const page = await startRuntime(
      SITE,
      `<script>addEventListener('pagehide', event => {
        localStorage.setItem('left', event.type);
      });</script>`,
    );
    page.hooks.pageLeft();
    assert.deepEqual(JSON.parse(page.files[FILE]), { left: 'pagehide' });
  });

  test('writes nothing when the page is left and nothing has changed', async () => {
    const page = await startRuntime(SITE, `<script>localStorage.getItem('a')</script>`);
    page.hooks.pageLeft();
    assert.deepEqual(page.files, {});
  });

  test('has what an earlier page of the host has stored', async () => {
    const page = await startRuntime(
      SITE,
      `<script>console.log(localStorage.a, localStorage.length)</script>`,
      { [FILE]: '{"a":"1"}' },
    );
    assert.deepEqual(page.log, ['1 1']);
  });

  test('takes every name, also those of its own members', async () => {
    const page = await startRuntime(
      SITE,
      `<script>for (const key of ['d', 'file', 't', 'keep', 'key']) localStorage.setItem(key, key);
       console.log(['d', 'file', 't', 'keep', 'key'].map(key => localStorage.getItem(key)).join());
       </script>`,
    );
    assert.deepEqual(page.log, ['d,file,t,keep,key']);
  });
});

describe('requests', () => {
  test('XMLHttpRequest tells the type of its body, unless the page does', async () => {
    const page = await startRuntime(
      SITE,
      `<script>
        const send = (body, type) => {
          const request = new XMLHttpRequest();
          request.open('post', '/x');
          if (type) request.setRequestHeader('Content-Type', type);
          request.send(body);
        };
        send('text');
        send(new URLSearchParams({ a: 1 }));
        send('{}', 'application/json');
      </script>`,
    );
    assert.deepEqual(
      callsOf(page, 'fetch').map(([, method, url, headers]) => [method, url, headers]),
      [
        'text/plain;charset=UTF-8',
        'application/x-www-form-urlencoded;charset=UTF-8',
        'application/json',
      ].map(type => ['POST', 'https://example.org/x', `content-type: ${type}\r\n`]),
    );
  });
});

describe('the focus', () => {
  test('a script can give it to a field and take it away', async () => {
    const page = await startRuntime(
      SITE,
      `<input id=i><script>
        i.onblur = () => console.log('blur');
        i.focus();
        console.log(document.activeElement === i);
        i.blur();
        console.log(document.activeElement === document.body);
      </script>`,
    );
    assert.deepEqual(page.log, ['true', 'blur', 'true']);
    assert.equal(
      callsOf(page, 'showKeyboard').some(([kind]) => kind >= 0),
      false,
    );
  });
});

describe('the language', () => {
  const TELL = `<script>console.log(
    navigator.language, navigator.languages.join(), (1234.5).toLocaleString());</script>`;

  test('is English as long as nobody has chosen another one', async () => {
    const page = await startRuntime(SITE, TELL);
    assert.deepEqual(page.log, ['en-US en-US,en 1,234.5']);
  });

  test('comes from language.txt, for every page', async () => {
    const page = await startRuntime(SITE, TELL, { 'language.txt': 'pt-BR\n' });
    assert.deepEqual(page.log, ['pt-BR pt-BR,pt,en 1.234,5']);
  });

  test('is English if the file holds something else', async () => {
    const page = await startRuntime(SITE, TELL, { 'language.txt': '<b>' });
    assert.deepEqual(page.log, ['en-US en-US,en 1,234.5']);
  });

  test('can be read and set by our own pages', async () => {
    const { window, files } = await startRuntime(HOME, '', { 'language.txt': 'de' });
    assert.equal(window.supernova.language(), 'de');
    window.supernova.setLanguage('pt-BR');
    assert.equal(window.supernova.language(), 'pt-BR');
    assert.equal(window.navigator.language, 'pt-BR');
    assert.equal(files['language.txt'], 'pt-BR');
  });
});

describe('the object supernova', () => {
  test('is there for our own pages, with all its members', async () => {
    const { window } = await startRuntime(HOME, '');
    assert.deepEqual(Object.keys(window.supernova).sort(), [
      'clearCookies',
      'install',
      'language',
      'previewIcon',
      'remove',
      'saveSite',
      'setLanguage',
      'state',
      'update',
      'version',
    ]);
    assert.match(window.supernova.version, /^\d+\.\d+\.\d+$/);
  });

  test('is not there for sites', async () => {
    const { window } = await startRuntime(SITE, '');
    assert.equal('supernova' in window, false);
  });

  test('a site cannot open our own pages', async () => {
    const page = await startRuntime(SITE, `<script>location.href = '${HOME}'</script>`);
    assert.deepEqual(callsOf(page, 'navigate'), []);
  });
});

describe('the star', () => {
  const siteSent = page => {
    const [[url]] = callsOf(page, 'navigate');
    const [address, query] = url.split('?');
    assert.equal(address, 'app://local/save-site.html');
    return JSON.parse(decodeURIComponent(query));
  };

  test('takes along what the page says about itself', async () => {
    const page = await startRuntime(
      SITE,
      `<title> My site </title><meta name=application-name content=App>
       <meta property=og:site_name content=Site><meta name=theme-color content=#123456>
       <link rel="shortcut icon" href=/a.png sizes=32x32>
       <link rel=apple-touch-icon-precomposed href=b.png><link rel=manifest href=m.json>`,
    );
    page.hooks.starPressed();
    assert.deepEqual(siteSent(page), {
      url: SITE,
      title: 'My site',
      names: ['', 'App', 'Site'],
      colour: '#123456',
      icons: [
        { src: 'https://example.org/a.png', sizes: '32x32', apple: false },
        { src: 'https://example.org/b.png', sizes: '', apple: true },
      ],
      manifest: 'https://example.org/m.json',
    });
  });

  test('saveSite needs only the address', async () => {
    const page = await startRuntime(HOME, '');
    page.window.supernova.saveSite({ url: SITE });
    assert.deepEqual(siteSent(page), { url: SITE });
  });

  test('is filled for a site in the list of the start page', async () => {
    const isSaved = async files => {
      const page = await startRuntime(SITE, '', files);
      return callsOf(page, 'setAddress').at(-1)[2];
    };
    assert.equal(await isSaved({}), false);
    const kept = JSON.stringify(['https://a.example/', { url: SITE }]);
    assert.equal(await isSaved({ 'storage.json': JSON.stringify({ kept }) }), true);
  });
});

describe('the HTML for the engine', () => {
  test('leaves out what is not shown', async () => {
    const page = await startRuntime(
      SITE,
      '<title>t</title><script>1</script><input type=hidden value=x><p>shown</p>',
    );
    assert.doesNotMatch(lastDocument(page), /<title|<script|<input/);
    assert.match(lastDocument(page), /<p data-n="\d+">shown<\/p>/);
  });

  test('escapes text and attributes', async () => {
    const page = await startRuntime(SITE, '<p title="a&quot;&lt;b">1 &lt; 2 &amp; 3</p>');
    assert.match(lastDocument(page), /title="a&quot;&lt;b">1 &lt; 2 &amp; 3<\/p>/);
  });

  test('has a card in the place of a page within the page', async () => {
    const page = await startRuntime(
      SITE,
      '<iframe src=//b.example/x></iframe><iframe src=/t width=1></iframe>',
    );
    assert.equal(lastDocument(page).match(/Open this part of the page/g).length, 1);
    assert.match(lastDocument(page), />b\.example</);
  });

  test('is not made again without a change', async () => {
    const page = await startRuntime(SITE, '<p id=p>x</p>');
    const before = page.calls.length;
    page.hooks.renderDocument();
    assert.equal(page.calls.length, before);
    page.window.p.textContent = 'y';
    page.hooks.renderDocument();
    assert.match(lastDocument(page), />y<\/p>/);
  });
});
