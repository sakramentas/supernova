# Media

How videos, music and channel lists play. The player is in `src/media`. Around it is a host: on the head unit `src/host`, with the sound in `src/host/audio` and the picture in `src/host/screen`; on your computer `src/desktop/desktop_media.cpp`.

Player and host know only `src/abi/media_api.h`. On the unit the player is a small "Linux" program of its own beside the engine, see [Linux on Windows CE](linux-on-ce.md). FFmpeg 7.1 is linked into it, with only the parts that we need: `tools/build/build-ffmpeg.sh` lists them.

## What plays, and what does not

| | |
|---|---|
| Files | MP4 and MOV, WebM and Matroska, MPEG-TS, MP3, AAC, Ogg |
| Pictures | H.264, VP8, VP9; 8 bits, 4:2:0; up to 1280 × 736 pixels |
| Sound | AAC, MP3, Opus, Vorbis; more than two channels are mixed down to stereo |
| Streams | HLS with MPEG-TS, MP4 or plain AAC and MP3 segments, live or not, also with AES-128 encryption |
| Lists | M3U channel lists |

These do not play:

- **Anything with DRM** (Netflix, Prime Video, Disney+, HBO Max). The keys are given only to licensed devices and programs. Supernova has no licence and does not try to get around the protection. HLS with `SAMPLE-AES` belongs here too and is refused.
- **YouTube's own pages.** They give the video only to YouTube's own player, and that player needs parts of a complete browser that Supernova does not have.
- **DASH**, **H.265**, **AV1** and **Dolby Digital**: there is no code for them in our build.
- **Larger pictures**, such as 1080p. When there is sound, the sound plays alone.

For the services in the first two points the engine shows `src/pages/streaming.html`, which says so, once for each of them. Whoever goes on gets the site itself.

## Threads

```text
engine thread ── open, play, pause, seek ──▶ queue of commands
                                                  │
network threads ── bytes ──▶ streams ──▶  player's thread  ──▶ sound ──▶ sound thread
                                                  │
                                                  └── pictures ──▶ FrameQueue ──▶ drawing thread
```

The player itself is **one thread**. The host calls `step()` again and again; each step does a little of whatever is most urgent and returns the time until there is more to do. When the player has to wait for the network in the middle of a step, `HttpStream` calls `work_while_waiting`, and decoding goes on.

Only one function is called by another thread: `frame()`, by the one that draws. `FrameQueue` hands the pictures over without locks. Every slot has a state, and each side changes only the states that belong to it.

A seek, another video and closing must not wait for a slow server. `MediaHost.interrupted()` says that such a command is there, every waiting read gives up at once, and the player goes back to the host. So reading code has to tell three cases apart: the end, an error, and an interruption, after which it must be possible to go on.

## The clock is the sound

A small error in the speed of the pictures is invisible; a gap in the sound is not. So nothing in the player looks at the time of day. **The time is the number of samples that have left the loudspeaker** (`Clock`). Every picture has a number of samples at which it is due.

This has consequences:

- When the sound stops, because the network is slow or the video is paused, the pictures stop with it and never drift away from it.
- A video without sound runs on a silent clock of the host, 48,000 samples per second.
- When the sound of a video is shorter than its pictures, the player adds silence. Otherwise the clock would stand still and the video would never end.
- When the radio or a call takes the loudspeakers, the film has to pause (`MEDIA_SET_HELD`). How the car's sound is shared: [the loudspeaker](head-unit.md#the-loudspeaker).
- Before pictures can be shown, the first sound has to be decoded: it says how many samples there are in a second.

## From the file to the screen

| Step | Files | What it does |
|---|---|---|
| address | `open_source` | asks for the beginning and looks at what it is: a file or a playlist |
| bytes | `http_file`, `hls_source`, `http_stream` | reads files in ranges and segments one after the other; tries again when a connection breaks |
| packets | `demuxer`, `media_input`, `track` | takes the file apart into packets of pictures and of sound, up to 20 seconds or 3 MB ahead |
| decoding | `audio_decoder`, `video_decoder` | sound first when little of it is left; at most 6 decoded pictures wait |
| screen | `frame_queue`, `src/host/screen/screen.c` | the graphics chip changes the picture from YUV to RGB, scales it and mixes it with the page |

