# Roadmap

What we would like to do, roughly in this order. Nothing here is a promise. If something appeals to you, say so in an issue, and take it.

## Next: a menu

- **One button with everything about the page**, in the browser and in the site apps: zoom, mobile or desktop view, find in page, reload.

## Proven in cars

- Reports from cars for the current version: does it install, open sites, play video, how fast is it?
- Measure on the unit where the time goes; the log has the numbers.

## Faster

- **Keep the programs of sites on the unit.** Their files have a new name for every version, so they never change. The second visit would need neither download nor compilation.
- **Read HTML in C++**, as we do with CSS already. Today JavaScript does it.
- **Lay out only what has changed.** Today every change lays out the whole page.
- **One engine for all site apps** in place of a copy in each.

## More of the web

- `click()` from a page's program follows a link and sends a form, as in other browsers
- `iframe`, and with it captchas and embedded players
- `WebSocket`
- `canvas`
- Subtitles; changing the quality of a stream when the connection gets worse
- YouTube: its embeddable player starts in our engine, but it needs `MediaSource` and a declared identity of the app

## More of the car

- **The head unit's language and night setting** as defaults. [AYastrebov's showcase](https://github.com/AYastrebov/sensus-slint) reads both.
- **Films from a USB stick.** Sticks appear as folders named `\UH…`; the same author's file manager reads them.
- **Older units.** The IHU 3.0 has an older processor (Cortex-A9) without some instructions that our compiler uses. The engine would have to be built for it, and somebody with such a car would have to try it.

## For people

- Back with a swipe from the edge of the screen
- The icons of sites in favorites and quick access
- Supernova's own pages in more languages
- A light theme

## Not planned

- Getting around DRM, moving pictures while driving, starting with the car, a server that sees what people do.
