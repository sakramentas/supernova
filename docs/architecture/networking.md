# How a request leaves the car

A program on the head unit cannot simply open a connection: the unit's firewall lets nothing out that has not been asked for. This page follows one request from the page to the server and back, and ends with [what must not be broken](#what-must-not-be-broken).

What the unit wants was learnt from the page "network-requirements" of aaayd's [SPAppstore](https://github.com/aaayd/SPAppstore), which has the evidence from a car. The code here is written anew.

| Step | File in `src/host/net` | Thread |
|---|---|---|
| Ask the unit for a way out | `unit_permission.c` | GUI |
| Open the firewall | `firewall.c`, `filtering_platform.h` | network |
| Look up the name, connect | `connect.c`, `winsock.c` | network, lookup |
| Make the connection a safe one | `tls.c`, `roots.c` | network |
| Send the request, receive the answer | `exchange.c` | network |

`net.h` is the only header for the rest of the host. The folder knows nothing about HTTP: which request comes next, header fields, cookies and the answers that are kept belong to the app above it.

## One request at a time

The unit opens its way out for one host at a time. So there is one connection and one request, and all others wait. This order gets the page on the screen first:

1. a new page,
2. the next piece of a video,
3. everything else a page asks for.

Within the same rank, a request to the host that is connected already goes first, because a new connection costs far more than most answers.

Only HTTPS is possible: the ways that we ask for and the rules that we add are for port 443. An address with `http://` is changed to `https://` before anything else happens. There is no fallback.

## Step 1: ask the unit

`net_request_host` tells the class `QVICIFStreamCore` in the unit's `QtVictoriaIF.dll` which host we want to reach, as `https://HOST:443/`. The unit answers through a callback: 0 for yes, anything else is a refusal.

- This has to happen on the GUI thread.
- The answer may never come. The network thread waits three seconds for it, and after a unit has been silent once, only 200 ms. A missing answer or a refusal does not end the request: the firewall rule may be enough.
- The unit may open the way only a moment after it was asked. If the firewall refuses the connection in the first three seconds, it is tried once more when they are over.
- `net_release_host` gives the way back. This has to happen before the next host is asked for.

## Step 2: the firewall rule

Windows CE has a firewall, the Windows Filtering Platform. `net_firewall_open` adds a permit with the highest weight that no other rule may override, for TCP to port 443 and for UDP to port 53, which looks up names.

There are two kinds:

| Kind | Remarks |
|---|---|
| for this program only | the modest one, so it is tried first. **No car has been seen to take it** |
| for all programs | what the Homebrew store uses, and it works in **one car** |

If the first is refused, or if there is still no way out with it, the second one is tried. If the unit takes neither, we try to connect all the same, because the unit's own permission may be enough.

The rules belong to a *dynamic* session: they disappear with the program, even after a crash. Every app has rules under a name of its own (the last byte is the number of the app), because two apps must not share one.

## Step 3: connect

`net_connect` looks up the name and tries every address of the server, up to eight, eight seconds each.

- `gethostbyname` may take minutes if there is no signal. So it runs on a thread that is left behind after ten seconds. Who is last, the thread or the one who waited, frees the memory.
- Error 10013 (`WSAEACCES`) means that the **firewall** refused, not the server. If one address was refused like that, `net_connect` reports it rather than the error of the last address, because it tells more.
- The socket library is started with version 2.2 and, if the unit does not have it, 1.1. If that fails it is not remembered, because shortly after the start of the unit its network may not be ready.

## Step 4: TLS

The connection is made safe by BearSSL, which is part of our program: TLS 1.2 only.

- **We bring our own list of certificate authorities**, `roots.c`, written by `tools/build/make-trust-anchors.py` from Mozilla's list. The unit's own list is not used.
- The random numbers come from the unit's `CeGenRandom` and the date from its clock. Without either, there is no connection. If the date of the unit is wrong by much, every certificate looks expired, or not valid yet.
- The keys of the last eight servers are kept in memory. A server that knows us from before lets us in with half the greeting.

## Step 5: request and answer

There are two ways to receive:

- `net_exchange` collects the whole answer in memory, up to 16 MB.
- `net_stream` hands it on in pieces of 16 KB. That is for videos. The receiver may take its time with a piece; when the player has enough, the server simply has to wait.

There is no limit for the time that a whole answer takes, only for **silence**: 25 seconds without a single byte, 15 for a video. A big script over a weak signal takes long, and that is no error.

After an answer the connection stays open for the next request to the same host. It is closed after eight seconds without work, or when another host is wanted. The server may close it at any time, and we notice that only with the next request; this one is then sent a second time over a new connection, once.

## When it does not work

In a car there is no debugger, and often not even a log. So every step leaves its result in `net_trace` (`net.h`), and the error page shows all of it as one line of numbers: a photo of the page has to be enough to find the cause.

The same is in the log, in lines that begin with `[net]`. This is a request that went well in the simulator, whose unit never answers the question:

```
[net] the unit is asked: 1 1 1
[net] the unit answers -1
[net] firewall for this program: 0x0
[net] address 1 of 1: 0
```

The simulator can play a unit that lacks something. Set `UNIT` to one or more of these, with commas between them:

| `UNIT=` | The unit... | What has to happen |
|---|---|---|
| `no-id` | has no function that names a program to the firewall | the rule for all programs, the page loads |
| `bad-id` | has one that says no | the same |
| `no-rules` | takes no rules at all | an error page with step 3 and 10013 |
| `late` | opens the way two seconds after the question | the page loads, because we wait long enough |
| `deaf` | does not take the question | both kinds of rules are tried, then an error page |
| `old-winsock` | knows Winsock 1.1 only | the page loads |
| `no-winsock` | has a socket library without `WSAStartup` | an error page with step 1 |

The simulator cannot prove that something works in a car: it only knows what the documents above say.

## What must not be broken

- **Never accept a certificate that cannot be verified**, not even with a question to the user, and never fall back to `http://`. The program runs in a network of strangers.
- **Release one host before you ask for the next**, and do not have two connections at a time.
- **Ask on the GUI thread, do everything else on the network thread.** A connection that hangs must not stop the drawing. Nothing in `net/` has a lock; the functions rely on being called by one thread at a time.
- **Keep the modest rule first.** The rule for all programs opens port 443 for other programs too, for as long as we have it.
- **Close the firewall session** when the host is released.
- Do not turn the limits for silence into limits for the whole answer.
- `net_firewall_close` must stay `noinline`. The compiler would otherwise make a conditional system call of it, and the simulator loses its way in those.
- Functions of the unit are found by name (`system/library.h`), so that a unit without them gives a line in the log and an error page. Do not import them.
- After every change, run the simulator with all values of `UNIT`.
