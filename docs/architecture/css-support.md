# CSS support

What Supernova makes of modern CSS. The first half is for people who write pages, the second for those who want to teach it more.

Three parts work together, and each has its limits:

1. **A translator**, `modern()` in `src/engine/css_compat.cpp`, rewrites new CSS into older CSS.
2. **litehtml** reads the result and computes the layout. [Its own list](https://github.com/litehtml/litehtml/blob/master/doc/css_support.md) is long and exact; this page only names what surprises.
3. **The painter** in `src/engine/render` draws. It leaves out a few things that litehtml knows.

## In short

| Works | Does not work |
|---|---|
| Flexbox, grid, `gap`, `aspect-ratio`, `position` | `position: sticky`: the element scrolls away with the page |
| Custom properties, `calc()`, `min()`, `max()`, `clamp()` | `letter-spacing`, `word-spacing` |
| Nesting, `@layer`, `@media`, `@supports` | `@scope`, `@starting-style`, `@keyframes` |
| `oklch()`, `oklab()`, `lch()`, `lab()`, `color-mix()` | Relative colors: `oklch(from ...)` |
| `transform` in two dimensions, `opacity` | `transition`: the change is there at once |
| Media queries for size, `orientation`, `hover`, `pointer` | `animation`: what fades in from `opacity: 0` stays invisible |
| Gradients, `border-radius`, `box-shadow` outside of a box | `filter`, `backdrop-filter`, `clip-path`, `mask`, `mix-blend-mode`, `inset` shadows |
| `:is()`, `:where()`, `:not()`, `:has()`, `:nth-child()` | `:empty`, `:target`, `::first-line`, `::first-letter`, `::marker` |
| `@container` with sizes, by a trick, see below | `@font-face`, `font-style: italic` |

## What is translated

| You write | Supernova makes of it | Good to know |
|---|---|---|
| `.a { .b { } &:hover { } }` | `.a .b { }`, `.a:hover { }` | At-rules within rules work, too. Several parents become `:is(...)` |
| `oklch()`, `oklab()`, `lch()`, `lab()` | `rgb()` | Colors outside of sRGB are cut off channel by channel. Hues are taken as degrees |
| `color-mix(in ..., A, B)` | `rgb()` | Always mixed in sRGB, whatever stands behind `in` |
| `light-dark(A, B)` | `A` | There is no dark mode |
| `100dvh`, `50svw`, `2lvh` | `100vh`, `50vw`, `2vh` | The toolbar does not come and go while one scrolls |
| `env(safe-area-inset-top, 8px)` | `8px`, or `0px` without a fallback | The screen has no notch |
| `infinity`, `3.4e38px` | `9999`, `9999px` | Build tools write such numbers for "as round as possible" |
| `margin-inline`, `padding-block`, `inset-inline`, `border-inline`, `inline-size`... | `margin-left`, `margin-right`... | Always as in text from left to right |
| `border-start-start-radius`... | `border-top-left-radius`... | |
| `place-items`, `place-content`, `place-self` | `align-...` and `justify-...` | |
| `size: 40px` | `width: 40px; height: 40px` | Not in any standard; some build tools leave it over |
| `@container (width > 400px)` | `@media (width > 400px)` | **Asks the window, not the container** |
| `@container style(...)` and `@container` with only a name | nothing | |
| `@supports (color: oklch(...))` | its content, without the condition | With `not`: nothing. The same for the other color functions and for `margin-trim` |
| `@property --x { initial-value: 1px }` | `--x: 1px` for all elements, weaker than any other rule | |
| `.a, ::backdrop { }` | `.a { }` | See [below](#one-bad-selector-spoils-the-list). The same for `:host`, `::file-selector-button`, `:-moz-...` and `:-ms-...` |
| `@scope`, `@starting-style`, `@apply` | nothing | |

### Colors that cannot be computed

The translator runs once per style sheet, before there are any elements. So it can compute a color only if everything in it is written down in the sheet:

- `oklch(var(--l) 0.1 200)`, `oklch(calc(...) ...)` and `oklch(from ...)` stay as they are. litehtml does not know them and ignores the declaration. An older color in the line before is then used, which is good style anyway:

  ```css
  .button {
    background: #2a6df4;
    background: oklch(from var(--brand) calc(l + 0.1) c h);
  }
  ```

- A whole color in a custom property is no problem: `--brand: oklch(0.6 0.2 260)` is translated where it stands.
- `color-mix()` with `var(--x)` works if `--x` is set in `:root` of the same sheet and has the same value wherever the sheet sets it. If a class or a dark theme changes it, nobody can know which value will hold.
- `currentcolor` within `color-mix()` counts as a middle grey, which can be seen on light and on dark.
- If one color in a value cannot be computed, the whole value is lost. Think of gradients.

### `style="..."`

Inline styles go the same way, but only if the runtime sees one of these in them: a new color function, `dvh` and its relatives, `env(`, `infinity`, `e38`, `-inline`, `-block` or `place-`. Everything else goes to litehtml untouched. So `border-start-start-radius` and `size` do not work inline.

## What the painter makes simpler

| CSS | On the screen |
|---|---|
| `font-family` | Always Inter, with a second font for symbols |
| `font-weight` | Two weights: regular, and semibold from 550 on |
| `border-style` | `dashed`, `dotted`, `double`... are drawn solid |
| `box-shadow` | The blur is made of up to eight translucent boxes |
| `text-shadow` | Without blur; if one was asked for, half as strong |
| `text-decoration` | `underline` and `line-through`, always as a solid line |
| `transform` | Drawn, but `getBoundingClientRect()` gives the box before it |
| `background-repeat` | `repeat-x` and `repeat-y` repeat in both directions |
| `text-transform` | Letters of ASCII and Latin-1 (é, ç, ü), not Greek or Cyrillic |
| Pictures | PNG, JPEG, SVG, BMP, still WebP and the first picture of a GIF. AVIF and animated WebP are unsupported. |

`:hover` does not happen, since there is no mouse, and `@media (hover: hover)` is false. `prefers-color-scheme` and the other `prefers-...` never match, whatever they ask for: write the light, resting version as the normal one.

## How the translator works

```text
sheet ─► @import resolved, ─► modern() ─► all sheets of ─► litehtml
         addresses absolute               the page joined
         (runtime)            (engine)    (runtime)         (engine)
```

| File in `src/engine` | What it does |
|---|---|
| `css_compat.cpp` | Walks through rules and at-rules and writes the new sheet |
| `css/scanner` | Moves through CSS without falling into strings, brackets and `url(...)` |
| `css/selectors` | Writes nested selectors out, drops unknown ones |
| `css/properties` | The table of properties that become others |
| `css/values` | Values: colors, units, `env()`, huge numbers |
| `css/color` | Computes `oklch()` and its relatives and `color-mix()` |
| `css/theme` | The custom properties that are known beforehand, for `color-mix()` |

### Fast, because it looks away

Style sheets of big sites have hundreds of kilobytes, and nearly all of it is plain old CSS. A real parser would take them apart and put them together again, on a processor that has better things to do. The translator does as little as it can:

- It goes through the sheet **once** and copies whatever it does not have to change, comments aside.
- It finds the ends of declarations and blocks, but asks only one quick question about what is in them: does it contain any of the few words that matter? If not, it is copied as it is.
- Rules without anything new come out as they went in. litehtml is the one that understands CSS, and it judges what is right and wrong.

### Nested rules

litehtml reads nested rules itself, but only those with `&`, and no `@media` within a rule. So the translator writes them all out. A rule may have declarations, then a nested rule, then declarations again, and the order counts. That is why the parent's rule is closed before each nested one and opened again after it, if there is anything to put in:

```css
.card { color: red; .title { color: blue } margin: 0 }
```

```css
.card{color: red;}.card .title{color: blue;}.card{margin: 0;}
```

### One bad selector spoils the list

CSS says: if one selector in a list is not known, the whole rule is ignored. litehtml keeps to that. But sheets have rules such as `:root, :host { --brand: ... }` or `*, ::backdrop { ... }`, on which everything else is built. So the translator takes the ones that mean nothing here out of the list, and the others stay.

### `@supports`

litehtml answers `@supports` by itself, honestly: no, it does not know `oklch()`. But after the translation it does not have to. So where the translator can help, it answers in place of litehtml, and the condition disappears.

## Teach it something new

1. Look first whether litehtml knows it already.
2. A property that others can say: one line in the table of `css/properties.cpp`. A value: `css/values.cpp`. An at-rule: `SheetTranslator::translate_at_rule`.
3. Extend the quick test, too (`has_new_property`, `needs_translation`), or nobody will ask your code. For inline styles there is a second one in the runtime, the expression `NEW`.
4. Look at the result:

   ```sh
   echo '.a { margin-inline: 1px 2px; .b { color: oklch(0.7 0.1 200) } }' > /tmp/a.css
   build/desktop/supernova --css /tmp/a.css
   # .a{margin-left:1px;margin-right:2px;}.a .b{color: rgb(64,177,183);}
   ```

5. Add a case to `tests/runtime/css.test.mjs`, and run a large sheet through it. The program prints the time.

If something is about layout rather than words, it belongs into litehtml. Our changes to it are in `third_party/patches/litehtml.patch`: the triangles of `<summary>`, `var()` within inline SVG, `aspect-ratio` for boxes whose height is `auto`, heights from `top` and `bottom` together and from `min-height` in percent, the place of `inline-block` boxes in lines that are not aligned to the left, the places of table rows, and a factor for all fixed lengths, for [the zoom](rendering.md#zoom-two-kinds-of-pixels).
