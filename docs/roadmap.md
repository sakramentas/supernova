# Roadmap

What we would like to do, roughly in this order. Nothing here is a promise. If something appeals to you, say so in an issue, and take it.

## Proven in cars

- Reports from cars for the current version: does it install, open sites, play video, how fast is it?
- Measure on the unit where the time goes; the log has the numbers.

## Faster

- **Keep the programs of sites on the unit.** Their files have a new name for every version, so they never change. The second visit would need neither download nor compilation.
- **Take over what a page has compiled.** Scripts of big sites need seconds just to be read.
- **Read HTML in C++**, as we do with CSS already. Today JavaScript does it.
- **Lay out only what has changed.** Simple words and pixel offsets reuse the tree. Structural changes still need a full snapshot.
- **One engine for all site apps** in place of a copy in each.

## More of the web

- `:lang()` in style sheets
- `click()` from a page's program follows a link and sends a form, as in other browsers
- `iframe`, and with it captchas and embedded players
- `WebSocket`
- `@font-face`: many sites have their icons in a font of their own
- WebGL, the rest of Canvas 2D (`Path2D`, patterns, shadows) and a compositor for moving map tiles
- Subtitles; changing the quality of a stream when the connection gets worse
- YouTube: its embeddable player starts in our engine, but it needs `MediaSource` and a declared identity of the app

## More of the car

- **The head unit's language and night setting** as defaults. [AYastrebov's showcase](https://github.com/AYastrebov/sensus-slint) reads both.
- **Films from a USB stick.** Sticks appear as folders named `\UH…`; the same author's file manager reads them.
- **IHU 3.0 and 3.1.** Supernova is built for the older processor of the 3.0 (Cortex-A9) as well, and runs on it in the simulator. What is missing is somebody who tries it in such a car and tells us.

## For people

- Back with a swipe from the edge of the screen, and a way forward
- *Sign out of this site* in the menu
- Dark pages at night, also for sites that have none
- The icons of sites in favorites and quick access
- Supernova's own pages in more languages
- A light theme

## Not planned

- Getting around DRM, moving pictures while driving, starting with the car, a server that sees what people do.
