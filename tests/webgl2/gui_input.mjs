// IAVis: IA Real-Time Visualization Library
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

// Uses examples/web-gui in Chrome without a window, with the pointer, the keys and the clipboard, and looks at what arrives
// in the program. Needs Node 22 or newer. CHROME can name another browser of its kind.
//
//   node gui_input.mjs <folder with iavis-gui.html> [webgl2 | webgpu]

import { spawn, spawnSync } from 'node:child_process';
import { mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { createServer } from 'node:http';
import { tmpdir } from 'node:os';
import { extname, join, normalize } from 'node:path';

const [folder, api = 'webgl2'] = process.argv.slice(2);
const names = ['google-chrome', 'google-chrome-stable', 'chromium', 'chromium-browser', 'chrome',
               '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome'];
const chrome = process.env.CHROME ?? names.find((name) => spawnSync(name, ['--version']).status === 0);
if (!chrome) throw new Error('no Chrome found. Set CHROME to its path');

const types = { '.html': 'text/html', '.js': 'text/javascript', '.mjs': 'text/javascript', '.wasm': 'application/wasm' };
const server = createServer((request, response) => {
  try {
    const path = normalize(new URL(request.url, 'http://localhost').pathname);
    const bytes = readFileSync(join(folder, path));
    // A build with threads needs the last two.
    response.writeHead(200, {
      'content-type': types[extname(path)] ?? 'application/octet-stream',
      'cross-origin-opener-policy': 'same-origin',
      'cross-origin-embedder-policy': 'require-corp',
    }).end(bytes);
  } catch {
    response.writeHead(404).end();
  }
});
await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve));
const origin = `http://127.0.0.1:${server.address().port}`;

const profile = mkdtempSync(join(tmpdir(), 'iavis-gui-'));
const drawing = api === 'webgl2' ? ['--use-angle=swiftshader', '--enable-unsafe-swiftshader'] : ['--enable-unsafe-webgpu'];
const browser = spawn(chrome, ['--headless=new', '--no-sandbox', '--no-first-run', `--user-data-dir=${profile}`,
                               '--remote-debugging-port=0', '--window-size=1000,700', ...drawing, 'about:blank']);
const stop = async (code) => {
  const gone = new Promise((resolve) => browser.once('exit', resolve));
  browser.kill();
  await gone;
  server.close();
  rmSync(profile, { recursive: true, force: true, maxRetries: 5, retryDelay: 200 });
  process.exit(code);
};
setTimeout(() => {
  console.error('it takes too long');
  stop(1);
}, 60000).unref();

