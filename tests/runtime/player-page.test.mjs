// SPDX-License-Identifier: MIT
//
// Our own pages at the address of something else: the player for a video or a list of channels.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { resolve } from 'node:path';
import { describe, test } from 'node:test';
import { visit } from './helpers/browser.mjs';
import { startRuntime } from './helpers/runtime.mjs';

const read = name => readFileSync(resolve(import.meta.dirname, '../../src/pages', name), 'utf8');

const FILES = {
  'web/media.js': read('media.js'),
  'web/shared/supernova.css': read('shared/supernova.css'),
};

/** Opens the player page at this address. The network answers with `text`. */
const openPlayer = async (url, text) => {
  const page = await startRuntime(url, read('media.html'), { ...FILES }, true);
  page.answer(url, text);
  await page.advance(100);
  return page;
};

const textOf = (page, selector) =>
  [...page.window.document.querySelectorAll(selector)].map(({ textContent }) => textContent);

const LIST = 'https://example.org/lists/my%20channels.m3u8';

describe('the player page', () => {
  test('shows a list from the internet as channels', async () => {
    const page = await openPlayer(
      LIST,
      `#EXTM3U
#EXT-X-SESSION-DATA:DATA-ID="provider"
#EXTINF:-1 tvg-logo="https://example.org/1.png" group-title="News, world",One
https://example.org/one.m3u8
#EXTINF:-1,Two
two.ts`,
    );
    assert.deepEqual(page.log, []);
    assert.deepEqual(textOf(page, '.channel .name'), ['One', 'Two']);
    assert.deepEqual(textOf(page, '.channel .group'), ['News, world', '']);
    assert.deepEqual(textOf(page, '#title'), ['my channels.m3u8']);
  });

  for (const line of ['#EXT-X-TARGETDURATION:6', '#EXT-X-STREAM-INF:BANDWIDTH=800000']) {
    test(`plays a file with ${line.split(':')[0]} as one stream`, async () => {
      const page = await openPlayer(LIST, `#EXTM3U\r\n${line}\r\nnext`);
      assert.deepEqual(textOf(page, '.channel'), []);
      assert.equal(page.window.document.querySelector('video').src, LIST);
    });
  }

  test('finds its own files in the browser, too', async () => {
    const list = '#EXTM3U\n#EXTINF:-1,One\nhttps://example.org/one.m3u8\n';
    const { log } = await visit('<!doctype html><script>location = "/list.m3u8"</script>', {
      files: { '/list.m3u8': list },
      steps: ['wait:800'],
    });
    assert.match(log, /^open app:\/\/local\/media\.html$/m);
    assert.match(log, /list\.m3u8 -> 200/);
    assert.doesNotMatch(log, /404/);
  });
});

describe('other pages', () => {
  test('cannot read the files of ours, except the demonstrations', async () => {
    const html = `<script>
      for (const file of ['media.js', 'demos/a.txt', '../language.txt', 'demos/../media.js']) {
        fetch('app://local/' + file).then(({ status }) => console.log(file, status));
      }
    </script>`;
    const files = { ...FILES, 'web/demos/a.txt': 'a', 'language.txt': 'en' };
    const { log } = await startRuntime('https://example.org/', html, files);
    assert.deepEqual(log.sort(), [
      '../language.txt 404',
      'demos/../media.js 404',
      'demos/a.txt 200',
      'media.js 404',
    ]);
  });
});
