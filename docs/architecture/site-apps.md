# Site apps

A site app is a web site with a tile of its own on the head unit. It is a whole app: the browser makes a copy of itself with another name, number, icon and first address, as a plant grows from a cutting, and hands it to the unit's installer.

## From the star to the tile

1. **The star.** The runtime opens `save-site.html` with what it knows of the page: address, title, names, icons, theme colour, manifest.
2. **Name and icon** (`src/pages/save-site`). The site's favicon is tried in the order of its likely quality, with `/apple-touch-icon.png` and `/favicon.ico` for sites that name none. `.ico` files are unpacked in `ico-file.js`. Only a site without any usable picture gets a letter on a colour.
3. **The icons for the unit.** The engine draws the three sizes, with a margin, and gives them to the host.
4. **The package.** The host writes a zip into the store's folder for packages, from its own files: the program, fonts, the runtime, the two pages that a site app can show (player, streaming notice), and a new manifest. Beside them lie `site.txt` (the address), `name.txt`, and `origin.txt`, the mark by which we recognise our own apps.
5. **The request.** `QtArbiter`, the unit's own installer, is asked to install it. This is what Homebrew does, too.
6. **The answer** never comes. So the host watches the folders: the installer's working folder appears, then vanishes, and the app is in its place, or it is not.

If the installer refuses, the files are put in place without it, and the app shows up after the next restart of the unit.

## Numbers

Every app on the unit has a number. Site apps use `0xF0` to `0xF7`, eight of them. Before one is used, the host looks whether an app has it already; only a free number or one with our mark is ever written to. Supernova itself is `0xE3`.

## What a site app does differently

| | Supernova | Site app |
|---|---|---|
| starts with | the home page | its site |
| toolbar | address and star | name; can be hidden |
| "home" goes to | the home page | the site's first page |
| cookies and storage | its own | its own |
| menu | zoom, view, find in page, make an app | the same without the last one |
| navigation bar, settings | yes | no |

It finds out by the file `site.txt`. There is no other difference: the program is the same.

## The hidden toolbar

The arrow in the toolbar hides it; `toolbar.txt` in the data folder keeps the choice. The page is laid out for the whole window then. When a finger pulls the page down beyond its beginning, the toolbar comes back for six seconds and *pushes the page down* rather than laying it out again, which would be slow and make the page jump. It also comes back by itself when the app is not on its own site, for example for a sign-in with another service, so that one always sees to whom one gives a password. It stays as long as the menu or "find in page" is open. While it is hidden, the loading line lies on top of the page.

## Updates

A site app does not update itself. When Supernova is newer, the Favorites tab offers it. The save page opens once more, looks for the site's icon and lets one change the name. Then the package is made again with the same number and address, and the data folder stays, so that nobody has to sign in again. An app whose site shows no icon at that moment keeps the one it has.

## Limits

- Eight site apps, about 14 MB each, because each carries the whole engine.
- They do not share cookies with Supernova: one has to sign in once in each.
