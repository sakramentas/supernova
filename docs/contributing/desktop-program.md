# The desktop program

`build/desktop/supernova` runs the engine and the player of the head unit on your computer. There is no window. You tell it on the command line what a person would do, and it writes down what it sees, as pictures and as text. So a test is one line that you can run again, and that you can send to somebody else.

```sh
make desktop
mkdir -p out
build/desktop/supernova build/stage app://local/demos/hello.html wait:500 tap:272,380 wait:300 shot:out/a.png
```

`out/a.png` shows the page after a tap on *+*: the counter stands at 1.

- `build/stage` is the folder with the files of the app: runtime, fonts, our own pages. `make desktop` fills it.
- Then comes an address: a web address, or `app://local/PATH` for a file in `src/pages`.
- Then come the steps, which are carried out one after the other.

`build/desktop/supernova --help` lists all steps and options.

## Steps

The screen has 748 × 856 pixels. `0,0` is at the top left, and the toolbar takes the first 64 lines.

| Step | What it does |
|---|---|
| `wait:MS` | lets the page work for so many milliseconds |
| `tap:X,Y` | touches the screen for a moment |
| `press:X,Y,MS` | touches it in so many milliseconds, even if the engine is still busy with a page then |
| `drag:X0,Y0,X1,Y1` | moves a finger from one place to another, for scrolling |
| `down:X,Y`, `up:X,Y` | puts a finger down; takes it away |
| `type:TEXT` | presses keys of the keyboard on the screen; `\n` is its OK key |
| `hide` | leaves the app and comes back |
| `shot:FILE.png` | writes what is on the screen into a file. Also: `screenshot` |
| `video` | prints how the video stands. Also: `film` |
| `call:1`, `call:0` | a call takes the loudspeakers away from the video, and is over |
| `sound:FILE.wav` | writes the sound that was played until now into a file |
| `stats` | prints how long the engine worked on the page |

Three things to know:

- **The page lives only during the steps.** It is loaded during the first one, so begin with a `wait`. A tap before that touches nothing.
- `type` needs an open keyboard: tap a field first. It presses only keys that can be seen, and capital letters are behind the shift key. For a missing key it prints `no key A` and goes on.
- To find the place for a tap, take a picture first and look the pixel up.

The program ends with 0 when all steps were carried out, with 1 when something failed, and with 2 when the command line has a mistake.

## Options

Options stand before `build/stage`. Each has a variable as well, for scripts.

| Option | Variable | What it does |
|---|---|---|
| `--data FOLDER` | `SUPERNOVA_DATA` | where the storage of pages and the settings of the app go. The default is `build/desktop-data`; remove it to begin anew |
| `--site-app 'NAME\|ADDRESS'` | `SUPERNOVA_SITE_APP` | runs as the app of one site instead of the browser |
| `--driving STATE` | `SUPERNOVA_DRIVING` | `1`: the car moves. `0`: it is parked, the default. `-1`: the car does not say |
| `--open-tile` | `SUPERNOVA_OPEN_TILE` | begins as an open tile on the home screen |
| `--install-result STATE` | `SUPERNOVA_INSTALL_RESULT` | how installing a site app ends: a number of `SITE_APP_…` in `src/abi/engine_api.h` |
| `--old-site-app` | `SUPERNOVA_OLD_SITE_APP` | as if a site app of an older version was installed |
| `--log-streams` | `SUPERNOVA_LOG_STREAMS` | writes every request of the media player to the log |

`supernova --css FILE` is a program of its own: it translates a style sheet into the CSS that the engine understands and prints it.

## Examples

**A video.** The answer of `video` is one line:

```console
$ build/desktop/supernova build/stage app://local/demos/sample.mp4 wait:2000 video shot:out/video.png 2>/dev/null
video ready 2 playing 1 waiting 0 ended 0 error 0, 640 x 360, 1.90 of 20.00 s, seeks 0, at 0,64 748x421
```

`ready 2` means that there is a picture, `at` is the place on the screen. A little less than two seconds were played, since loading takes time too. With `tap:490,266 wait:1000 video` behind it, the button *+10* is pressed: it prints `seeks 1` and a time between 12 and 13 seconds.

**A form.** The first tap opens the keyboard, and `\n` closes it:

```sh
build/desktop/supernova build/stage app://local/demos/form.html \
  wait:500 tap:300,270 wait:300 'type:ana\n' wait:300 shot:out/form.png
```

**A car that moves.** The sound goes on, but the picture is black and a message says why:

```sh
build/desktop/supernova --driving 1 build/stage app://local/demos/sample.mp4 wait:2000 shot:out/driving.png
```

**An open tile, then the full screen.** The upper 179 lines belong to the head unit. The last button of the toolbar asks for the full screen:

```sh
build/desktop/supernova --open-tile build/stage app://local/demos/hello.html \
  wait:500 shot:out/tile.png tap:710,214 wait:500 shot:out/full.png
```

**A page of your own.** Any small server will do. What the page writes to its console appears with `[page]` in front:

```console
$ python3 -m http.server 8000 --bind 127.0.0.1 --directory my-page &
$ build/desktop/supernova build/stage http://127.0.0.1:8000/ wait:500
...
[page] width 748
```

**Many pictures at once.** `tools/dev/montage.py out/all.png out/tile.png out/full.png` puts them next to each other. It needs Pillow.

## What is different from a head unit

- **Speed.** Your computer is many times faster. What takes no time here can take seconds in the car. The [testing page](testing.md) tells how to count instead of measuring.
- **Network.** Pages are fetched with the program `curl`, one after the other and without a cache. Any port and `http://` work, while the car allows only `https://` on port 443. If your computer uses a proxy, set `no_proxy=127.0.0.1` for a server of your own.
- **Cookies.** There is one simple list for all sites. The real rules are in `src/host`.
- **Forms** that send a page with POST open their address with GET. The log shows what would have been sent.
- **Sound** is not heard, only counted, so that the clock of the video is right. Use `sound:` to listen to it.
- **Installing.** An app for a site is only made in appearance; its icons are written into the data folder.
- Windows CE, Qt and the unit's own programs are missing. [The simulator](testing.md#the-simulator) has them.
