// SPDX-License-Identifier: MIT
//
// The menu of the toolbar: zoom, the view for phones or computers, and "find in page". Opened and
// touched in the desktop program.
import assert from 'node:assert/strict';
import { describe, test } from 'node:test';
import { browse, visit } from './helpers/browser.mjs';

const OPEN_MENU = 'tap:715,30';
const BESIDE_MENU = 'tap:300,300'; // closes it, and the page does not notice
// The rows of the menu for a web site
const ZOOM_OUT = 'tap:475,597';
const ZOOM_VALUE = 'tap:580,597'; // back to 100 %
const ZOOM_IN = 'tap:680,597';
const DESKTOP_VIEW = 'tap:680,671';
const FIND = 'tap:200,745';
// In "find in page"
const KEYBOARD_OK = 'tap:680,820';
const PREVIOUS = 'tap:649,30';
const NEXT = 'tap:715,30';
const CLOSE_FIND = 'tap:33,30';

const LAID_OUT = 'wait:900'; // the page follows the zoom a moment after the last touch

const PAGE = `<!doctype html>
  <meta name=viewport content="width=device-width">
  <style>
    * { margin: 0 }
    #box { width: 100px; height: 50px; margin-left: 1in }
    #half { width: 50%; height: 10px }
    @media (max-width: 500px) { #half { width: 25% } }
  </style>
  <div id=box>x</div><div id=half></div><div style="height: 5000px"></div>
  <script>
    const tell = what => {
      const { x, width } = box.getBoundingClientRect();
      console.log(what, innerWidth, innerHeight, x, width, half.offsetWidth);
    };
    addEventListener('load', () => tell('load'));
    addEventListener('resize', () => tell('resize'));
    addEventListener('click', event => console.log('click', event.clientX, event.clientY));
  </script>`;

const filesOf = ({ dataFiles }) => dataFiles['site-settings.txt']?.replace(/:\d+/, '') ?? '';

