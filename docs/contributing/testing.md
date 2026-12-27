# Testing

Hardly anybody has a car beside the desk. So Supernova is tested in three rings, from quick and rough to slow and exact. Each ring sees mistakes that the one before cannot see:

1. **Automated tests** on your computer: does the logic do what it should?
2. **The desktop program**: does a page look and behave right?
3. **The simulated head unit**: does the real program for the car work with Windows CE, Qt and the unit's rules?

Only a car is the fourth ring. What nobody has seen in a car is marked in the [description of the head unit](../architecture/head-unit.md).

## Automated tests

```sh
make test           # all of them
make test-runtime   # JavaScript, DOM, CSS and Intl, through the desktop program
make test-pages     # code of our own pages, such as the reader of .ico files
make test-host      # parts of the head unit program that can run here, such as cookies
make test-media     # the player: files, streams, channel lists
```

| Folder | What it covers |
|---|---|
| `tests/runtime` | a page is loaded by the desktop program and reports what it found |
| `tests/pages` | modules of `src/pages`, run by Node |
| `tests/host` | C code of `src/host`, with checks for memory errors |
| `tests/media` | the player of `src/media` with real FFmpeg and made-up servers |

A test for a bug should fail before your fix. Try it once: undo the fix, run the test, see it fail. A test that has never failed has not proved anything.

## The desktop program

It uses the same engine as the car and saves what it draws as a picture. [Desktop program](desktop-program.md) lists its steps.

```sh
make desktop
build/desktop/supernova build/stage https://example.com/ wait:1000 shot:out/page.png
```

`make memcheck` builds the same program as `build/asan/supernova`, which ends with a report when code reads or writes where it must not. It is slower. Open a few pages with it after changes in C or C++.

Compare pictures before and after a change to the engine. A difference that you cannot explain is a bug, even a small one.

## The simulator

The simulator runs `web.exe`, the very file for the car, instruction by instruction, and plays the part of Windows CE, Qt and the unit's own programs. It is based on the simulator of the [sensus-apps](https://github.com/ayastrebov/sensus-apps) project; `tools/simulator` adds what a browser needs.

```sh
make package
tools/simulator/run.sh                                                # the browser, for ten seconds
tools/simulator/run.sh build/supernova.zip 0xE3 home --shot 5,out/home.png --close-at 6
```

It needs `xvfb` (`sudo apt install xvfb`). The log is in `out/NAME.log`. The last line must say `0 problems`: a problem is something that a real unit would not forgive.

**`0 problems` is not the same as success.** It also appears when your tap missed the button, or when the program was closed before it was done. Look for a sign of what you wanted to test, in the log or in a picture.

### Scenarios

`scenarios.py` does this looking for you. It plays through what matters most, and each scenario passes only if its effect was seen:

```sh
deps/venv/bin/python tools/simulator/scenarios.py                 # all, about ten minutes
deps/venv/bin/python tools/simulator/scenarios.py install update  # only these
```

| Scenario | What happens |
|---|---|
| `start` | the home page and the Favorites tab; the app's icon was lost and comes back |
| `open-tile` | opens as a tile, as in a car, and then in full: the tabs are there |
| `site`, `hide-toolbar` | a site from the internet as an app; its toolbar is hidden |
| `menu` | zoom and the desktop view |
| `video` | a film with sound, while the car is parked and then drives |
| `radio` | a call takes the car's sound: the film pauses, and goes on after it |
| `sound-refused`, `silent-film` | the car keeps its sound for itself; a muted film leaves the radio alone |
| `install`, `install-refused`, `install-disk-full` | a site becomes an app, and what may go wrong with that |
| `update` | a site app from an older version gets the new one and keeps its data |
| `busy-page` | a page that never rests: the button of the unit still works, and so does Home |
| `tabs-after-busy-page` | leave a busy page, return Home, shrink and expand the tile, then select Favorites |
| `large-page` | a page needs more memory than there is: only the page is lost, and the button of the unit works |
| `engine-fault`, `player-fault` | a mistake in the engine or in the player: it starts anew, and the app stays |
| `slow-unit` | the unit takes 12 seconds for an answer: the program waits, notes it and goes on |
| `no-network-rules` | a unit with another firewall |

`CPU=a9` before the command takes the processor of an IHU 3.0, which is older than that of the 3.2 and lacks some instructions. Run at least `start`, `site`, `video` and `install` with it before a release.

Logs, pictures and the unit's drives are in `out/scenarios/NAME`. Continuous integration does not run them, because they need the internet and a computer with even speed. Run them before a release, and after changes in `src/host` or `src/platform`.

### A unit with faults

The unit can be made to misbehave. Use this when you change the network, the installer or the player:

| To see what happens when... | set |
|---|---|
| the unit does not answer a request of the GUI thread any more, or late | `UNIT=silent`, `slow` |
| there is little memory | `UNIT=small` |
| there is a mistake in the engine or in the player | `ENGINE_FAULT_AT=8,20`, `PLAYER_FAULT_AT=8` |
| the network's rules or libraries differ | `UNIT=no-id`, `bad-id`, `no-rules`, `deaf`, `late`, `no-winsock`, `old-winsock` |
| the installer refuses, hangs or forgets something | `INSTALL=refuse`, `refuse-full`, `silent`, `back`, `hang`, `no-pictures` |
| the car does not give its sound, or takes it back | `CAR_SOUND=refuse`, `CAR_SOUND_AT=8:0,12:1` |
| the car starts to drive | `DRIVE_AT=8:1,12:0` |

`tools/simulator/simulate.py` explains them all.

### What the simulator cannot tell

- **Speed.** It is much slower than the car, and differently slow. To know whether a change made the engine faster, count instructions:

  ```sh
  COUNT=1 deps/venv/bin/python tools/simulator/bare_engine.py build/stage \
    app://local/demos/hello.html wait:100 down:180,440 up:180,440 count
  ```

- **Whether a real unit agrees.** The simulator knows only what somebody has found out so far.

## In a car

Install a package as described in [Releasing](releasing.md), with the car parked. Put a USB stick into the unit while the program runs, and it copies its log there. Then tell us about it with a [car report](https://github.com/sakramentas/supernova/issues/new?template=car-report.yml), also when everything worked: that is how a "not yet in a car" becomes "car".

The log contains the addresses that you opened. Read it before you share it.
