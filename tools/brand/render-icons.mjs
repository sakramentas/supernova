// SPDX-License-Identifier: MIT
//
// Renders assets/brand/icon.svg into the PNG files that the head unit wants.
//
//     node tools/brand/render-icons.mjs
//
// Needs Playwright with Chromium. The results are committed, so only those who change the logo
// have to run this.
import { createRequire } from 'node:module';
import { mkdirSync, readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';

const { chromium } = createRequire(import.meta.url)('playwright');
const brand = fileURLToPath(new URL('../../assets/brand/', import.meta.url));

// The size of the file and of the picture in it. The menu of the head unit writes the app's name
// so close to the icon that a picture without a margin covers it.
const ICONS = [
  { size: 84, picture: 62 }, // list of apps
  { size: 80, picture: 60 }, // minimised
  { size: 176, picture: 126 }, // closed tile
  { size: 512, picture: 512 }, // documentation
];

mkdirSync(`${brand}icons`, { recursive: true });
const svg = readFileSync(`${brand}icon.svg`, 'utf8');
const browser = await chromium.launch();
for (const { size, picture } of ICONS) {
  const page = await browser.newPage({ viewport: { width: size, height: size } });
  await page.setContent(
    `<style>*{margin:0}svg{display:block;margin:${(size - picture) / 2}px;width:${picture}px;height:${picture}px}</style>${svg}`,
  );
  await page.screenshot({ path: `${brand}icons/icon-${size}.png`, omitBackground: true });
}
await browser.close();
