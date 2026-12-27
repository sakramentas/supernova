// SPDX-License-Identifier: MIT
//
// The JavaScript runtime: what a page expects around it. The DOM itself is linkedom's; window,
// events, timers, requests, storage and so on are made here. Nothing here draws: when the page
// has changed, the engine gets a batch of text edits or a new HTML snapshot (page/render.js).
//
//   dom/        members and classes of the DOM that linkedom lacks
//   input/      touches, the keyboard, the focus
//   net/        requests and addresses
//   page/       this page: its start, scripts, sheets, history, rendering, our dialogs
//   platform/   what else stands on the global object: timers, storage, Intl
//   site-app/   saving sites, and what our own pages may do
//   video/      <video> and <audio>
//
// The engine starts all this anew for every page, on a slow processor. So nothing may be done
// here that can wait until a page asks for it. native.js describes the borders to the outside.
import './page/changes.js'; // must be the first: linkedom writes to it
import { fire, fireAtWindow } from './dom/events.js';
import { receivePointer } from './input/pointer.js';
import { receiveTyping } from './input/typing.js';
import { finishRequest } from './net/requests.js';
import { stepBack } from './page/history.js';
import { loadImage } from './page/images.js';
import { importModule, resolveModule, takeModuleSource } from './page/modules.js';
import { openFragment } from './page/navigation.js';
import { renderAnew, renderIfChanged } from './page/render.js';
import { startPage } from './page/start.js';
import { page } from './page/state.js';
import { stopPageScripts } from './page/too-heavy.js';
import { pageConsole } from './platform/console.js';
import { installIntl } from './platform/intl/install.js';
import { saveStorageNow } from './platform/storage.js';
import { runTimers } from './platform/timers.js';
import { saveThisSite } from './site-app/save-site.js';
import { pressControl, receiveReport } from './video/player.js';

globalThis.console = pageConsole;
installIntl();

/** @type {import('./native.js').Hooks} */
globalThis.__hooks = {
  startPage,
  runTimers,
  renderDocument: renderIfChanged,
  pointerEvent: receivePointer,
  textTyped: receiveTyping,
  openFragment,
  historyBack: stepBack,
  starPressed: saveThisSite,
  imageWanted: loadImage,
  stopPageScripts,
  fetchDone: finishRequest,
  resolveModule,
  moduleSource: takeModuleSource,
  importModule,
  videoStateChanged: receiveReport,
  videoControl: pressControl,
  resized() {
    renderAnew();
    fireAtWindow('resize');
  },
  zoomed() {
    renderAnew();
    fireAtWindow('resize'); // the window has another size in the page's eyes
  },
  scrolled() {
    fireAtWindow('scroll');
    fire(page.document, 'scroll', {}, false);
  },
  pageLeft() {
    fireAtWindow('pagehide', { persisted: false });
    saveStorageNow(); // last, since the page may have stored something just now
  },
};
