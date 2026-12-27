# User guide

Use Supernova only while the car is parked.

## The screen

From top to bottom:

- **The toolbar.** Back, home, the address, the star, reload, and the three dots of [the menu](#the-menu). While a page loads, the coloured line grows and the reload button becomes a cross that stops it. In an open tile there is one more button, for the full screen.
- **The page.** Scroll with a finger, tap a link or a button.
- **The navigation bar**, only on Supernova's own pages: Home, Favorites, Media, Settings.

Tap the address and type a new one, or words to search for. Searches go to DuckDuckGo.

## The menu

![The menu over a page](images/menu.png)

The **three dots** open it, in Supernova and in every site app. Tap the page to close it.

- **Zoom** makes a page larger or smaller, from 50 to 300 %. The text is laid out anew, so nothing runs off the side. A tap on the number goes back to 100 %.
- **View**: *Mobile* asks a site for the page it has for phones, *Desktop* for the one it has for computers, with more on it and everything smaller. Try *Desktop* when something is missing on a page, and make it larger with the zoom. Not every site has two.
- **Find in page** looks for words. Capitals and accents make no difference: `sao paulo` finds *São Paulo*. The arrows go from place to place, the cross ends it.
- **Make this site an app** does the same as the star.

Zoom and view are kept for each site, so you choose them once. Supernova's own pages have one zoom together.

## Save a site

Open the site and tap the **star**. You can then

- **Add to the car's home screen**: the site becomes an app beside the other apps, with its own icon, name and login. Supernova looks for the site's icon and name; you can change both first.
- **Only add to favorites**: the site is in the list on the home page.

A site app opens its site directly. Good to know:

- You have to sign in once in the app, even if you are signed in in Supernova.
- The arrow at the right of its toolbar **hides the bar**, so that the site has the whole screen. The app remembers that. To see the bar again, for example to go back or to reload, **pull the page down at its top**. On a map or a game, which keeps the finger for itself, begin the pull at the very edge. The bar stays for a few seconds, or for good if you tap the pin.
- Its **menu** has the zoom, the view and *Find in page* for this app alone.
- There is room for eight site apps. Remove or update them on the **Favorites** tab. After an update of Supernova, the apps there show *update available*: **Update** gives them the new version, looks for the site's icon again, and keeps your sign-ins.
- Each takes about 14 MB, because it carries the whole engine.

## Home page

**Quick access** and **Favorites** are yours to arrange: tap **Edit**. **Add** puts any site into quick access.

## Video and television

On the **Media** tab:

- **Video library**: type the address of a video. Two free videos are there to try it out.
- **Live TV**: type the address of the channel list (`m3u`) that your IPTV provider gave you.

The picture shows only while the car is parked. When you drive off, the sound goes on.

A video takes the car's sound from the radio when it starts. If you switch the radio on, or a call comes, the video pauses. After the call it goes on by itself.

The car lets connections out only over **https on port 443**. Many IPTV lists use other ports; their channels do not open in the car.

## Settings

- **Language of web sites**: sites that speak several languages choose this one, and so do videos with several sound tracks.
- **Sign out of all sites**: deletes all cookies of Supernova. Site apps have their own; removing such an app deletes them.

## What does not work

| What | Why |
|---|---|
| YouTube | its player needs parts of a browser that Supernova does not have yet |
| Netflix and other protected films | the key is given only to licensed devices (DRM), and Supernova does not get around that |
| Captchas, embedded maps, pages inside pages | `iframe` shows only a card with the address. For Google's captcha, Supernova offers another search |
| WebGL, and with it Google Maps | Drawing in 2D works: charts, simple maps, games. |
| Live updates over a permanent connection (`WebSocket`) | not there yet; reload the page to see news |
| Sending files, tabs, downloads | not there yet |
| Videos in H.265 or AV1, or larger than 1280 × 736 | the processor is too slow for them |

## IHU 3.0 and 3.1

Supernova has been tested in a car with IHU 3.2. Nobody has tried it on a 3.0 or 3.1 yet, and we would like to know.

**What speaks for it:** it is built for the older processor of the 3.0 as well, and in our simulator it opens sites, plays video and installs site apps with that processor. Which processor the 3.1 has, we do not know.

**What to be careful about:** some owners of a 3.0 or 3.1 have reported units that kept restarting after they had installed an *old version of Homebrew* (1.1.3 or older). So first read [what Homebrew says about your unit](https://github.com/aaayd/SPAppstore#readme), and go on only if Homebrew itself runs well there. Supernova has no program that starts with the car. If it does not open, remove it with Homebrew.

It opened, or it did not? Both help the next person: [tell us](https://github.com/sakramentas/supernova/issues/new?template=car-report.yml).

## When something goes wrong

- **A site does not open.** The page says whether it is more likely the signal or Supernova, with a line of small print. A photo of that page helps a lot in a [site report](https://github.com/sakramentas/supernova/issues/new?template=site-report.yml).
- **A page is empty or looks broken.** Report the site, too.
- **"This page is too much for the car."** Its programs did not come to an end, so Supernova has stopped them. You can still read what is there, or load the page again.
- **Supernova is frozen, or the screen stays black.** Wait for half a minute; most of the time it comes back. If it does not, lock the car and let it rest for about half an hour, so that the unit starts anew. Then please put a USB stick into the car, leave Supernova open for ten seconds, and [send us](https://github.com/sakramentas/supernova/issues/new?template=car-report.yml) the file `Supernova-trouble.log` from it.
- **Supernova does not start any more.** Remove and install it again with Homebrew. This deletes your favorites and logins.
