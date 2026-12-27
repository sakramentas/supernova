# Rendering: how a page becomes pixels

This page follows a page from the DOM to the screen and explains the one idea that makes scrolling smooth on a slow processor: [the band cache](#the-band-cache). What happens to style sheets on the way is told in [CSS support](css-support.md).

```text
runtime (JavaScript)      DOM ──► one string of HTML        style sheets ──► modern() ──► PageStyles
                                       │                                                      │
View::set_html, styles()               ▼                                                      ▼
litehtml                          elements  ◄──────────────── which rules hold for which element
View::layout                           │
litehtml                               ▼
                                  boxes with a place and a size
View::paint                            │  litehtml walks through them and calls PagePainter
PagePainter                            ▼
                                  ARGB pixels, up to 256 lines at a time
BandCache                              │  to 65,536 colors
                                       ▼
                                  bands of 32 lines, RGB565
View::paint                            │  copies the lines that the window lacks
                                       ▼
engine                            the picture, with toolbar, keyboard and lists over it
host                                   ▼
                                  the screen, with the video in its hole
```

| File in `src/engine` | What it does |
|---|---|
| `view.h`, `view.cpp` | The page as the rest of the engine sees it: document, layout, scrolling, what is under a finger, painting |
| `render/band_cache` | Keeps the finished picture and knows what is outdated |
| `render/page_painter`, `render/paint_*.cpp` | Draws what litehtml asks for: boxes, text, gradients, pictures, controls |
| `render/item_hash.h` | The number that stands for the look of one thing on the page |
| `render/layer_stack` | The surfaces that are painted on, one more for each `opacity` |
| `render/images`, `render/image_decoder`, `render/svg` | Decodes and keeps pictures and icons |
| `render/text_finder` | "Find in page": looks for words in the document and marks them |
| `render/video_places.h` | Which `<video>` and `<audio>` there are and which one plays |
| `render/page_styles` | The browser's own style sheet and those of the page, ready-made |
| `render/pixels.h`, `render/drawing` | Arithmetic on pixels; small helpers around plutovg |
| `text`, `text/glyphs`, `text/utf8.h` | Fonts |
| `text/fold` | Letters without capitals and accents, for searching |

We did not write the hard parts ourselves: [litehtml](https://github.com/litehtml/litehtml) reads HTML and CSS and computes the layout, [plutovg](https://github.com/sammycage/plutovg) fills shapes, nanosvg reads SVG, stb_truetype draws letters. litehtml paints nothing. It calls a `document_container` for every rectangle and every word, and `PagePainter` is ours.

## From the DOM to a layout

The runtime owns the DOM. The diagram above shows the complete snapshot path used on first layout and after a structural edit. On subsequent frames the runtime collects edits until a geometry query or the next update.

- A batch of at most 128 single alphanumeric words can reuse the existing text elements. The engine validates the entire batch before applying any change. Different measurements trigger a single layout.
- An absolutely positioned element with explicit pixel values for both `left` and `top` can move in the existing tree. At 100% zoom the engine checks the previous offsets against the cascade. The layout pass updates hit testing and clipping.
- Mixed or unsupported edits use a fresh HTML snapshot. A synchronous geometry read flushes pending layout. Updates caused by several arriving images can share one layout.
- Canvas commands update a native surface. Its revision enters the band hash so pixels can change without any DOM update.
- **Numbers connect the two trees.** The runtime writes `data-n="12"` into each tag. A touch is turned into such a number (`View::node_at`), and scripts ask for the place of a number (`View::node_box`).
- **What only the layout knows would be lost.** `View` carries over how far a box within the page was scrolled.
- **Style sheets stay.** Reading CSS is slow, and big sites have megabytes of it. So the runtime hands over the text of each sheet once and speaks of it by number from then on. `PageStyles` reads each sheet once, too, whatever happens to the others around it. The text is not kept in the scripts' memory: a single letter beyond Latin-1 would make QuickJS spend two bytes on every one.
- **Most rules are never looked at.** A sheet of a big site has 20,000 rules, a page thousands of elements. `selector_lookup` in litehtml offers an element only the rules whose last part fits its tag, id or class. From those, `ancestor_filter` takes away the ones that need an ancestor that is not there: outside of any `.menu`, nobody has to climb up the tree for `.menu .item a`.
- **A run of white space is one element**, not one for each character. The HTML of many sites is mostly indentation: on one page of a government we counted 2,873 words and 50,730 spaces.

Pictures come later. When litehtml needs one that is not there, its address goes to `View::wanted_images`, and the box stays empty. The runtime fetches it, `View::set_image` decodes it, and the page is laid out again, because now the size is known. `data:` addresses are decoded at once.

## Zoom: two kinds of pixels

A person can zoom from 50 to 300 %, and the desktop view shows a window of 1024 pixels on a screen of 748. It would be easy to paint the page larger, like a photo, but then half of each line would be outside of the window. The page has to be *laid out* anew.

So there are two kinds of pixels:

- **Window pixels** are what the screen has. The engine knows no others: the layout, touches, scrolling and painting all count in them.
- **CSS pixels** are what the page speaks of. At 200 %, one of them is two window pixels wide.

They meet at two borders only, like money at an exchange office:

1. **Where CSS is read.** litehtml multiplies every length with a fixed size (`px`, `pt`, `cm`...) by `litehtml::absolute_length_scale` as it reads the number. Everything else follows by itself: `em` from the font's size, `%` and `vw` from the window. litehtml divides widths by the same factor for media queries, so a zoomed page may well change to its layout for small screens. This is a change of ours, in [`litehtml.patch`](../../third_party/patches/litehtml.patch).
2. **Where scripts ask.** `src/engine/script/bindings.cpp` divides places and sizes by `View::zoom()`, and `TouchInput` those of a touch. A script at 200 % sees a window of 374 × 396.

After a change of the zoom, `View` puts back into the middle of the window what was there before, and the page gets a `resize` event. `PageSettings` waits a moment before it does all this, so that three quick taps cost one layout.

## Painting

`PagePainter` paints on a surface as wide as the window and 256 lines high, with 32 bits per pixel. Every callback follows the same pattern:

```cpp
void PagePainter::draw_something(uint_ptr, const position &box, const web_color &color,
                                 const clipping *clip) {
  if (!begin_item(box, clip, hash_of(ItemKind::SOMETHING).add(box).add(color))) {
    return; // outside of what is painted now, or only measured
  }
  ClippedCanvas canvas(*this, clip);
  // ... draw with plutovg ...
}
```

The hash is explained below. **Everything that has an influence on the look belongs into it.**

- **Rectangles and text go around plutovg.** They are most of every page, and `fill_rect` and `text_draw` write their pixels directly.
- **An `opacity` paints on a layer of its own.** The finished layer is laid over the page, so parts of an element that overlap do not shine through each other. Only the area that was painted is mixed.
- **Under a `transform`** nothing is an upright rectangle any more, so everything takes the way through plutovg, and letters become outlines.

## The band cache

Painting is the slowest thing the engine does. A finger that scrolls needs a new picture many times a second, and nearly all of that picture was on the screen a moment ago.

So the finished picture is kept. The page is cut into **bands of 32 lines**, counted from the top of the *page*, not of the window. Scrolling only copies lines out of them.

```text
   page                            cache: a ring of 70 bands (full screen)
 ┌────────┐ band 0
 ├────────┤ band 1                 ┐
 ├────────┤ ...                    │ about three quarters of a window
 ╔════════╗ ─┐                     ┘ above, painted when there is time
 ║ window ║  │ always up to date
 ║        ║  │
 ╚════════╝ ─┘                     ┐ and as much below
 ├────────┤                        │
 ├────────┤                        ┘
```

A band's place in the ring is its number modulo the size of the ring, so new bands push out the ones that are farthest away.

### What has to be painted again? Draw without drawing

A page changes all the time: a clock ticks, a button lights up. Which bands does that concern? The DOM cannot tell, since a longer word may move everything below it. And after a change litehtml has a completely new document, which knows nothing of the old one.

The cache asks in another way: **would this band look different if it were painted now?** To find out, the painter goes through the page as if it painted it, but draws nothing. This is the *measuring pass*:

1. litehtml walks through all elements that touch the bands and calls the painter for each rectangle, word and picture, exactly as if it were painting.
2. For each of these *items* the painter computes a number from everything that decides about its look: kind, place, size, color, text, font. This is the `ItemHash`.
3. It mixes the number into the number of each band that the item touches. The order counts, because later items cover earlier ones.
4. In the end each band has one number. If it is the same as when the band was painted, the band is still right. If not, it is painted again.

The walk is cheap, since computing a few numbers per word costs little compared to filling pixels. And it cannot forget anything that litehtml paints, whatever the reason for the change: a script, a picture that has arrived, a rule of a style sheet.

A ticking clock in the middle of a page thus costs one layout, one walk, and the painting of the few bands under it. The other lines are not even copied.

Bands that need painting are drawn in *strips* of up to eight neighbours, because each strip is a walk of its own.

### Three details that make it work

- **Places count from the top of the page.** litehtml gives places in the window, which change with every step of scrolling. `ItemHash` adds the scroll position again.
- **Places are rounded to a sixteenth of a pixel** in the hash. They are sums of many fractions, and at another scroll position the last digits come out differently. Without the rounding, bands would be painted again for nothing.
- **Viewport layers** let small, independently stacked bars sit above cached page bands. Up to four eligible fixed or sticky controls share at most 320 ARGB rows. Each sticky control with `top: 0` moves within its containing block. The same render item supplies painting, hit tests and geometry. Complex stacking, clipping, transforms or large controls cause a full viewport paint on scroll. Oversized effects and overflowing children need visual verification.

### Painting ahead

When there is nothing else to do and no finger on the screen, `View::paint_ahead` paints up to four bands next to the window, first below, then above. A calm moment is enough to have the next finger movement ready.

### How we know that it is right

An outdated band is an ugly mistake: something stays on the screen that is no longer there. With `VERIFY_PAINT=1` the desktop engine paints every picture a second time from nothing and reports the lines that differ:

```sh
VERIFY_PAINT=1 build/desktop/supernova build/stage app://local/demos/hello.html wait:2000
# [verify] 6 bands drawn, lines 160 to 352, 0 lines wrong     each time the clock ticks
```

Small differences at smoothed edges are let through. Even so a few lines may be reported although nothing is outdated: the edge of a circle that lies exactly between two pixels can be rounded up at one scroll position and down at another.

## 65,536 colors

The screen has five bits for red, six for green and five for blue. That is enough for text and pictures, but a gradient over the whole window would show as broad stripes.

So gradients are **dithered**. Before the lower bits are cut off, a small pattern of 4 × 4 pixels is added, up to 7 for red and blue and up to 3 for green: just less than one step of the screen's colors. A color between two steps becomes a mixture of pixels of both, and from a distance the eye sees the color in between, as with the dots in a newspaper.

The pattern is tied to the page and not to the window, so bands that were painted at different moments fit together. Only `linear-gradient` and `radial-gradient` are dithered, and not within an `opacity` or `transform`.

## Video holes

The video never passes through the painter. Its pictures come many times a second and go from the player to the screen by way of the graphics chip. The page only says where:

1. The runtime writes a `<video>` with the address `video:12`, where 12 is its node number. To litehtml it is a picture, so all of CSS works on it, `object-fit` included.
2. While the video plays, the painter fills its place with **one certain color**, `VIDEO_KEY_COLOR`: one step of each color (`0x0821`), which looks black.
3. `View::video_rect` gives the rectangle to the host.
4. The host draws the page over the whole window and puts the video wherever, within that rectangle, the page has exactly this color.

This way everything that the page draws over the video stays in front of it: a menu, subtitles, the video's own buttons. Nobody has to compute what is covered.

Two consequences: a page that uses this very color over a video gets a hole, and something translucent over a video covers it completely, because the mixture is no longer the key color.

While nothing plays, the painter draws the poster, and a play sign if the element has `controls`.

## Fonts

There are three font files in `assets/fonts`. Each is read once at the start and stays in memory.

| File | Used for |
|---|---|
| `font-regular.ttf` | Weights below 550 |
| `font-semibold.ttf` | Weights from 550 on |
| `font-signs.ttf` | Characters that the other two do not have, such as arrows and symbols |

`font-family` has no influence, and web fonts are not loaded.

A character is placed after the one before it, by the width that the font gives. **There is no shaping:** no kerning, no ligatures, no joined letters as Arabic and Indian scripts need them, no text from right to left. Italic text is upright.

Drawing a letter from its outline is slow, so its picture is kept. The key is the glyph, the size in eighths of a pixel, and **on which quarter of a pixel it begins**. Whole pixels would make the spaces between letters uneven, and every other fraction would need another picture. When the pictures take more than 3 MB, all are thrown away and the page draws again those that it needs.

The toolbar and the keyboard use the same functions (`text.h`).

## Memory

| | Full screen, 748 × 856 |
|---|---|
| Bands: 70 of 32 lines, 2 bytes per pixel | 3.4 MB, filled as needed |
| Painting surface, 4 bytes per pixel | 0.8 MB, and as much for each level of nested `opacity` |
| Letters | up to 3 MB |
| Decoded pictures | 24 MB |
| Text of the page's style sheets | 8 MB |

Pictures of earlier pages go first when there is no more room, then the ones that have not been seen for the longest time. A picture that is much larger than the window is made smaller as it is decoded, and one that claims more than four million pixels is not decoded at all.

## If you change something here

- **A new callback** needs a new `ItemKind` and a hash that has everything that is seen. Try it with `VERIFY_PAINT=1`: change only that one thing from a script and look for lines that are wrong.
- **Compare pictures** of the demos before and after with `shot:FILE.png`. A refactoring must not change a single byte.
- **Count the cost.** A desktop computer is so fast that it hides everything. The simulator counts the instructions of the real ARM program, and they are the same every time:

  ```sh
  make device stage
  deps/venv/bin/python tools/simulator/arm.py build/stage app://local/demos/hello.html wait:500 count
  PROFILE=1 deps/venv/bin/python tools/simulator/arm.py build/stage app://local/demos/hello.html wait:500 profile:20
  ```

- **Loops over pixels** are in `render/pixels.h`, `text.cpp`, `LayerStack::pop`, `PagePainter::fill_rect` and `PagePainter::dither`. One instruction more there is over half a million more per screen.


## Images, drawing and scheduling

The build pins libwebp and uses its portable decoder for still pictures. It rejects inputs above 4,194,304 pixels and can scale while decoding into premultiplied BGRA. Intrinsic dimensions are kept for layout. The runtime picks one candidate from `picture` or `srcset` with simple `px` and `vw` sizes. This selection covers a subset of media queries.

Canvas 2D uses PlutoVG paths, transforms, gradients, dashes, simple text, images and RGBA pixel transfers. Up to 12 surfaces share 8 MiB within the image budget. A surface can have at most 4096 pixels per side. Pixel reads are blocked after drawing a network image, including through another canvas. There is no CORS-based read permission yet. WebGL, `Path2D`, patterns, shadows, exporting pixels to an encoded image, drawing a canvas into itself and complex text shaping remain unsupported.

Timers use a deadline heap and yield after 64 tasks or 4 ms between callbacks. Animation callbacks share a timestamp and target 60 Hz. An individual script can take longer than that. The engine thread waits for Qt to consume an outstanding frame and wakes on input. The host logs swap intervals during continuous activity. A swap can repeat page pixels and the sample resets across idle gaps over 250 ms.

Classic workers have separate QuickJS runtimes. They take turns on the engine thread. Their two heaps are capped at 6 MiB each. The initial script can be a local blob or a JavaScript response requested from the page's origin. The host request interface does not report the final URL after redirects. The worker has no DOM, file or fetch bindings. `platform/worker-scope.js` gives it what most scripts expect around them: timers, a console, `TextEncoder`, `location`, `navigator`. A 1 MiB source limit, a 256 KiB message limit and two seconds for each turn apply. While a worker is at work, the page stands still, as it does for a script of its own. This subset omits module workers, `importScripts`, service workers and actual parallel execution. Isolation between these JS contexts does not provide process isolation.

## Checking a change

Run `make desktop` and `node --test tests/runtime/{render-pipeline,canvas,workers}.test.mjs` in Bash. On desktop, `TRACE_RENDER=1` adds cumulative snapshot, text, move, layout and band counts to the `stats` command. `VERIFY_PAINT=1` compares the visible rows with a full paint. This costs extra work and should be off for timing.

After `make package`, run `deps/venv/bin/python tools/simulator/scroll_cost.py`. The test drives the same eight finger moves on a local page with 64 rows, a sticky title and a fixed menu. Set `ELF` and pass the matching stage directory when comparing builds. The counts omit startup, Qt, GPU upload and physical display time.

For device testing, compare a cold load, ten long drags, control taps and page exit on the same parked unit. Keep the video restrictions enabled. Record separately whether controls work, time from touch to first visible movement, frame intervals including stalls and memory after navigation. A 60 Hz target allows 16.7 ms per frame. Neither timer requests nor emulator instruction counts establish displayed FPS.
