# Changelog

All notable changes, newest first. The format follows [Keep a Changelog](https://keepachangelog.com), and versions follow [Semantic Versioning](https://semver.org). "Car" and "simulator" say where a version has run.

## [0.6.0] – 2026-12-26

*Simulator only.* The first version as an open project, with a new name and look. It was called Sensus Web before; installed copies are updated in place.

### Added

- New design: home page with search and quick access, tabs for favorites, media and settings, new keyboard and toolbar.
- Site apps can hide the toolbar, so that the site has the whole screen. Pulling the page down brings it back.
- Site apps use the site's own favicon, also small and old ones (`.ico`), and a letter only if there is none.
- **Update** on the Favorites tab gives an installed site app the new version, and a new name or icon if you like. Sign-ins stay.
- A setting for the language that sites are asked for.
- Lists of opened videos and channel lists.
- The store offers it for IHU 3.0 and 3.1 too. It runs in the simulator with the processor of the 3.0; nobody has tried it in such a car yet.
- Documentation, contribution guide, continuous integration.

### Changed

- Everything is in English: the app, the code and the documents.
- The code is split into small parts with one task each.
- Icons have the margin that the head unit's menu needs; before, they could cover the name.

### Fixed

Sites:

- What a page stored less than half a second before it was left got lost. This could break sign-ins.
- `window.location = address` did nothing.
- A `<canvas>` stopped the whole page. Now only the drawing is missing.
- Programs that a page added while it was starting could get lost.
- Texts, queries and files that a page sent with `XMLHttpRequest` had no `Content-Type`.
- The keyboard stayed closed for a field that the page had already chosen; `blur()` had no effect; `reset()` emptied fields that had a first value.

Network:

- After a redirect to another site, that site could see the `Authorization` header that was meant for the first one.
- Some empty answers (204 and 304) and answers with fields at their end waited until the time limit.

Video:

- After full-screen video that began in the open tile, the end of the page could not be reached.
- A bundled video of more than about 3 MB did not play.

## 0.5.0-lab

*Simulator only.*

- Sites that are programs, such as React apps, open: `import()` on demand, typed text reaches React, `alert`/`confirm`/`prompt`, `<dialog>`.
- Many corrections of CSS: percentage heights, `aspect-ratio`, `<details>`, `env()`, `100dvh`, variables in SVG.
- An explanation and another search when a site asks for a captcha.
- Slow connections: the time limit counts silence, not the whole download.

## 0.4.0-lab

*Ran in one car with IHU 3.2.*

- A web site becomes an app of its own on the head unit's home screen.
- Cookies: sign-ins last.

## 0.3.1-lab

- Opens the way to the internet also on units that lack one Windows function; before, every site ended in "error 1" there.

## 0.3.0-lab

*Ran in one car with IHU 3.2, without internet access.*

- Video and sound: mp4, webm, HLS, channel lists.

## 0.2.0-lab

- About 50 times faster keyboard, a back button, full screen, and tapping a field no longer minimises the app.

## 0.1.0-lab

*Ran in one car with IHU 3.2.*

- First version: HTML, CSS and JavaScript on the head unit.

[0.6.0]: https://github.com/sakramentas/supernova/commits/main
