// SPDX-License-Identifier: MIT
//
// Runs the browser's desktop program (`make desktop`) for the tests. The environment variable PC
// names another program, for instance one with a sanitizer.
import { execFile } from 'node:child_process';
import { mkdir, mkdtemp, readdir, readFile, rm, symlink, writeFile } from 'node:fs/promises';
import http from 'node:http';
import { tmpdir } from 'node:os';
import { join, resolve } from 'node:path';
import { promisify } from 'node:util';

const root = resolve(import.meta.dirname, '../../..');
const program = resolve(process.env.PC || join(root, 'build/desktop/supernova'));
const stage = join(root, 'build/stage');
const LONGEST_RUN = 40000; // ms

/** A proxy would get the requests to the local server too. */
const { http_proxy, HTTP_PROXY, ...environment } = process.env;

const run = promisify(execFile);

/** Runs `action` with a folder that is deleted afterwards. */
export const withTemporaryFolder = async action => {
  const folder = await mkdtemp(join(tmpdir(), 'supernova-test-'));
  try {
    return await action(folder);
  } finally {
    await rm(folder, { recursive: true });
  }
};

/** Returns what the program writes for --css: modern CSS as the engine reads it. */
export const translateCss = css =>
  withTemporaryFolder(async folder => {
    const file = join(folder, 'input.css');
    await writeFile(file, css);
    const { stdout } = await run(program, ['--css', file]);
    return stdout.trim();
  });

/** Every link leads into the original folder; what the program writes stays in the new one. */
const linkContents = async (from, to) => {
  await mkdir(to);
  for (const name of await readdir(from)) {
    if (/^(storage.*\.json|(language|site-settings)\.txt)$/.test(name)) continue; // left by a run by hand
    await symlink(join(from, name), join(to, name));
  }
};

/**
 * Opens an address in the desktop program.
 * @param {string[]} steps  What a person does, such as "tap:100,94", "type:abc" or "wait:200"
 * @param {Record<string, string>} [builtInPages]  Files to put beside our own pages
 * @param {Record<string,string>} [env] Extra tracing for this run
 * @returns {Promise<{ pageLog: string[], log: string, dataFiles: Record<string, string> }>}
 *   pageLog: what the page has written with console.log; dataFiles: what the program has stored
 */
export const browse = (url, steps, builtInPages = {}, env = {}) =>
  withTemporaryFolder(async folder => {
    const files = join(folder, 'stage');
    await linkContents(stage, files);
    await rm(join(files, 'web'));
    await linkContents(join(stage, 'web'), join(files, 'web'));
    for (const [name, html] of Object.entries(builtInPages)) {
      await writeFile(join(files, 'web', name), html);
    }
    await mkdir(join(folder, 'out')); // the program expects it where it is started

    const { stdout, stderr } = await run(program, [files, url, 'wait:400', ...steps], {
      cwd: folder,
      env: { ...environment, ...env },
      timeout: LONGEST_RUN,
    });
    const log = stdout + stderr;
    const pageLog = log
      .split('\n')
      .filter(line => line.startsWith('[page] '))
      .map(line => line.slice('[page] '.length).trim());

    const dataFiles = {};
    const data = join(folder, 'desktop-data');
    await mkdir(data, { recursive: true }); // there is none if nothing was stored
    for (const entry of await readdir(data, { withFileTypes: true })) {
      if (entry.isFile()) dataFiles[entry.name] = await readFile(join(data, entry.name), 'utf8');
    }
    return { pageLog, log, dataFiles };
  });

const typeOf = path => {
  if (path === '/') return 'text/html; charset=utf-8';
  if (path.endsWith('.mjs') || path.endsWith('.js')) return 'text/javascript';
  return 'text/plain; charset=utf-8';
};

/**
 * Serves a small site and opens its page.
 * @param {string} html  The page. It tells what it sees with console.log.
 * @param {{ steps?: string[], env?: Record<string,string>, files?: Record<string, string | Function>, asSiteApp?: boolean }} [options]
 *   files: what else the site has, by path; a function gets the request and returns the contents.
 *   "/slow" answers after three seconds. asSiteApp: in the app of this site, not in the browser.
 */
export const visit = async (html, { steps = [], files = {}, env = {}, asSiteApp } = {}) => {
  const contents = { '/': html, ...files };
  const server = http.createServer((request, response) => {
    if (request.url === '/slow') {
      setTimeout(() => response.end('late'), 3000);
      return;
    }
    const content = contents[request.url];
    const body = typeof content === 'function' ? content(request) : content;
    response.writeHead(body === undefined ? 404 : 200, { 'Content-Type': typeOf(request.url) });
    response.end(body);
  });
  await new Promise(done => server.listen(0, '127.0.0.1', done));
  try {
    const address = `http://127.0.0.1:${server.address().port}/`;
    const more = asSiteApp ? { SUPERNOVA_SITE_APP: `Site|${address}` } : {};
    return await browse(address, steps, {}, { ...env, ...more });
  } finally {
    server.closeAllConnections();
    server.close();
  }
};
