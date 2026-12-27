<p align="center">
  <img src="assets/brand/logo.svg" width="150" alt="">
</p>

<h1 align="center">Supernova Browser</h1>

<p align="center">
  <b>A modern web browser for Volvo Sensus.</b><br>
  It opens today's web sites on the car's own screen, and turns any of them into an app beside the car's own.
</p>

<p align="center">
  <a href="https://github.com/sakramentas/supernova/actions/workflows/ci.yml"><img src="https://github.com/sakramentas/supernova/actions/workflows/ci.yml/badge.svg" alt="Checks"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/licence-MIT-7738ED" alt="Licence: MIT"></a>
  <img src="https://img.shields.io/badge/tested%20on-IHU%203.2-DF459D" alt="Tested on IHU 3.2">
</p>

| Home | A site as an app | The same app, bar hidden | Favorites |
|---|---|---|---|
| ![Home page](docs/images/home.png) | ![Saving a site](docs/images/save-site.png) | ![A site app](docs/images/site-app.png) | ![Favorites](docs/images/favorites.png) |

Supernova runs **inside** the head unit. No phone, no server, no mirroring: the car itself loads the page, runs its JavaScript and draws it.

Some older Volvos came with a simple browser, made for plain pages of text and pictures. Supernova is a new engine for the web of today: modern layouts, apps written in JavaScript, video, and sites that become apps of the car. As far as we know, it is the first of that kind for the IHU head units.

> [!CAUTION]
> This is unofficial software for a computer in a car. It can go wrong, and you use it at your own risk and without any warranty. Use it only while parked. Read [what is known to work](#status) first.

## Your favorites become apps

This is the heart of Supernova. Open a site, tap the star, and it moves into the car's **app tray**, with its own icon, its own name and its own login. It opens like any other app of the car, and it can fill the whole screen without any browser around it.

That turns a web page into the easiest way to make an app for this car:

- Your music server, your smart home or your calendar gets a tile.
- A club, a workshop or a charging network can offer an app without writing a line of Windows CE.
- Somebody can design a whole **mini operating system** as a web site: a home screen with clock, weather, media and shortcuts, in their own style. Everybody else installs it by typing an address.

You know HTML? Then you can make an app for a Volvo tonight. [Make a site for the car](docs/make-a-site-for-the-car.md) shows how, and the garage in the pictures is its [example](docs/examples/garage): three small files.

## What it can do

- **Open web sites.** HTML, modern CSS and JavaScript, also sites built with React, Vue and the like.
- **Turn a site into an app** in the app tray, with the site's own icon. Up to eight of them.
- **Keep you signed in.** Cookies and storage stay on the unit, and each site app has its own.
- **Play video and sound.** mp4, webm, mp3, HLS streams (`m3u8`) and IPTV channel lists (`m3u`). The picture shows only while the car is parked; the sound goes on.
- **Type quickly.** An on-screen keyboard that answers at once, because it is not part of the page.

What it cannot do: play Netflix and other protected films (DRM), play YouTube (not yet), show captchas or other pages inside pages, use WebGL or advanced Canvas APIs. Basic Canvas 2D drawing works on this branch. The [user guide](docs/user-guide.md#what-does-not-work) has the whole list.

## Install

You need a Volvo with Sensus and [Homebrew](https://github.com/aaayd/SPAppstore), the community's app store for its head unit (IHU).

**Which head units?** Supernova has been tested in a car with **IHU 3.2**. The others, **3.0 and 3.1, still need somebody to try them**. It may well work there: Supernova is built for the older processor of the 3.0 too, and runs on it in our simulator. [Read this first](docs/user-guide.md#ihu-30-and-31), and please [tell us](https://github.com/sakramentas/supernova/issues/new?template=car-report.yml) how it went.

1. In Homebrew, open **Repositories**, tap **Add repository** and type `sakramentas/supernova`.
2. Open **Apps**, choose **Supernova** and tap **Install**.
3. Open **Supernova** from the list of apps.

Do you have *Sensus Web*, the earlier name of this project? It becomes Supernova with the update; your favorites and site apps stay.

## Status

Supernova is **experimental**. We say exactly how far each part has been proven:

| Part | Proven in |
|---|---|
| Opening sites, turning a site into an app | a car with IHU 3.2 (version 0.4.0) |
| React sites, sign-in, video, the new design | the simulator of the head unit, not yet in a car |
| IHU 3.0 | the simulator, with the processor of that unit. Not yet tried in a car |
| IHU 3.1 | not tried yet |

Did you try it in a car? [Tell us how it went](https://github.com/sakramentas/supernova/issues/new?template=car-report.yml). A report from a car is worth more than any test here.

## Build it

You need Linux on x86-64 with clang, lld, llvm, make, Node.js 22 and Python 3.10 or newer.

```sh
git clone https://github.com/sakramentas/supernova && cd supernova
make setup        # downloads the pinned toolchain and libraries, once
make desktop      # the same engine for your computer, for quick work
make test         # all automated tests
make package      # build/supernova.zip, for the car
```

[Getting started](docs/contributing/getting-started.md) goes on from there. You do not need a car to contribute: the engine runs on your computer, and a simulator runs the real program of the head unit.

## How it works, in one minute

The head unit runs Windows CE 7, whose compiler is from 2008 and cannot build a modern web engine. So the engine is built as an ordinary *Linux* program and carried inside a small Windows CE program that answers its few questions: give me memory, what time is it, fetch this address. The engine does not notice that it is not on Linux.

```text
 web site ──► host (network, files, screen) ──► engine ──► picture ──► screen
                                                 ├─ QuickJS     runs the JavaScript
                                                 ├─ linkedom    keeps the page's tree (DOM)
                                                 ├─ litehtml    decides where everything goes
                                                 └─ plutovg     paints it
```

The [architecture overview](docs/architecture/overview.md) tells the story with all its parts.

## Take part

Every kind of help counts: code, a report from your car, a translation, a better sentence in these pages. Start with [CONTRIBUTING.md](CONTRIBUTING.md) and be kind to each other ([code of conduct](CODE_OF_CONDUCT.md)). Ideas for bigger steps are in the [roadmap](docs/roadmap.md). Security problems go [this way](SECURITY.md), not into an issue.

## Documentation

- For drivers: [user guide](docs/user-guide.md), [privacy](docs/privacy.md)
- For web developers: [make a site for the car](docs/make-a-site-for-the-car.md)
- For contributors: [all documents](docs/README.md)

## Thanks

Supernova stands on the work of others: [aaayd](https://github.com/aaayd/SPAppstore) opened the head unit to the community with Homebrew; [AYastrebov](https://github.com/AYastrebov/sensus-apps) showed how to put a picture of one's own on its screen, and our host began with that MIT code; and [QuickJS-ng](https://github.com/quickjs-ng/quickjs), [linkedom](https://github.com/WebReflection/linkedom), [litehtml](https://github.com/litehtml/litehtml), [plutovg](https://github.com/sammycage/plutovg), [BearSSL](https://www.bearssl.org) and [FFmpeg](https://ffmpeg.org) do the heavy work.

## Licence

[MIT](LICENSE). The libraries keep their own licences, which are in [third_party/LICENSES.txt](third_party/LICENSES.txt); FFmpeg is under the LGPL 2.1 or later.

Supernova is an independent community project. It has no connection with Volvo Cars, Google, Netflix or any site or brand named here; their names and logos belong to them.