try {
  const port = await new Promise((resolve) => {
    let text = '';
    browser.stderr.on('data', (more) => {
      text += more;
      const found = /DevTools listening on ws:\/\/[^:]+:(\d+)/.exec(text);
      if (found) resolve(found[1]);
    });
  });
  const pages = await (await fetch(`http://127.0.0.1:${port}/json/list`)).json();
  const socket = new WebSocket(pages.find((page) => page.type === 'page').webSocketDebuggerUrl);
  await new Promise((resolve) => { socket.onopen = resolve; });
  let last = 0;
  const waiting = new Map();
  socket.onmessage = ({ data }) => {
    const { id, result, error } = JSON.parse(data);
    const waiter = waiting.get(id);
    waiting.delete(id);
    if (error) waiter?.reject(new Error(error.message));
    else waiter?.resolve(result);
  };
  const call = (method, params = {}) => new Promise((resolve, reject) => {
    waiting.set(++last, { resolve, reject });
    socket.send(JSON.stringify({ id: last, method, params }));
  });
  const run = async (expression) => {
    const { result, exceptionDetails } = await call('Runtime.evaluate', { expression, awaitPromise: true, returnByValue: true });
    if (exceptionDetails) throw new Error(exceptionDetails.exception?.description ?? exceptionDetails.text);
    return result.value;
  };
  const frames = (count = 8) => run(`(async () => { for (let i = 0; i < ${count}; ++i) await new Promise(requestAnimationFrame); })()`);
  const mouse = (type, x, y, button = 'none', buttons = 0, clickCount = 0) =>
    call('Input.dispatchMouseEvent', { type, x, y, button, buttons, clickCount });
  const click = async (x, y, count = 1) => {
    await mouse('mouseMoved', x, y);
    for (let i = 1; i <= count; ++i) {
      await mouse('mousePressed', x, y, 'left', 1, i);
      await mouse('mouseReleased', x, y, 'left', 0, i);
    }
    await frames();
  };
  const key = async (code, name, modifiers = 0, commands = []) => {
    const virtual = { windowsVirtualKeyCode: name.length === 1 ? name.toUpperCase().charCodeAt(0) : 0 };
    await call('Input.dispatchKeyEvent', { type: 'rawKeyDown', code, key: name, modifiers, commands, ...virtual });
    await call('Input.dispatchKeyEvent', { type: 'keyUp', code, key: name, modifiers, ...virtual });
    await frames();
  };
  let failures = 0;
  const check = (what, found, wanted) => {
    const isRight = typeof wanted === 'function' ? wanted(found) : found === wanted;
    failures += !isRight;
    console.log(`${isRight ? 'ok  ' : 'FAIL'} ${what}${isRight ? '' : `: ${JSON.stringify(found)}`}`);
  };

  await call('Page.enable');
  await call('Browser.grantPermissions', { origin, permissions: ['clipboardReadWrite', 'clipboardSanitizedWrite'] });
  await call('Page.navigate', { url: `${origin}/iavis-gui.html?api=${api}&still` });
  for (let i = 0; i < 200 && !(await run('globalThis.example?._iavis_gui_is_connected() === 1').catch(() => false)); ++i)
    await new Promise((resolve) => setTimeout(resolve, 100));
  check('the program has started', await run('document.getElementById("status").textContent'), '');
  await frames(10);
  const note = () => run('example.UTF8ToString(example._example_note())');
  const isMac = await run('/Mac/.test(navigator.platform)');
  // Of the DevTools protocol: Ctrl is 2, and Cmd is 4.
  const shortcut = isMac ? 4 : 2;
  const shortcutKey = isMac ? ['MetaLeft', 'Meta'] : ['ControlLeft', 'Control'];
  const withShortcut = async (code, name, commands) => {
    await call('Input.dispatchKeyEvent', { type: 'rawKeyDown', code: shortcutKey[0], key: shortcutKey[1], modifiers: shortcut });
    await key(code, name, shortcut, commands);
    await call('Input.dispatchKeyEvent', { type: 'keyUp', code: shortcutKey[0], key: shortcutKey[1] });
    await frames();
  };

  // Where things are in the panel, which is always in the same place.
  await click(41, 191);
  check('a click turns a box off', await run('example._example_has_shadows()'), 0);
  await mouse('mouseMoved', 51, 95);
  await mouse('mousePressed', 51, 95, 'left', 1, 1);
  await frames(3);
  await mouse('mouseMoved', 130, 95, 'left', 1);
  await frames(3);
  // The slider keeps the pointer, also far away.
  await mouse('mouseMoved', 150, 500, 'left', 1);
  await frames(3);
  await mouse('mouseReleased', 150, 500, 'left', 0, 1);
  await frames();
  check('a slider follows the pointer', await run('example._example_angle()'), (angle) => angle > 150 && angle < 300);
  check('next to the panel, the GUI leaves the pointer alone', await run('example._iavis_gui_uses_pointer()'), 0);
  await mouse('mouseMoved', 90, 223);
  await frames();
  check('the pointer is one for text there', await run('document.getElementById("canvas").style.cursor'), 'text');

  await click(90, 223, 3);
  check('the field takes text', await run('example._iavis_gui_uses_text()'), 1);
  await call('Input.insertText', { text: 'Grüße 你好' });
  await frames();
  check('text arrives, and replaces what was selected', await note(), 'Grüße 你好');
  await key('Backspace', 'Backspace');
  check('a key deletes a letter', await note(), 'Grüße 你');
  await withShortcut('KeyA', 'a', ['selectAll']);
  await withShortcut('KeyC', 'c', ['copy']);
  await new Promise((resolve) => setTimeout(resolve, 300));
  check('the text is on the clipboard', await run('navigator.clipboard.readText()'), 'Grüße 你');
  await run('navigator.clipboard.writeText("from outside")');
  await withShortcut('KeyV', 'v', ['paste']);
  check('text of another program can be pasted', await note(), 'from outside');
  await key('Escape', 'Escape');
  await stop(failures ? 1 : 0);
} catch (error) {
  console.error(error);
  await stop(1);
}
