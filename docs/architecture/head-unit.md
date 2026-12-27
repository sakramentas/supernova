# The head unit, and how Supernova uses it

The head unit (Volvo calls it IHU) is the computer behind the touch screen in the dashboard. This page is for contributors who have never worked with one: what it gives a program, what it expects in return, and which file of ours takes care of it.

Few people can try things in a car, so this page says where a fact comes from:

- **car**: seen in a car, by us or by the project that is named.
- **not yet in a car**: the code is there and works in the simulator, but nobody has seen it in a car.
- **simulator**: we know it only from `tools/simulator/simulate.py`.
- Without a mark: our code relies on it, and the code does not say where it was seen.

If you learn something in a car, please write it down where the code depends on it, and here.

## At a glance

| | |
|---|---|
| System | Windows Embedded Compact 7 ("Windows CE") on an ARM processor. IHU 3.2: Cortex-A15, tested in a car. IHU 3.0: Cortex-A9, tested in the simulator. IHU 3.1: not known |
| Screen | 768 × 1024 pixels, upright |
| User interface | Qt 5.1 with QML |
| Graphics | OpenGL ES 2 |
| Our program | one file, `web.exe`: the host in `src/host`, with the engine and the player inside |

There is no C runtime below us and no debugger. Functions of the unit are used in two ways:

- **Imported**: `coredll.dll`, and the names in `src/host/qt.imports` from Qt. If one of them does not exist on a unit, the program does not start at all.
- **Found by name while running**, with `system/library.h`: everything else. If something is missing, only that feature is missing, and the log says so. Use this way for anything new.

`src/host/qt51.h` declares the parts of Qt that we use. There are no Qt headers and no `moc` in the build; the tables that `moc` would write are in `window/tile_window_meta.cpp`.

## Files

An app is a folder on one of the unit's drives, named after its number, for example `\HDD3\Qt\0x000000E3`:

| Folder | Contents | An update of the app |
|---|---|---|
| `app` | what the package contained: `web.exe`, `qml\main.qml`, `tile.png`, ... | replaces it |
| `data` | what the program has written: settings, cookies, logs | keeps it |

Never write to `app`, and never expect that something in `data` is there. `host_program_dir`, `host_read_data` and `host_write_data` in `host.h` know both places. The same program serves many apps, one for each site app; `host_package_id` tells which one it is.

A USB stick appears as a folder `\UH` with a number behind it. While the program runs it copies its logs there, because in a car there is no other way to see them: `Supernova.log` is this run and `Supernova-before.log` the one before (`system/run_log.h`). The app of a site has its number in the names, as in `Supernova-F0.log`.

## From the tap on the tile to the first picture

QtArbiter, the unit's program that installs and starts apps, runs `web.exe` as a "view process". Then, in `main.cpp`:

