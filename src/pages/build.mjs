// SPDX-License-Identifier: MIT
//
// Puts the built-in pages into one folder: node src/pages/build.mjs OUT
//
// Everything is copied as it is, except that each script of a page is bundled into one file. On
// the head unit every file is a trip to the disk and every line has to be compiled.
import { cpSync, rmSync } from 'node:fs';
import { createRequire } from 'node:module';
import { fileURLToPath } from 'node:url';

const { buildSync } = createRequire(new URL('../runtime/', import.meta.url))('esbuild');
const source = fileURLToPath(new URL('./', import.meta.url));
const out = process.argv[2];
const SCRIPTS = { home: 'home/home.js', 'save-site': 'save-site/save-site.js' };
const isScriptFolder = path => /\/(home|save-site)$/.test(path);

rmSync(out, { recursive: true, force: true });
cpSync(source, out, {
  recursive: true,
  filter: path =>
    !isScriptFolder(path) && !/\/shared\/\w[\w-]*\.js$/.test(path) && !path.endsWith('.mjs'),
});
buildSync({
  entryPoints: Object.fromEntries(
    Object.entries(SCRIPTS).map(([name, file]) => [name, source + file]),
  ),
  bundle: true,
  format: 'esm',
  minify: true,
  target: 'es2022',
  outdir: out,
  logLevel: 'warning',
});
