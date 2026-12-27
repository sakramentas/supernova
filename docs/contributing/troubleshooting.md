# Troubleshooting

A car has no console and no debugger. What you can get out of it is a photo of the screen and a log on a
USB stick. This page explains how to read both.

## What to attach to a bug report

1. **What you did and what happened**, with the address of the site if it is about a site.
2. **A photo of the screen**, if there is an error message on it. The small print at the bottom matters most.
3. **The log files** from a USB stick (see [below](#the-log-files)). Get them soon: only the last two runs are kept.
4. **The car**: model, model year and, if you know it, the software version of the head unit.

Read the log before you publish it. It can contain addresses of sites that you opened and messages that their
scripts wrote.

## The error page

When a page does not come, the browser says why in plain words and adds a line in small print:

```text
0.6.0 | step 3 error -10060 | car 111 answer 0 | rule 0 / -99 | sockets 0 | name 0, 2 addresses | tried 2: 10060
```

The first part is the version of Supernova. The same line is in the log, behind `[net] no answer:`.

The code that writes this page is `src/host/app/error_page.c`. When you change it, change this page too.

### `step`: how far the request came

| Step | Meaning |
|---|---|
| 0 | Nothing was sent. The address is wrong (error -2), or there was no memory |
| 1 | The unit has no sockets for us. See `sockets` |
| 2 | Looking up the name of the site. See `name` |
| 3 | Connecting to the site. See `tried` |
| 4 | Connected. The TLS handshake, the request or the answer failed |

### `error`: why it ended there

A negative number comes from the time before TLS, a positive one from TLS or the answer.

| Error | Meaning |
|---|---|
| 0 | The site ended the connection before the answer was complete |
| -1 | At step 1: no sockets |
| -2 | At step 0: this is not the address of a web site. At step 2: the lookup took more than ten seconds |
| -1004 | Not enough memory for the lookup |
| -10013 | The unit's firewall does not let us out. This is about the car, not about the signal |
| -10060 | The site did not answer in time |
| -10061 | The site refused the connection |
| -11001 to -11004 | The name of the site was not found |
| other numbers below -10000 | Another [Winsock error](https://learn.microsoft.com/windows/win32/winsock/windows-sockets-error-codes-2), with a minus sign |
| 31 | The connection was lost |
| 33 to 62 | The certificate of the site was not accepted: 48, 53 or 54 for its dates, **so check the date and time of the car**; 56 because it belongs to another name; 62 because nobody whom we know has signed it. The others are in `bearssl_x509.h` |
| 256 + n | The site ended the connection with the TLS alert n. 296 is alert 40: we have no cipher in common |
| 512 + n | We ended it with the TLS alert n |
| 1001 | The unit gave us no random numbers |
| 1002 | The unit gave us no time |
| 1003 | The site was silent for too long |
| 1004 | Not enough memory |
| 1005 | The request was stopped |
| 1006 | The connection was closed |
| other numbers below 256 | Another error of BearSSL, see `bearssl_ssl.h` |

### `car` and `answer`: did the unit open the way?

An app has to ask the unit for a way out, one host at a time. `car` shows three things as 1 or 0, in this order:
we can listen for the unit's answer, it took the request for this host, and it has started on it. **111** is right.
Zeros at the front are left out, so `11` means `011`. **-1** means that this unit has no such service.

`answer` is what the unit said to the request: 0 is a yes, anything above 0 a no with a reason. **-1** means that no
answer came within three seconds; Supernova tries it then without one.

### `rule`: did the firewall take our rule?

The first number is about a rule for this program. If that is not enough, a rule for all programs follows; its
result is the second number.

| Rule | Meaning |
|---|---|
| 0 | The rule is there |
| -99 | Not tried, because it was not needed |
| -2 | The unit has no functions for the firewall |
| -3 | It has none that names a program |
| -4 | We did not find out our own path |
| -5 | It gave us no name for our program |
| other | An error of Windows, as a signed number: -2144206839 is `0x80320009` |

### `sockets`, `name` and `tried`

| Part | Meaning |
|---|---|
| `sockets 0` | All right |
| `sockets -1` | `WS2.dll` is missing |
| `sockets -2` to `-12` | One of its functions is missing; `net.c` has the list |
| `sockets` above 0 | The error of `WSAStartup` |
| `name 0, 2 addresses` | The lookup went well and found two addresses |
| `name 2, …` | The lookup took more than ten seconds |
| `name` with another number | The Winsock error of the lookup |
| `tried 2: 10060` | We tried two addresses, and the last one ended with this Winsock error. 0 means that it worked |

## "This page was closed"

This page comes in the place of another one when the page engine could not go on and was started anew. The app itself
has not been away. The line in small print has the version, the reason, and what the engine was doing:

```text
0.7.1 | out of memory | timers, layout and painting
```

| Reason | Meaning |
|---|---|
| out of memory | The page wanted more than the 256 MB that the engine may take, or the unit had little left. The log says which |
| hidden and busy | The page did not come to an end for 40 seconds while it was not on the screen |
| fault 0xc0000005 at 0x… | A mistake in the engine. The second number is the place in the program; `llvm-objdump` of the same version tells which function it is |
| gave up | The engine noticed the mistake itself. The line before it in the log says more |

`Supernova-trouble.log` has the same line with the time.

## When a site app is not made

The page that saves a site shows an error, a detail and the number of the app. They come from
`src/host/site_apps`.

| Error | Meaning |
|---|---|
| 10 | All eight places for site apps are taken |
| 11 | The package could not be written. The detail is a Windows error; 112 means that the disk is full |
| 12 | This unit has no installer that we know. The detail is the Windows error |
| 13 | The unit's installer said no. The detail is its answer |
| 14 | The installer began and undid everything |
| 15 | The installer is busy with another app |
| 16 | The installer did not answer |

A new app gets another chance after 12, 13 and 14: Supernova puts the files in their place by itself, and the unit
finds the app when it starts the next time.

## A video without sound

The lines `[sound]` in the log tell how far it came:

| In the log | Meaning |
|---|---|
| `our priority is 0 (0: media)` | The unit sees us as a player of music. With any other number it was installed from an older package: remove the app and install it again |
| `accepted: 1, it is ours: 1` | The car's sound is ours |
| `it is ours: 0`, twice | The unit has said no to both kinds of sound. Somebody else keeps it, such as a call |
| `no ?Request…` | This unit lacks a function |
| `open, device 5, 44100 a second: 0` | The loudspeaker is open. Another number at the end is an error of `waveOutOpen` |
| `a block does not end` | The loudspeaker does not play what it gets |

## The log files

Put a USB stick into the car and leave Supernova open for about ten seconds. It copies its logs to the stick and
keeps them up to date as long as it runs.

| On the stick | In the app's folder | What is in it |
|---|---|---|
| `Supernova.log` | `data\view.log` | This run |
| `Supernova-before.log` | `data\before.log` | The run before. If the app crashed, the last lines here say where |
| `Supernova-held.log` | `data\held.log` | Only there after three starts that failed: the app stayed out of the way so that the unit could start |
| `Supernova-trouble.log` | `data\trouble.log` | Only there if the app has been stuck or the engine had to start anew: when, and why. It outlives restarts, so it is the first thing to look at after a black screen |

The app's folder is `\HDD3\Qt\0x000000E3\`. A site app has a folder and logs of its own, `0x000000F0` to
`0x000000F7`. On the stick its files have the number in their names, such as `Supernova-F0.log`.

A line begins with the part of the program that wrote it:

| Tag | Part |
|---|---|
| `[host]`, `[screen]`, `[guard]` | The app itself, its tile and its pictures |
| `[web]`, `[engine]` | The thread of the page engine. `[web] ms:` says how long a page took |
| `[js]`, `[page]`, `[page warns]`, `[page error]` | Errors in scripts of pages, and what they write to the console |
| `[net]` | The way to the network and the requests |
| `[video]`, `[media]`, `[sound]` | The player |
| `[car]` | Whether the car is moving. Videos stop then |
| `[site app]` | Making, updating and removing site apps |

Characters outside ASCII become `?`.

## Without a car

Most of these failures can be made on a PC. The simulator starts the finished program with a unit that has a fault:

```sh
UNIT=no-rules …      # the firewall takes no rule. Others: no-winsock, deaf, bad-id, no-id, late, old-winsock
UNIT=small …         # there is little memory
INSTALL=refuse …     # the installer says no. Others: silent, back, hang, no-pictures, refuse-full
```

`tools/simulator/simulate.py` says what each of them does. `make test-host` checks the error page itself and leaves an
example in `build/tests/unit/HDD3/error-page.html`.
