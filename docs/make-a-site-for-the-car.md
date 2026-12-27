# Make a site for the car

Any web site can become an app on the head unit. This page helps you to make one that feels as if it had always been there: a dashboard for your smart home, a remote for your music server, or a whole home screen in your own style.

There is nothing to compile and nothing to sign. You put a page on a web server, open it in Supernova, tap the star, and it is an app.

## A first app

Put this on any server with https, for example GitHub Pages:

```html
<!doctype html>
<html lang="en">
  <head>
    <meta charset="utf-8">
    <title>My Garage</title>
    <meta name="application-name" content="Garage">
    <meta name="theme-color" content="#7738ed">
    <link rel="apple-touch-icon" href="icon-180.png">
    <style>
      body { margin: 0; background: #0a0a0e; color: #fff; font-family: Inter, sans-serif; }
      h1 { padding: 32px; font-size: 48px; }
      .tiles { display: grid; grid-template-columns: 1fr 1fr; gap: 16px; padding: 0 24px; }
      button { height: 160px; border: 0; border-radius: 24px; background: #211f2c; color: #fff; font-size: 26px; }
    </style>
  </head>
  <body>
    <h1 id="clock"></h1>
    <div class="tiles">
      <button onclick="fetch('/api/door', { method: 'POST' })">Open the door</button>
      <button onclick="fetch('/api/light', { method: 'POST' })">Light</button>
    </div>
    <script>
      const show = () => {
        const time = new Date().toLocaleTimeString([], { hour: '2-digit', minute: '2-digit' });
        document.getElementById('clock').textContent = time;
      };
      show();
      setInterval(show, 1000);
    </script>
  </body>
</html>
```

Open its address in Supernova, tap the star, then **Add to the car's home screen**.

A fuller one is in [examples/garage](examples/garage): clock, tiles, a player bar.

| In the browser's window, as an app | With the bar hidden |
|---|---|
| ![The garage example with the toolbar](images/site-app-with-bar.png) | ![The same with the toolbar hidden](images/site-app.png) |

## The name and the icon

| Supernova looks for | in this order |
|---|---|
| the name | `short_name` or `name` of the web app manifest, `<meta name="apple-mobile-web-app-title">`, `<meta name="application-name">`, `og:site_name`, the title |
| the icon | icons of the manifest, `apple-touch-icon`, `rel="icon"`, `/apple-touch-icon.png`, `/favicon.ico` |
| the colour behind a letter, if there is no icon | `<meta name="theme-color">` |

A square PNG of 180 × 180 pixels without transparent corners looks best. A name of up to 12 letters fits under it.

## The screen

| | Width × height |
|---|---|
| with Supernova's toolbar | 748 × 792 |
| toolbar hidden by the driver | 748 × 856 |
| open tile on the car's home screen | 748 × 333 |
| desktop view | 1024 wide, shown smaller |

- **Design for a finger in a car**: buttons at least 80 pixels high, text at least 22 pixels, few things on one screen, strong contrast.
- **Let the layout breathe**: `100vh` follows the height above, so test them. People can also zoom, which makes the window smaller for your page, as in every browser.
- **Dark is kind at night.** The screen shows 65,536 colours, and very dark greys can turn green; the ones in [our palette](brand.md#colours) are tested.
- **Animate little.** Each change is laid out and painted by a small processor. A clock that ticks is fine, a moving background is not.

## What you can use

| Works | Does not work yet |
|---|---|
| HTML, flexbox, grid, custom properties, nesting, modern colours, Canvas 2D | WebGL; `Path2D`, patterns, shadows and `toDataURL` of a canvas |
| SVG, PNG, JPEG, still WebP, GIF (first picture) | AVIF pictures, animated WebP, `iframe` |
| ES modules, `import()`, async functions, `Intl` | `WebSocket`: ask again with `fetch` every few seconds |
| React, Vue, Preact, two classic workers at a time | service workers, module workers, `fetch` in a worker, notifications |
| `fetch`, cookies, `localStorage`, `history` | geolocation, camera, microphone |
| `<video>` and `<audio>`: mp4, webm, mp3, HLS | uploads of files |
| forms, the on-screen keyboard, `<dialog>` | multi-touch |
| `touch-action: none`, or `preventDefault()` in a listener for touches with `{ passive: false }`: the page keeps the finger | |

[CSS support](architecture/css-support.md) has the details. The memory of a page's scripts ends at 32 MB; a page of a few hundred elements is quick, one of ten thousand is slow.

**Everything must be on https with port 443** and a certificate that browsers trust. The car lets nothing else out. A device in your home therefore needs a tunnel or a proxy with a real certificate.

## Know that you are in the car

```js
const inCar = navigator.userAgent.includes('Supernova');
```

The whole text is `Mozilla/5.0 (Windows CE 7; ARM; Mobile) Supernova/0.7.4`. When somebody chooses the desktop view, it is `Mozilla/5.0 (X11; Linux armv7l) Supernova/0.7.4`.

Use it to choose a larger layout. Please do not lock other browsers out.

## Try it without a car

The desktop program shows your page exactly as the car would, in pictures:

```sh
build/desktop/supernova build/stage https://example.com/ wait:2000 shot:out/car.png
build/desktop/supernova --open-tile build/stage https://example.com/ wait:2000 shot:out/tile.png
```

[Getting started](contributing/getting-started.md) shows how to build it.

## Give it to others

**By address.** Whoever has Supernova types your address and taps the star. Updates of your site are there at once, because it is a web site.

**As a package.** You can also make a complete app of your site and offer it in your own Homebrew repository. Then people do not need Supernova itself:

```sh
make package                         # once
deps/venv/bin/python tools/build/package.py garage.zip \
  --site https://example.com/ --name Garage --id 0xC5 --part 99000999AA
```

Choose a number from `0x50` to `0xEF` that no other app has. The [store's documentation](https://github.com/aaayd/SPAppstore) says how to publish a package.

## Be a good passenger

- Do not show anything that needs reading or typing while driving, and no moving pictures. Supernova hides films while the car moves; your page has to do its part.
- Say what you store. People sign in on a screen that others in the car can see.
- Test with a slow connection. A garage has thick walls.