1. `files_init` finds the two folders.
2. The [crash guard](#the-crash-guard) decides whether to go on.
3. Qt starts with the arguments of QtArbiter. They contain what Qt needs to talk to the unit's window system, so they must reach `QGuiApplication` unchanged. Windows CE leaves the name of the program out, and Qt expects it: `command_line_split` puts one in front.
4. `hmi_connect` introduces the app to the HMI.
5. `app_start` starts the engine on its own thread.
6. `TileWindow` connects the signals, loads `main.qml` and asks for the place of the tile.
7. `QGuiApplication::exec` runs until the unit closes the app.

No code runs before `ihu_main`. In particular **constructors of global C++ objects are never called**, so there must not be any.

## The tile

The HMI decides where an app is seen. `window/hmi.h` has the messages, `window/tile_window.cpp` our side of them.

| State | Number | Meaning |
|---|---|---|
| closed | 2 | the unit draws a small tile with the name and the picture that we gave it. We draw nothing |
| open | 3 | the app has a part of the screen |
| full screen | 4 | the app has nearly all of the screen |

A change always goes like this:

1. The HMI announces it: `notifyWillSetWidgetState`. We answer that we agree.
2. The HMI moves the tile.
3. The HMI says that it is done: `notifyDidSetWidgetState`. We ask for the new place, follow it and answer **at once**. Whoever waits for the next picture first leaves the unit's spinner on the screen.

Things to know:

- The first signal also comes for a mere swipe that changes nothing. So the app stays visible until the end is known.
- The place may still move a little after the last signal. For six seconds we ask for it again, four times a second.
- The name and the picture of the closed tile have to be cleared when the tile opens, or the unit draws them over the app.
- If the window is shown but nothing has been drawn after two seconds, it is hidden and shown again.
- Without an HMI the program takes the whole screen.

### Sizes and the banner

Never assume a size; use what `app_resize` says. These are the places in the **simulator**:

| State | Place on the screen | Size |
|---|---|---|
| open | 8, 320 | 748 × 576 |
| full screen | 10, 56 | 748 × 856 |

At the top of the open tile the unit draws a **banner** and takes all touches in it. In the simulator it is 179 lines high. The unit tells its height (`free_y` in the layout), and `app_resize` passes it on. There is room for a title there, but not for anything to press.

The banner is not to be confused with our own **toolbar**, the 64 lines with the address and the buttons below it. That belongs to the engine.

### Touches

`main.qml` has no picture, only one area of the size of the tile that passes touches on. A touch is pressed, moved, released, or taken away by the system. Only one finger is followed.

## Drawing

The Qt window is see-through and always as large as the screen. We draw over it with OpenGL, in the place of the tile only, right after Qt has painted its scene (the signal `afterRendering`):

- `screen/screen.c` keeps the page as one texture and uploads only the lines that have changed.
- `screen/video_layer.c` puts a video into the page: wherever the page has a certain, nearly black colour, the shader takes the video's picture instead. So the toolbar and the controls can lie on top of a video.

Rules:

- **OpenGL's state belongs to Qt.** Whatever you change has to be noted before and put back afterwards: `gl_state_save` and `gl_state_restore`. The simulator checks that.
- **No OpenGL function that takes a `float` by value.** The unit's library expects floats in other registers than our compiler uses. Use the variants with pointers, such as `glUniform4fv`.
- The next picture is made only when Qt has shown the last one. Otherwise a slow page would keep the GUI thread to itself, and nothing would ever be shown.

The timer in `TileWindow` ticks every 10 ms. Every second tick polls the app and follows the tile. Both the intervening tick and Qt's swap signal can present a waiting page or video frame. The `[frames]` log counts swap intervals during sustained activity, in one line for ten seconds at most, so that a long film does not fill the log. It does not measure input latency.

## Threads

Windows CE is a real-time system: the most important thread that has something to do runs, and all others wait until it sleeps. Threads of the same priority take turns. That has two consequences:

- A busy thread stops everything that is less important than itself, in the unit's own programs too. So whoever is important must need little time.
- Do not wait for a less important thread in a loop without a `Sleep`: it would never get its turn.

Data goes from one thread to another through queues and through atomic values with one writer each. There are no locks.

| Thread | Priority | Stack | Work |
|---|---|---|---|
| sound | 2 | 64 KB | feeds the loudspeaker every few milliseconds |
| GUI | 3 (normal) | the system's | Qt, the HMI, drawing, asking the unit for a way to the network |
| watchdog | 2 | 64 KB | twice a second a look whether the GUI thread is alive |
| player | 5 (lowest) | 512 KB | decodes videos |
| network, name lookup | 5 | 256 KB | one request |
| housekeeper | 5 | 64 KB | the log, the USB stick, the crash guard's notes |
| engine | 7 (idle) | 1 MB | the pages and their scripts |

The priorities are in `host.h`; smaller numbers are more important. Only the GUI thread may call Qt, OpenGL and the HMI.

The engine is at the very end, behind everything else in the unit, and there is a story behind that. The screens of the unit are QML, and Qt loads their pictures on a thread that it starts with the priority *lowest*, 5. Our engine used to run at 4. So as long as a heavy page had something to compute, the unit could not load a single picture for its own home screen: whoever pressed the button to get away from the page saw a black screen, until the car was started anew. A guest who talks without a pause does not have to be loud to keep the others from speaking.

**The stack grows page by page, and only in order.** A function that jumps over a page ends the program. For our own C code the compiler takes care of that (`__chkstk` in `crt/compiler_helpers.c`). The engine was not built for Windows, so its thread goes through its stack page by page once at the start.

## The watchdog

When a tile opens, closes or moves, the HMI asks the app and waits for its answer. If the GUI thread of an app hangs, that answer never comes, and the middle of the unit's screen stays black.

So `system/watchdog.c` counts the turns of the event loop. After 2 seconds without one it writes a note into `data\trouble.log`: when, and what the program was asking of the unit at that moment (`WatchedStep`). It does not end the program as long as the tile is on the screen; the next section says why. Only when nobody sees the tile and the thread has been silent for a minute, the program ends.

The engine cannot make the GUI thread hang, because nobody waits for it. But it has limits, too, so that a page cannot keep the processor to itself for ever:

- **Scripts** may run for 20 seconds without a pause. After a page has reached that limit once, it gets 5 seconds, and then its scripts are stopped and a dialog says so. A layout counts in the same way.
- **A finger** on Back, Home or Reload that has waited for 0.4 seconds breaks off whatever the page is doing.
- **Hidden, the page rests.** After every piece of work it sleeps four times as long as the work took, and it is not painted. If it is hidden and still busy after 40 seconds, the engine starts anew and the page is gone.

## When the engine fails

**While our tile is open, the program must not end, whatever happens.** The HMI does not notice that the app behind an open tile is gone. When somebody presses the button below the screen, it asks the app as always and waits for an answer. Nobody is there to give one, so the middle of the screen stays black until the car has slept (**car**: Supernova 0.7.0, whose engine ended the program when a page needed too much memory). It is like a telephone call: the unit does not hang up by itself, so somebody has to stay on the line.

The engine and the media player work with whatever the internet brings, and they may fail: a page wants more memory than there is, or it meets a mistake in our code. Then only their own thread ends:

1. The engine says so itself (`EngineHost.abort`), or Windows CE reports a fault of its thread (`system/fault_guard.c`; **not yet in a car**), or it is hidden and does not come to an end.
2. The thread writes a note into `trouble.log`, leaves the reason behind for the next one and ends.
3. The GUI thread, which has gone on answering the unit all the time, sees that and starts a new thread. That clears up what the old one has left, brings the engine's memory back to where it was at the start ([linux-on-ce.md](linux-on-ce.md#starting-anew)) and opens a page that explains it, in the place of the page that failed.

An engine that fails three times in a row right after its start rests until somebody opens the tile the next time. If the player fails, the page is told that the video does not play, and the next video starts it anew.

So `host_end_now` in `host.h` has one caller, the watchdog. Please do not add another.

## Memory

The manifest of the package names 20480 KB as the memory of the app (`MemoryKB` in `tools/build/package.py`). Our code does not know what the unit does with this number.

A unit with IHU 3.2 has 2076 MB, of which 1415 MB were free while Supernova was open (**car**).

The program has limits of its own, so that a heavy page gets an error and does not use up the unit's memory: 32 MB for the scripts of a page, 24 MB for decoded pictures, 8 MB for the text of its style sheets, 4 MB for answers that are kept for later. The engine may take 256 MB in all (`platform/pages.h`). When the whole unit has less than a sixteenth of its memory or 48 MB left (`system/memory_status.h`), large pieces are refused. Everything that allocates must be ready for a 0; if the engine is not, it [starts anew](#when-the-engine-fails). The lines `[web] ms:` in the log say how much the unit has left.

The desktop program has the memory of a PC and none of these ends, so it does not tell whether a page fits into a car. The scenarios `large-page` and `engine-fault` of the simulator do.

## Drives are slow

Writing to a drive can take a tenth of a second, and much longer when somebody else is writing, too. So no thread that answers the unit may touch a drive. `ihu_log` only puts its line into a ring in memory; the housekeeper takes it to the file from there (`system/log.c`).

## The loudspeaker

**The car plays one source at a time.** The radio, a phone and every app share the loudspeakers like people who share one microphone: whoever wants to be heard has to ask for it. Windows CE lets a program play without asking, and reports no error, but nobody hears it, and the radio goes on (**car**: 0.7.0).

`audio/car_sound.c` does the asking, through the class `QVICIFResourceStat` of `QtVictoriaIF.dll`:

1. The manifest says that we are a player of music: `AudioOutputPriority = 0`. The unit gives its sound only to such an app.
2. Before the first sound we ask for the "entertainment" sound, the one of the radio. The answer comes through a listener, an object that the unit calls. If it is a no, we ask for the "infotainment" sound, which is meant for short messages over the radio.
3. `QVICIFMedia` tells which device of Windows CE belongs to what we got.
4. The unit may take its sound back at any time: somebody switches the radio on, or a call comes. Then the film pauses (`MEDIA_SET_HELD` in `media_api.h`), and the page sees it as a pause. When the sound comes back, the film goes on by itself, unless somebody has paused it in the meantime.
5. Three seconds after the film was closed the unit gets its sound back.

A film whose volume is 0 asks for nothing, so an ornament on a page does not switch the radio off. If the unit gives us nothing, the film runs without being heard. The lines `[sound]` in the log tell each step.

The names of these functions and the meaning of the answers were learnt from aaayd's [Android Auto+](https://github.com/aaayd/SensusAndroidAutoPlus), where they are in use. The code here is written anew. **Not yet in a car**: whether the unit says yes to us, since we are an app of the category "other" and not "media".

`audio/loudspeaker.c` plays through `waveOut` in blocks. What has been heard so far is the clock for the pictures of a video (`audio.h`). If there is no loudspeaker, or a block does not end within three seconds, the clock goes on without sound, so that the video does not stand still. After five seconds of pause the loudspeaker is given back, because other programs may want it.

## The crash guard

By itself the unit starts only programs that a manifest names as a service, and ours names none. But the function "Start with car" of the Homebrew store can open any app after each start of the unit. An app that brings the unit down would then do so again and again.

So `system/crash_guard.c` counts the starts within the first five minutes of the unit in `data\starts`. The count is deleted when the app has run for 30 seconds or was closed in good order. After three starts that did not get that far, the app stays away until the unit has run for five minutes: no Qt, no HMI, no drawing. The count belongs to one build of the program, so an update gets its own tries. While it stays away, it writes `held.log` (`Supernova-held.log` on the USB stick) and leaves the logs of the failed runs alone. Whoever opens the app later than that gets it as always.

Please do not put anything in front of the crash guard in `main.cpp` that could fail.

## Is the car being driven?

While the car moves, videos must not show pictures. The unit tells whether functions are restricted, through the class `QVICIFHUInfo` of `QtVictoriaIF.dll` (`car/car.c`). The way to ask was learnt from SensusAuto.

This is **not yet seen in a car** by us. As long as no message has come, the state is unknown, and unknown does not count as parked: a video without a message shows no pictures until a person confirms that the car is parked.

## Trying things that nobody has tried

Some functions may bring the program down on a real unit, and no test can tell. For these the player keeps a note in the data folder (`drive.txt` for the driving signal, `neon.txt` for the NEON instructions of the processor):

| Content | Meaning |
|---|---|
| `1` | is being tried right now. If the next start finds this, the program did not survive it, and it is not tried again |
| `2` | went well before |
| `0` | the program was closed too early to know |

NEON is such a case, because it is not certain that the unit's system keeps the upper half of the processor's vector registers when threads take turns. A short test finds out before a fast decoder is used. This too is **not yet seen in a car**.

## Origins

The window, the drawing, the driving signal and parts of the start-up code are based on AYastrebov's sensus-apps and the OpenIHU SDK. What the HMI expects was learnt from sls13n's sensus-sdk and sensus-capture and from aaayd's SensusDoom; what the network expects from aaayd's SPAppstore. The head of each file says what it is based on.