### The key colour

The page and the video are drawn separately, because the page is slow and the video must not be. Where a video belongs, the engine paints the page in one special colour, `VIDEO_KEY_COLOR`, a black that is not quite black. `src/host/screen/screen.c` gives the page and the three planes of the picture to the graphics chip as textures. For each pixel its program takes the video where the page has the key colour, and the page everywhere else.

So a menu, a button or the bar over a video needs nothing special: it is painted over the key colour, and there the video is not seen. When the page scrolls, the video moves with it, because it is placed anew with every picture on the screen.

### When the processor is too slow

The sound always goes on. `KeepUp` compares the time at which a picture is ready with the time at which it is due, and leaves out more, step by step:

| Level | What is left out | What one sees |
|---|---|---|
| 0 | nothing | |
| 1 | smoothing of pictures that no other picture is built upon | almost nothing |
| 2 | all smoothing | small blocks |
| 3 | pictures that no other picture is built upon | movements are less smooth |

When a picture is more than a second late even so, the decoder jumps to the next key frame. A new level gets 0.7 seconds to show what it is good for. The way back takes 15 seconds a level, because going back too early would only make the decoder late again.

`MediaState.skip_level` and `MediaState.dropped` tell how it stands. The host writes both to the log every five seconds, as `eased` and `left out`.

While nobody sees the pictures, because the app is in the background or the car moves, they are not decoded at all. The packets since the last key frame are kept, so that the picture is back at once.

### NEON

FFmpeg is much faster with the vector instructions of the processor, NEON, but the unit's own programs do not use them. The host therefore tries them once and carefully: it writes a note, `neon.txt`, checks that the registers survive a change of threads, and marks the note as good after three seconds of video. If the program falls in between, the note is still there at the next start and NEON stays off.

## HLS

`hls_playlist` reads the text of playlists and nothing else, so it can be tested without a network. `hls_source` fetches what they name.

- **Quality.** The largest picture up to 854 × 480 pixels is chosen, since a video is at most 748 pixels wide on the screen. If all are larger, the smallest. Without sizes in the playlist the best one up to 1.5 Mbit/s. The choice is made once; it does not change while the video plays.
- **Sound in files of its own.** Then there are two demuxers, and they are read side by side.
- **Time.** The time stamps in the segments go their own way, so the player computes the difference to the playlist's time and keeps it. After a `#EXT-X-DISCONTINUITY` the next segment is opened as if it was a new file. What cannot be read there is left out.
- **Live.** The player begins three segments before the end, and that moment is second 0. The playlist is read again as often as it says. There is no way back in a live stream: a seek does nothing.

## Channel lists

A list in the M3U format is a page, not a video: `src/pages/media.html` reads it. It shows the names, the `group-title`, and a search field when there are more than twelve channels. At most 80 are shown at a time; the search finds the others.

HLS playlists have the same ending, `.m3u8` or `.m3u`. The page tells them apart by the text: `#EXT-X-` appears only in HLS.

In the car only port 443 is open to us, so channels with another port in their address do not play there. They do on your computer.

## When you change something

`make test-media` plays the bundled sample on a simulated host. Time is simulated too: a video of 20 seconds takes a moment, and every run gives the same result. With `--events` the test program writes down each call that the player makes, so two versions of the player can be compared line by line:

```sh
build/desktop/tests/media-tests --events player > after.txt
```

To hear what a video sounds like, let the [desktop program](../contributing/desktop-program.md) write it into a file with the step `sound:FILE.wav`.

## Known limits

- A server that answers a range without saying how long the whole file is (`Content-Range: bytes 0-262143/*`) gets only one request: the video ends after its first 256 KB.
- `MediaState.dropped` counts from the start of the program, not from the start of the video.
