// SPDX-License-Identifier: MIT
//
// The borders of the runtime: everything that it shares with the engine (src/engine/engine.cpp),
// with the DOM library and with our own pages. The names here are fixed, the other side uses them.
//
//   __native    functions of the engine, for the runtime         -> `native` below
//   __hooks     functions of the runtime, for the engine         -> main.js, described below
//   __change    what the DOM library notes down about changes    -> page/changes.js
//   supernova   what our own pages may do beyond the web's APIs  -> site-app/supernova-api.js
//
// The engine takes __native and __hooks away from the global object as soon as the runtime has
// started, before the first script of a page runs. So __native can only be read while the modules
// are loaded, which is what this file does.
//
// Everything runs on one thread. The engine waits for a hook to return, and then runs the pending
// promise jobs.

/**
 * @typedef {object} Native
 *
 * The page's picture
 * @property {(html: string) => void} setDocument
 *   Replaces the document that is shown. It is laid out when the present renderDocument hook
 *   returns, not before.
 * @property {(css: string) => void} setStyles
 *   Replaces the page's style sheets, all in one text. Reading them again is expensive.
 * @property {(css: string) => string} lowerCss
 *   Translates modern CSS into what the layout library knows (src/engine/css_compat.h).
 * @property {(nodeNumber: number) => (number[] | null)} elementBox
 *   [x, y, width, height] of a node in the window, or null if it is not shown. Calls the
 *   renderDocument hook first, so the answer is never out of date.
 * @property {() => number[]} viewport
 *   [width, height, how far it is scrolled down, height of the document]
 * @property {(y: number) => void} scrollTo
 *   Scrolls the document. Calls the renderDocument hook first.
 * @property {(url: string, bytes: ArrayBuffer | null) => void} setImage
 *   Brings a picture that the imageWanted hook has asked for; null when there is none.
 *
 * The network and the unit's files
 * @property {(id: number, method: string, url: string, headers: string, body: ArrayBuffer | null,
 *   allowCached: 0 | 1) => void} fetch
 *   Starts a request. The answer comes through the fetchDone hook with the same id, of which the
 *   engine keeps 20 bits. `headers` are lines that end with "\r\n".
 * @property {(name: string) => (ArrayBuffer | null)} readFile
 *   A file of the app or of its data folder.
 * @property {(name: string, text: string) => boolean} writeFile
 * @property {(url?: string, newCookie?: string) => string} cookies
 *   With a URL, the cookies that the scripts there may see. With a cookie in the syntax of
 *   document.cookie as well, stores it. Without arguments, deletes all cookies of all sites.
 *
 * Where we are
 * @property {(url: string, replace: 0 | 1, postBody?: string) => void} navigate
 *   Opens another page. replace: it takes the place of this one in the list of visited pages.
 *   postBody: the data of a form that is sent with POST.
 * @property {(pages: number) => boolean} goBack
 *   Goes back to a page before this one. False if there is none.
 * @property {(url: string, title: string, isSaved: boolean, canStepBack: boolean) => void} setAddress
 *   Tells the toolbar where we are, whether its star is filled, and whether the page has history
 *   steps of its own to go back to.
 *
 * What the browser draws around the page
 * @property {(kind: number, value: string, hint: string, nodeNumber: number) => void} showKeyboard
 *   Opens the keyboard for a field and scrolls the field into view. kind is one of KEYBOARD in
 *   input/keyboard.js; below zero it closes the keyboard. What is typed comes through textTyped.
 * @property {(labels: string[], selected: number, nodeNumber: number) => void} showList
 *   Opens the list of a <select>. The choice comes through textTyped with the key "chosen".
 *
 * Video
 * @property {(command: number, value?: number, url?: string, headers?: string,
 *   nodeNumber?: number) => void} media
 *   An order for the media player. command is one of COMMAND in video/constants.js.
 *
 * Site apps: web sites with a tile of their own on the unit's home screen
 * @property {(command: number, id: number, name: string, url: string, picture: ArrayBuffer | null,
 *   letter: string, colour: number) => number} siteApp
 *   command is one of COMMAND in site-app/supernova-api.js. Without a picture the icon shows the
 *   letter on the colour (0xAARRGGBB).
 * @property {() => string} siteApps
 *   The installed site apps and the progress of the last order, as JSON (engine_api.h).
 *
 * Scripts
 * @property {(code: string, name: string, isModule: 0 | 1) => boolean} evalScript
 *   Runs a script of the page. An error in it is logged by the engine and does not come here;
 *   the answer is then false.
 * @property {(from: string, name: string, token: object) => void} finishImport
 *   Goes on with an import() of the importModule hook, now that the module's text is there.
 * @property {() => string} firstError
 *   The first script error of this page, or an empty string.
 *
 * Small things that QuickJS does not have
 * @property {(line: string) => void} log
 * @property {() => number} now  A millisecond clock with an arbitrary start.
 * @property {(buffer: ArrayBuffer) => void} fillRandom
 * @property {(bytes: ArrayBuffer) => string} decodeUtf8
 * @property {(text: string) => ArrayBuffer} encodeUtf8
 */

/**
 * @typedef {object} Hooks
 *
 * What the engine calls. main.js puts them together.
 * @property {(url: string, html: string, standsForMedia: boolean) => void} startPage
 *   Called once, right after the runtime has started. standsForMedia: the page is one of ours
 *   that plays the media file at this address.
 * @property {(now: number) => number} runTimers
 *   Called all the time. Returns the milliseconds until the next call is due.
 * @property {() => void} renderDocument
 *   Hands over the document with setDocument, if it has changed.
 * @property {(kind: 'down' | 'up' | 'cancel', nodeNumber: number, x: number, y: number) => void}
 *   pointerEvent  A finger. A drag that scrolls the page ends with "cancel".
 * @property {(text: string, key: string) => (string | undefined)} textTyped
 *   key is a character, "Backspace", "Enter", "blur" (the keyboard was closed) or "chosen" (text
 *   is then the number of the option). For a character, text is all that is in the keyboard's line
 *   now, and the answer is what the field holds after the page has had its say.
 * @property {(url: string) => boolean} openFragment
 *   The person has asked for this address. If it is a place in the open page ("...#place"), goes
 *   there without loading the page again and returns true.
 * @property {() => boolean} historyBack
 *   The toolbar's back button. False if the page has no step of its own to go back to.
 * @property {() => void} starPressed  The toolbar's star.
 * @property {(url: string) => void} imageWanted  Answered with setImage.
 * @property {(id: number, status: number, headers: string, body: ArrayBuffer) => void} fetchDone
 *   A status of 0 or less: no answer; headers may say why.
 * @property {(from: string, name: string) => string} resolveModule
 * @property {(url: string) => (string | null)} moduleSource
 * @property {(from: string, name: string, token: { reject: (error: Error) => void }) => void}
 *   importModule  A script has called import(). Answered with finishImport or token.reject.
 * @property {(report: number[]) => void} videoStateChanged  See readReport in video/player.js.
 * @property {(control: string, value: number) => void} videoControl
 *   One of our buttons on a video: play, seek, step, mute, solo (full screen) or allow (the person
 *   has confirmed that the car is parked).
 * @property {() => void} resized
 * @property {() => void} scrolled
 * @property {() => void} pageLeft
 *   The last call: the page is about to be thrown away. Tells it so and saves its storage.
 */

/** @type {Native} */
export const native = __native;