describe('the menu', { concurrency: 2 }, () => {
  describe('zoom', () => {
    test('makes everything bigger, and the window smaller for the page', async () => {
      const steps = [OPEN_MENU, ZOOM_IN, ZOOM_IN, ZOOM_IN, ZOOM_IN, ZOOM_IN, LAID_OUT];
      const result = await visit(PAGE, { steps });
      assert.deepEqual(
        result.pageLog,
        ['load 748 792 96 100 374', 'resize 374 396 96 100 94'],
        result.log,
      );
      assert.equal(filesOf(result), '127.0.0.1 200 mobile\n');
    });

    test('is kept for the site, and gone from the file at 100 %', async () => {
      const reload = 'tap:649,30';
      const steps = [OPEN_MENU, ZOOM_OUT, LAID_OUT, BESIDE_MENU, reload, 'wait:500'];
      const kept = await visit(PAGE, { steps });
      assert.deepEqual(
        kept.pageLog.map(line => line.split(' ').slice(0, 2).join(' ')),
        ['load 748', 'resize 831', 'load 831'],
        kept.log,
      );
      const back = await visit(PAGE, { steps: [...steps, OPEN_MENU, ZOOM_VALUE, LAID_OUT] });
      assert.equal(back.pageLog.at(-1), 'resize 748 792 96 100 374', back.log);
      assert.equal(filesOf(back), '');
    });

    test('leaves touches where they are in the page', async () => {
      const steps = [OPEN_MENU, ZOOM_IN, ZOOM_IN, ZOOM_IN, ZOOM_IN, ZOOM_IN, LAID_OUT];
      const { pageLog, log } = await visit(PAGE, {
        steps: [...steps, BESIDE_MENU, 'tap:240,104', 'wait:200'],
      });
      assert.deepEqual(pageLog.slice(2), ['click 120 20'], log);
    });

    test('of our own pages is one for all of them', async () => {
      const zoomIn = 'tap:680,745'; // there is no view to choose, and nothing to make an app of
      const html = `<!doctype html><script>
        addEventListener('resize', () => console.log(innerWidth));
      </script>`;
      const result = await browse('app://local/test.html', [OPEN_MENU, zoomIn, LAID_OUT], {
        'test.html': html,
      });
      assert.deepEqual(result.pageLog, ['680'], result.log);
      assert.equal(filesOf(result), 'supernova 110 mobile\n');
    });
  });

  describe('the desktop view', () => {
    test('asks for another page and gives it the width of a computer', async () => {
      const html = `<!doctype html><script>
        console.log(innerWidth, matchMedia('(min-width: 1000px)').matches,
          /Mobile/.test(navigator.userAgent), screen.width > innerWidth - 1);
      </script>`;
      const result = await visit(html, { steps: [OPEN_MENU, DESKTOP_VIEW, 'wait:700'] });
      assert.deepEqual(result.pageLog, ['748 false true true', '1024 true false true'], result.log);
      assert.equal(filesOf(result), '127.0.0.1 100 desktop\n');
    });

    test('is what the site is told, too', async () => {
      const agents = [];
      const html = request => {
        agents.push(/Mobile/.test(request.headers['user-agent']) ? 'mobile' : 'desktop');
        return '<!doctype html><script>fetch("/agent")</script>';
      };
      await visit('', {
        steps: ['wait:300', OPEN_MENU, DESKTOP_VIEW, 'wait:900'],
        files: { '/': html, '/agent': html },
      });
      assert.deepEqual(agents, ['mobile', 'mobile', 'desktop', 'desktop']);
    });
  });

  describe('find in page', () => {
    // Every place is in a line of its own, at a place that the scrolling shows.
    const html = `<!doctype html><style>* { margin: 0; font-size: 20px }</style>
      <p>First: the G<b>ar</b>age</p><p hidden>garage</p>
      <p style="position: absolute; left: -900px">garage</p>
      <div style="height: 1990px"></div>
      <p>Second: a GÁRAGE</p><div style="height: 1990px"></div>
      <p>Third: gar&shy;age</p><p>gar</p><p>age</p><div style="height: 2000px"></div>
      <script>
        let last = 0;
        addEventListener('scroll', () => { last = scrollY; });
        const near = () => Math.round((last + innerHeight / 2) / 1000);
        setInterval(() => {
          if (near() !== near.told) console.log(near.told = near());
        }, 50);
      </script>`;

    test('goes from place to place, whatever their capitals and accents', async () => {
      const steps = [OPEN_MENU, FIND, 'wait:200', 'type:garage', 'wait:300', KEYBOARD_OK];
      const { pageLog, log } = await visit(html, {
        steps: [...steps, ...[NEXT, NEXT, NEXT, PREVIOUS].flatMap(step => [step, 'wait:300'])],
      });
      assert.deepEqual(pageLog, ['0', '2', '4', '0', '4'], log);
    });

    test('ends where it is, with the toolbar', async () => {
      const steps = [OPEN_MENU, FIND, 'wait:200', 'type:second', 'wait:300', CLOSE_FIND];
      const home = 'tap:98,30';
      const { pageLog, log } = await visit(html, { steps: [...steps, 'wait:200', home] });
      assert.deepEqual(pageLog, ['0', '2'], log);
      assert.match(log.trim().split('\n').at(-1) + log, /^open app:\/\/local\/home\.html$/m);
    });

    test('is not a word that the page hears of', async () => {
      const field = `<!doctype html><style>* { margin: 0 }</style>
        <input id=i style="display: block; height: 60px; width: 400px"><p>word</p><script>
        for (const type of ['input', 'keydown', 'focus', 'blur']) {
          i.addEventListener(type, () => console.log(type));
        }</script>`;
      const steps = ['tap:100,94', 'wait:200', OPEN_MENU, FIND, 'type:word', 'wait:300'];
      const { pageLog, log } = await visit(field, { steps });
      assert.deepEqual(pageLog, ['focus', 'blur'], log);
    });
  });
});
