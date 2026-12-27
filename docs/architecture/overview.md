# Architecture overview

This page explains the whole of Supernova once, from the problem to the parts. The other pages in this folder go deeper into one part each.

## The problem

The head unit is a computer from another time: Windows Embedded Compact 7, an ARM processor, little memory. Apps on it are made with a compiler from 2008. A modern web engine is millions of lines that this compiler does not understand, and the unit is far too small for Chrome or WebKit.

Two ideas make a browser possible anyway:

1. **Small libraries instead of a big engine.** Each does one job well: run JavaScript, lay out boxes, paint shapes. We are the glue.
2. **A Linux program inside a Windows program.** The libraries want a modern compiler, and that one makes Linux programs. So we let it, and answer the few questions such a program asks its system. Think of a ship in a bottle: the bottle is all that Windows sees. [Linux on Windows CE](linux-on-ce.md) shows how the ship gets in.

## The parts

```text
┌─ web.exe ─────────────────────────────────────────────────────────────┐
│                                                                       │
│  host  (src/host, C, Windows CE)                                      │
│    window and touch · network, TLS, cookies · files · installs apps   │
│        │                                     │                        │
│        │ src/abi/engine_api.h                │ src/abi/media_api.h    │
│        ▼                                     ▼                        │
│  engine  (src/engine, C++, "Linux")     player  (src/media, "Linux")  │
│    toolbar, keyboard · layout, paint       FFmpeg: video and sound    │
│        │                                                              │
│        │ __native and __hooks                                         │
│        ▼                                                              │
│  runtime  (src/runtime, JavaScript)                                   │
│    DOM, events, fetch, storage: what a page expects of a browser      │
│        │                                                              │
│        ▼                                                              │
│  the page's own scripts                                               │
└───────────────────────────────────────────────────────────────────────┘
```

| Folder | What it is | Knows about |
|---|---|---|
| `src/abi` | the two interfaces, as C headers | nothing |
| `src/host` | the Windows program: window, network, files, installing | the head unit |
| `src/platform` | the "Linux" that engine and player see | the host's few functions |
| `src/engine` | pages: layout, painting, scripts, and the interface around them | `EngineHost`, nothing of Windows |
| `src/runtime` | the web APIs in JavaScript | the engine's `__native` functions |
| `src/media` | the player | `media_api.h` |
| `src/pages` | our own pages: home, saving a site, the player page | the page object `supernova` |
| `src/desktop` | a second host for your computer | the same `EngineHost` |

**The most important rule:** engine and host know only `src/abi`. That is why the same engine runs on your computer with `src/desktop` around it, and why most work needs neither a car nor the simulator.

## The life of a page

What happens between a tap on *Go* and the picture:

1. **Address.** The engine makes a URL of what was typed, or a search, and calls `EngineHost.navigate`. With it goes whether the person wants the site's page for computers; the host names us accordingly (`src/abi/user_agent.h`).
2. **Network.** The host's network thread opens the way out of the unit, connects, checks the certificate, adds cookies, and hands the answer over in the main thread.
3. **A new world.** The engine throws the old page's JavaScript context away and starts the runtime in a new one. It is stored as bytecode, so this takes a moment only.
4. **The tree.** The runtime parses the HTML into a DOM, runs the scripts, and asks for style sheets, scripts and pictures.
5. **Modern CSS becomes older CSS.** `css_compat` rewrites what litehtml does not know, such as `oklch()` or nested rules.
6. **Layout.** The runtime writes the tree as HTML, and litehtml computes where each box goes.
7. **Paint.** The page is painted in bands of 32 lines. Each band has a checksum of what is in it; only bands whose checksum changed are painted again. That is why scrolling is cheap.
8. **Screen.** The host copies the lines that changed to the window.

Timers, touches and network responses drive further updates. Simple word edits and movements reuse layout objects. Canvas drawing updates a native surface. [Rendering](rendering.md) explains when a fresh snapshot is needed.

## Who comes first

There is one processor for everything, so the order matters. A finger always wins:

1. toolbar, keyboard, menu and lists. They are not part of the page but painted directly (`src/engine/ui`), so a key lights up at once even when the page is slow
2. scrolling, from bands that are painted already
3. scripts and layout
4. painting bands ahead, when there is nothing else to do

Video is apart: its player has a thread of its own, and the graphics chip puts the picture into the window. [Media](media.md) tells how.

## What protects the unit

The app is a guest in the car. The protections are described in [SECURITY.md](../../SECURITY.md) and [the head unit](head-unit.md); in short: limits for memory and time of a page, a place at the very end of the processor's queue, an engine that [fails alone](head-unit.md#when-the-engine-fails), so that the app never leaves the unit without an answer, no access from pages to anything but the web, a note on the disk before each risky first try so that a crash is not repeated, and no service that starts with the car.

## Sizes to keep in mind

| | |
|---|---|
| Window, full screen | 748 × 856 pixels, 65,536 colours |
| Open tile | 748 × 576, of which the upper 179 lines belong to the unit |
| Toolbar | 64 lines, of which 4 are the loading line |
| Main JavaScript runtime | 32 MiB limit |
| Classic workers | up to two independent runtimes, each limited to 6 MiB |
| Decoded images and canvas surfaces | 24 MiB shared target, of which up to 8 MiB for canvas pixels |
| Package | about 6 MB, 14 MB unpacked |
