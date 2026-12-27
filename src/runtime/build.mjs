// SPDX-License-Identifier: MIT
//
// Makes the runtime one script for the engine, and the table of HTML's named characters a file:
//
//     node src/runtime/build.mjs OUT.js ENTITIES.bin
//
// The engine starts the script anew for every page, so what is not needed is left out: linkedom
// gets a small replacement for its CSS parser, and the table is only read here, not made.
import { build, transform } from 'esbuild';
import { readFile, writeFile } from 'node:fs/promises';
import { createRequire } from 'node:module';
import { join } from 'node:path';

const [outFile, entitiesFile] = process.argv.slice(2);
const here = import.meta.dirname;

/** The folder of a package that the package in the folder `from` depends on */
const packageFolder = (name, from) => {
  const file = createRequire(join(from, 'any.js')).resolve(name);
  return file.slice(0, file.lastIndexOf(name) + name.length);
};

const LINKEDOM = packageFolder('linkedom', here);
const ENTITIES = packageFolder('entities', packageFolder('htmlparser2', LINKEDOM));

const linkedomFile = path => join(LINKEDOM, 'esm', path);

/** Module names → the files that take their place */
const REPLACED_MODULES = [
  [/^linkedom$/, () => linkedomFile('index.js')],
  [/^linkedom-symbols$/, () => linkedomFile('shared/symbols.js')],
  [/^linkedom\/(shared|html)\//, name => linkedomFile(name.slice('linkedom/'.length))],
  // linkedom gets a lightweight placeholder. dom/canvas.js installs native 2D contexts on demand.
  [/canvas\.cjs$/, () => join(LINKEDOM, 'commonjs/canvas-shim.cjs')],
  [/^cssomnom/, () => join(here, 'dom/style-sheet.js')],
  [/^css-select$/, () => join(here, 'dom/compiled-selectors.js')],
  [/^css-select-itself$/, () => createRequire(join(LINKEDOM, 'any.js')).resolve('css-select')],
];

/**
 * Lines that are added to linkedom: after which text, what.
 *
 * - A change of the document is seen at once. page/changes.js explains __change.
 * - preventDefault() has no effect in a passive listener. See dom/passive-listeners.js.
 */
const LINKEDOM_ADDITIONS = {
  'interface/event-target.js': [
    [
      'listeners.delete(listener);',
      'this._isInPassiveListener = __isPassive(this.type, currentTarget, options);',
    ],
    ['delete this.currentTarget;', 'this._isInPassiveListener = false;'],
  ],
  'interface/event.js': [['preventDefault() {', 'if (this._isInPassiveListener) return;']],
  'interface/mutation-observer.js': [
    [
      'export const attributeChangedCallback = (element, attributeName, oldValue) => {',
      '__change.dirty = true;',
    ],
    [
      'export const moCallback = (element, parentNode) => {',
      `__change.child(element, parentNode);
       if (!parentNode && (element.localName === "script" || element.localName === "link")) {
         __change.added.push(element);
       }`,
    ],
  ],
  'interface/css-style-declaration.js': [
    [
      'let attr = updateKeys(style);',
      '__change.style(refs.get(style),name,style.get("left"),style.get("top"));',
    ],
  ],
};

/**
 * css-select and htmlparser2 bring this package for programs that work with the tree of
 * htmlparser2. linkedom has a tree and tools of its own, so nothing of it is ever called. It would
 * be a seventh of the script.
 */
const UNUSED_PACKAGE = { filter: /^domutils$/, contents: 'export const getFeed = null;' };

const addToFile = (source, path, additions) => {
  let result = source;
  for (const [place, addition] of additions) {
    if (!result.includes(place)) throw new Error(`${path} is not as expected: ${place}`);
    result = result.replace(place, () => `${place}\n${addition}\n`);
  }
  return result;
};

const fileFilter = path => new RegExp(path.replace(/[/.]/g, '[\\\\/.]') + '$');

/** import text from './file.js?text' brings the minified text of a script that runs elsewhere. */
const scriptsAsText = {
  name: 'scripts-as-text',
  setup(builder) {
    builder.onResolve({ filter: /\?text$/ }, ({ path, resolveDir }) => ({
      path: join(resolveDir, path.slice(0, -'?text'.length)),
      namespace: 'text',
    }));
    builder.onLoad({ filter: /./, namespace: 'text' }, async ({ path }) => {
      const source = await readFile(path, 'utf8');
      const { code } = await transform(source, { minify: true, target: 'es2022' });
      return { contents: code.trim().replace(/;$/, ''), loader: 'text' };
    });
  },
};

const adaptLibraries = {
  name: 'adapt-libraries',
  setup(builder) {
    for (const [filter, pathFor] of REPLACED_MODULES) {
      builder.onResolve({ filter }, ({ path }) => ({ path: pathFor(path) }));
    }
    for (const [path, additions] of Object.entries(LINKEDOM_ADDITIONS)) {
      builder.onLoad({ filter: fileFilter(path) }, async file => ({
        contents: addToFile(await readFile(file.path, 'utf8'), path, additions),
      }));
    }
    builder.onLoad({ filter: fileFilter('generated/decode-data-html.js') }, () => ({
      contents:
        'export const htmlDecodeTree = new Uint16Array(__native.readFile("entities.bin") || 0);',
    }));
    builder.onResolve({ filter: UNUSED_PACKAGE.filter }, ({ path }) => ({
      path,
      namespace: 'unused',
    }));
    builder.onLoad({ filter: UNUSED_PACKAGE.filter, namespace: 'unused' }, () => ({
      contents: UNUSED_PACKAGE.contents,
    }));
  },
};

const readVersion = async () => {
  const header = await readFile(join(here, '../host/version.h'), 'utf8');
  return /SUPERNOVA_VERSION "([^"]+)"/.exec(header)[1];
};

const writeEntities = async () => {
  const { htmlDecodeTree } = await import(join(ENTITIES, 'dist/esm/decode.js'));
  const { buffer, byteOffset, byteLength } = htmlDecodeTree;
  await writeFile(entitiesFile, new Uint8Array(buffer, byteOffset, byteLength));
};

const buildRuntime = async () => {
  const { metafile } = await build({
    entryPoints: [join(here, 'main.js')],
    outfile: outFile,
    bundle: true,
    format: 'iife',
    minify: true,
    target: 'es2022',
    define: { SUPERNOVA_VERSION: JSON.stringify(await readVersion()) },
    plugins: [scriptsAsText, adaptLibraries],
    metafile: true,
    logLevel: 'warning',
  });
  for (const [path, { bytes }] of Object.entries(metafile.outputs)) {
    console.log(`${path}: ${bytes} bytes`);
  }
};

await writeEntities();
await buildRuntime();
