# Brand

## Name

The app is **Supernova**. Where it needs an explanation, it is **Supernova Browser**. Please give a fork a name of its own, so that people know whose software they install.

## Logo

A bright star in a ring, with an orbit around it. The sources are in [`assets/brand`](../assets/brand): `logo.svg`, `icon.svg` (on a dark tile) and `wordmark.svg` (the name as outlines, made by `tools/brand/make-wordmark.py`). `node tools/brand/render-icons.mjs` renders the icons that the head unit needs; they have a margin, because the unit's menu writes the name close to them.

Give the logo room, do not turn it, and do not change its colours.

## Colours

| Name | Value | Use |
|---|---|---|
| Void Black | `#0A0A0E` | background |
| Midnight | `#131119` | toolbar, navigation, keyboard |
| Dark Nebula | `#17151F` | cards |
| Cosmic Purple | `#7738ED` | first colour of the signature gradient |
| Nova Pink | `#DF459D` | middle of the gradient, the cursor |
| Solar Coral | `#FF9C76` | end of the gradient, warnings, a saved star |
| Starlight | `#FFF4E6` | the star |

The **signature gradient** goes from Cosmic Purple through Nova Pink to Solar Coral. It is for the one most important thing on a screen: the main button, the loading line. Icons and links are lilac, `#C2A0FF`.

The screen of the head unit shows 65,536 colours. Dark greys can turn green there, so `src/engine/ui/theme.h` and `src/pages/shared/supernova.css` use neighbours that survive (Dark Nebula is `#181420`), and gradients are dithered. Change a colour in both files.

## Type

[Inter](https://rsms.me/inter/), regular and semibold.

## Words in the app

- Short sentences and simple words, as you would say them to a friend.
- Say what happened, then what to do. "It did not arrive: the address did not answer."
- No blame, no exclamation marks, no technical names without need.
- Buttons begin with a verb: *Add to favorites*, *Try again*.

## Logos of others

The YouTube and Netflix signs on the home page belong to their owners. They only name the site that opens.
