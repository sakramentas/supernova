# Changelog

All notable changes, newest first. The format follows [Keep a Changelog](https://keepachangelog.com), and versions follow [Semantic Versioning](https://semver.org). "Car" and "simulator" say where a version has run.

## [Unreleased]

## [0.7.4] – 2026-12-27

*Simulator only.*

### Fixed

- **Many pages could not be scrolled in 0.7.2 and 0.7.3.** A page may keep the finger for itself, as a map does. Those versions also believed pages that say so for the whole document by habit; every browser ignores that.
- Under a fixed bar, an open menu or a wide shadow was cut off after a few lines.
- On a map or a game, a site app's hidden toolbar could not be brought back. A pull from the upper edge of the page does it now.
- Workers failed in most sites: they had no timers, no console and 16 ms for an answer. They have two seconds now, and an error in one no longer ends it.
- Texts written with several calls of `document.write` appeared in reverse order.

### Added

- Canvas: gradients, dashed lines, line ends, ellipses, rounded rectangles and the even-odd rule. Chart.js and ECharts draw their charts.

### Changed

- The log has one line about the frames in ten seconds instead of ten, so that a film does not fill it.
- The list no longer offers the package of 0.7.1. By mistake it had been built with unfinished changes that are not in the source of that version.

## [0.7.3] – 2026-12-27

*Desktop and simulator only.*

### Changed

- The browser combines the scrolling, image and scripting changes from the engine preview with the page recovery and audio changes from 0.7.1.
- The head unit can update the browser in place from either build. The list keeps the corrected package of 0.7.1 and the original 0.7.2 preview.

### Fixed

- The engine preview could open full screen without its tabs. The browser now checks the space for Home, Favorites, Media and Settings again when the tile grows.
- The release tool can find the source of an older package that first reached the main branch together with a newer one.

## [0.7.2] – engine preview

*The preview ran in a car with IHU 3.2. The later change for opening a tile full screen is in 0.7.3.*

### Changed

- Scrolling can reuse the page under fixed and sticky controls. Compatible text and position changes reuse the layout tree.
- The engine shares time between timers and drawing, and waits for Qt to take a pending frame.
- The preview includes the recovery and audio changes from 0.7.1 and keeps the same app ID.

### Added

- Still WebP images, responsive image selection, basic Canvas 2D drawing and limited classic workers.
- An ARM scroll benchmark and a log of display swap intervals for tests in a car.

## [0.7.1] – 2026-12-27

*Simulator only. The mistakes that it repairs were seen in a car.*

### Fixed

- **A heavy page could end the whole app, and the unit's button then left a black screen** until the car had slept. A log from a car has shown the reason: the engine stopped at 64 MB of memory, although the unit had more than 1400 MB free, and the program ended while its tile was open. The unit does not notice that; it goes on asking an app that is gone.
  - The engine may take 256 MB now.
  - If a page still brings the engine down, by its size or by a mistake of ours, only the engine starts anew. The app goes on answering the unit, and the page says what has happened. The same goes for the media player.
  - The app does not end itself any more while it is on the screen, even if the unit takes long to answer.
- **Videos were not heard; the radio went on.** The car plays one source at a time, and Supernova never asked to be that source. Now it does. When you switch the radio on or a call comes, the video pauses, and after the call it goes on. A muted video leaves the radio alone. Your site apps get this with **Update** on the Favorites tab.
- **The tabs at the lower end of the start page were missing at first.** The unit opens the app as a tile, where there is no room for them, and nobody asked again when the tile became the full screen.

### Changed

- The logs of site apps have names of their own on the USB stick, such as `Supernova-F0.log`. Before, the app that was open last wrote over the others.

## [0.7.0] – 2026-12-27

*Ran in one car with IHU 3.2. A heavy page still left a black screen, and videos were not heard: see 0.7.1.*

### Added

- **A menu** behind three dots in the toolbar, in the browser and in every site app:
  - **Zoom** from 50 to 300 %. The page is laid out anew, so no line runs off the side.
  - **Mobile or desktop view.** The desktop view asks the site for its page for computers and gives it a window of 1024 pixels.
  - **Find in page**, whatever the capitals and accents.
  - The way to make the site an app.
- Zoom and view are kept for each site.

### Changed

- The browser calls itself a mobile one when it asks a site for a page (`Mobile` in the user agent), as long as the desktop view is not chosen.
- Pages hear of every scrolling when it has come to rest, also after a quick swipe and when a script has scrolled. Pages that load more at their end need this.
- Pages come up faster and need less memory. On the front page of a big public site, a change takes a quarter of the time that it took before, and its scripts need 22 MB in place of 30.
- A page that does not come to an end is stopped, and a dialog says so. A finger on Back, Home or Reload does not wait for the page any more.

### Fixed

- **The unit's button left a black screen while a heavy page was open**, and only a restart of the car helped. We found not one cause but a chain, and have taken out every link that we know. The simulator agrees; whether the car does, too, somebody has to see:
  - Boxes in boxes in boxes were laid out again and again, twice as often with every level. A dashboard with a dozen levels took 28 seconds; now it takes 0.04.
  - While a page was busy, the unit could not load the pictures of its own screens. Now Supernova comes after everything else in the unit.
  - A program that hangs ends by itself after 8 seconds and leaves a note for us in `Supernova-trouble.log`.
  - The app waited for the drive at every line of its log.
  - Pictures were never thrown away.
  - Hidden pages went on working at full speed.
- Pages that need too much memory became white without a word. Now there is a notice, and the browser goes on.
- **The icon in the app tray could be gone after such a restart.** Every app now looks after its own icon when it is opened and writes it again if it is missing.
- A finger on a page that hides itself while it loads ended the app.
- Line breaks after a space were lost in texts with `white-space: pre-line`, which many chats use.
- Icons from fonts that sites bring along were shown as small boxes with a number in them. Now there is nothing.
- **Videos and channel lists from the internet opened as a white page**, since 0.6.0. Only the bundled films worked.
- A channel list with `#EXT-X-SESSION-DATA` in it was taken for one single stream.
- For a channel at an `http://` address the player now says that the car lets only https out.
- `<main>`, `<address>`, `<details>` and `<search>` were not blocks of their own. Where a page did not say so itself, their padding and background were wrong.
- Scripts got no size and a wrong place for links and words in a text, and for rows of a table. Menus that open beside a link stood in the wrong place.
- After scrolling, scripts got wrong places for elements with `position: fixed`.
- Hyphens that say only where a word may be broken (`&shy;`) were shown in the middle of words.

## [0.6.0] – 2026-12-26

*Car (IHU 3.2), where heavy pages could freeze it, see 0.7.0.* The first version as an open project, with a new name and look. It was called Sensus Web before; installed copies are updated in place.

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

[unreleased]: https://github.com/sakramentas/supernova/compare/v0.7.4...main
[0.7.4]: https://github.com/sakramentas/supernova/releases/tag/v0.7.4
[0.7.3]: docs/releases/0.7.3.md
[0.7.2]: docs/releases/0.7.2.md
[0.7.1]: docs/releases/0.7.1.md
[0.7.0]: https://github.com/sakramentas/supernova/releases/tag/v0.7.0
[0.6.0]: https://github.com/sakramentas/supernova/commits/e8a4737
