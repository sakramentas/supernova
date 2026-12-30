# Recent projects (2018-2026) to get a usable web browser on Windows CE

Research date: 2026-12-30.

How to read the evidence labels used below:
- **[OPENED]** = I opened the primary page or file (GitHub README, commit list, release page, source code).
- **[SEARCH ONLY]** = the fact comes from a search result summary; the page itself was not opened (most sites are unreachable from this machine).
- "Self-reported" = the only witness is the project's own author. I did not run any of these binaries.
- GitHub release pages often show day and month without a year. Where I give 2026 for those, it is inferred from commit dates or metadata.

Status summary (details and sources in the sections below):

| Project | Status | Newest date | OS / device proven | TLS | JavaScript | CSS layout |
|---|---|---|---|---|---|---|
| Positron | Working, downloadable (nightly pre-release) | 2026-12-30 | WM 6.5 / 6.5.3 real devices; WM 5.0 tested; one binary for CE 5.0 to 5.2 | 1.2 (Mbed TLS 2.16.12) | Duktape 2.7.0, off by default | Yes (NetSurf + own additions) |
| Hawk | Working, downloadable | 2026-12-23 | Sigmarion III (CE .NET 4.1), photo | 1.2 and 1.3 (Mbed TLS 3.6.7) | None | None (text view) |
| netsurf-ce | Downloadable (v0.1.0); no proof of use found | 2026-11-22 | Sharp Brain (CE 6.0) is the target | BearSSL, no 1.3 | None | Yes (NetSurf) |
| Lysview browser (Volvo) | Browser code ran in one car | 2026 | Volvo Sensus IHU 3.2 (CE 7) | Whatever the car's Qt 5.1 offers, with new root certificates | The car's 2013 WebKit | Yes, 2013 level |
| Endorphin fork (datadiode) | Released, beta | 2023-01-18 (later builds listed) | WEC 2013 (CE 8) | Not confirmed | QtWebKit | Yes, QtWebKit level |
| Lynx-CE | Work in progress for HTTPS | 2026-08-17 | Sigmarion III (HTTP only) | Does not connect yet | None | None |

## Which browsers or browser-like projects for Windows CE were released or updated between 2018 and 2026?

### Takeaway
The state of the art at the end of 2026 is Positron (NetSurf + Duktape + Mbed TLS), with nightly builds dated 2026-12-30 and self-reported tests on real Windows Mobile 6.5 devices. Hawk is the best-proven TLS 1.3 page view on a real CE device, but it is text only. No project was found that runs modern JavaScript (ES6+) web apps on Windows CE with public proof.

### Cited Findings

**A. Working and downloadable**

*Positron (lyk82468246)*
- Browser and set of 11 C DLLs for Windows Mobile 6 / 6.5 (CE 5.2, ARMV4I); the same binary targets Windows Mobile 5.0 and Windows CE 5.0. It ports Mbed TLS, NetSurf (HTML/CSS/DOM/layout), Duktape, SQLite, libjpeg-turbo, FFmpeg and others, built with Visual Studio 2008 SP1 in C89 [OPENED] — [Positron README](https://github.com/lyk82468246/Positron/blob/main/README.en.md)
- Very active: commits on 2026-12-25 to 2026-12-30 on the first commit page [OPENED] — [Positron commits](https://github.com/lyk82468246/Positron/commits)
- Three rolling pre-releases on 2026-12-30: `nightly` (ZIP for devices and for desktop Win32), `nightly-cab` (CAB installer, version 2026.12.30.07) and `pxi` (sample apps) [OPENED] — [Positron releases](https://github.com/lyk82468246/Positron/releases)
- Size of the project: 1,291 commits, 1 star, 0 forks; no screenshots of real sites in the repository [OPENED] — [Positron repository](https://github.com/lyk82468246/Positron)
- Its own limits: browser JavaScript is disabled by default, and it "does not promise TLS 1.3, full modern Web APIs, complete CSS, or arbitrary website compatibility" [OPENED] — [Positron README](https://github.com/lyk82468246/Positron/blob/main/README.en.md)
- Exact versions: NetSurf 3.11, Mbed TLS 2.16.12 (called a legacy pin by the author), Duktape 2.7.0 [OPENED] — [Positron THIRD_PARTY.md](https://github.com/lyk82468246/Positron/blob/main/THIRD_PARTY.md)
- Real devices named in the developer log: "PA690" (WM 6.5.3, ARMv7 Cortex-A8) and "H-21" (MSM7225, ARM1136 without VFP, WM 6.5). `https://winworldpc.com/` loads with 13 of 13 resources on both. Self-reported [OPENED] — [Positron HANDOFF.md](https://github.com/lyk82468246/Positron/blob/main/.agents/HANDOFF.md)
- Speed on the H-21 for `winworldpc.com`: cold start cut from 41.8 s to 16.8 s, script execution from 20.1 s to 4.0 s. jQuery and Bootstrap ran on that site in the WM6 test and opened its menu; one jQuery timeout test still fails [OPENED] — [Positron HANDOFF.md](https://github.com/lyk82468246/Positron/blob/main/.agents/HANDOFF.md)
- The log lists many modern CSS features added on top of NetSurf: flex, bounded grid, `calc()`, `clamp()`, `@layer`, `@supports`, `:is()`, `color-mix()`, `aspect-ratio`, WebP images. It also mentions layout fixes for `m.ithome.com` and `m.sohu.com` (whether seen on a device or in the Windows build is not stated) [OPENED] — [Positron HANDOFF.md](https://github.com/lyk82468246/Positron/blob/main/.agents/HANDOFF.md)
- Techniques useful for others: Duktape bytecode cache (script start 2774 ms to 253 ms on the PA690) and optional ARMv5/v6/v7 accelerator DLLs for AES, GCM, SHA-256 and bignum [OPENED] — [Positron HANDOFF.md](https://github.com/lyk82468246/Positron/blob/main/.agents/HANDOFF.md)

*Hawk (stingraze)*
- "Tested to work on Sigmarion 3 (Japanese Windows CE.NET 4.1 device)"; the Jornada 720 version runs "but not TLS yet". Built with AI help, uses Mbed TLS [OPENED] — [Hawk README](https://github.com/stingraze/Hawk)
- Photo evidence, which I viewed: a real Sigmarion III showing the English Wikipedia article on PDAs over HTTPS, with the status line "HTTP/1.1 200 OK | TLSv1.3, TLS1-3-CHACHA20-POLY1305-SHA256" [OPENED] — [Hawk photo](https://github.com/stingraze/Hawk/blob/main/sigmarion3-hawk-tls1-3.jpeg)
- Source checked: Mbed TLS 3.6.7 LTS, minimum TLS 1.2, maximum 1.3, certificate verification required, 113 Mozilla root certificates embedded, built with CeGCC 9.3.0 [OPENED, inside the zip] — [hawk-browser-12-20-2026-final.zip](https://github.com/stingraze/Hawk/blob/main/latest/hawk-browser-12-20-2026-final.zip)
- Limits stated in that zip: no JavaScript, no CSS layout engine, no image rendering, no persistent cookies. Forms work; Bing, DuckDuckGo HTML and FrogFind give usable results; Google Search may answer with a page that requires JavaScript [OPENED, inside the zip] — [hawk-browser-12-20-2026-final.zip](https://github.com/stingraze/Hawk/blob/main/latest/hawk-browser-12-20-2026-final.zip)
- Commits run at least from 2026-12-08 to 2026-12-23 [OPENED] — [Hawk commits](https://github.com/stingraze/Hawk/commits/main)

*netsurf-ce (Gadgetoid)*
- NetSurf for Windows CE 6.0 on the Sharp Brain (PW-SH1, PW-SH2 and similar): framebuffer frontend, own CE display surface, HTTP(S) fetcher over BearSSL on worker threads, stb_image for PNG and JPEG. Not supported: JavaScript, SVG, TLS 1.3 [OPENED] — [netsurf-ce README](https://github.com/Gadgetoid/netsurf-ce)
- First commit 2026-10-29, latest 2026-11-16 [OPENED] — [netsurf-ce commits](https://github.com/Gadgetoid/netsurf-ce/commits/main)
- Release v0.1.0 on 22 November with 4 assets [OPENED] — [netsurf-ce releases](https://github.com/Gadgetoid/netsurf-ce/releases)
- The README has no screenshots and no list of tested sites [OPENED] — [netsurf-ce README](https://github.com/Gadgetoid/netsurf-ce)

*Endorphin fork and Qt5WebKit for WEC2013 (datadiode)*
- Fork of the Endorphin browser (Qt + WebKit) for Windows Embedded Compact 2013 (CE 8.0), version 0.12.1 dated 2023-01-18, labelled beta, with an ARM build. The author warns it is not a secure browser because of known QtWebKit flaws [SEARCH ONLY] — [HPC:Factor news 858](https://www.hpcfactor.com/news/858/new-windows-ce-80-endorphin-based-web-browser)
- The HPC:Factor software list carries later builds, up to 0.12.1-47 [SEARCH ONLY] — [HPC:Factor SCL category](https://www.hpcfactor.com/scl/categories.asp?catID=51)
- Its engine source is public: "Fork of Qt5 (5.5.1 with backports) to build Qt5WebKit for WEC2013". The README compares html5test.com and browserleaks.com/ssl results with the Zetakey demo in images (images not viewed). The repository has no releases [OPENED] — [SfQtWebKit](https://github.com/datadiode/SfQtWebKit)

*Remote rendering (the page runs on another computer)*
- Web Rendering Proxy (WRP) 4.9.5 was announced on HPC:Factor; it sends pages as image plus image map, or as simple HTML [SEARCH ONLY] — [HPC:Factor news 905](https://www.hpcfactor.com/news/905/web-rendering-proxy-495)
- A forum user reports browsing on an NEC MobilePro 900c through WRP, and that it works even on Pocket IE 3 without JavaScript, though slowly. Browservice needs a client with JavaScript, which excludes many Jornada models [SEARCH ONLY] — [HPC:Factor thread 21216](https://www.hpcfactor.com/forums/forums/thread-view.asp?tid=21216&start=1)
- A maintained Browservice fork uses CEF (Chromium) 158 [SEARCH ONLY] — [alex-286/browservice](https://github.com/alex-286/browservice)

**B. Work in progress**
- Lynx-CE (stingraze): text browser built with CeGCC, shown in a YouTube video on a Sigmarion III, follows links since 2024-12-30. HTTPS does not work: the 2026-06-22 note says "couldn't connect to TLS yet" and every item of its TLS checklist is unticked. Latest note 2026-08-17 suggests wolfSSL [OPENED] — [Lynx-CE README](https://github.com/stingraze/Lynx-CE)
- stingraze/tinybrowser: "A tiny browser for Windows CE (in alpha). Works on Windows CE 4.1 and above" [SEARCH ONLY; its README file returned 404] — [tinybrowser](https://github.com/stingraze/tinybrowser)

**C. Older commercial or historical, for context**
- Zetakey HTML5 WebKit browser for CE / Windows Mobile / Embedded Compact advertises TLS 1.2 with an updated OpenSSL [SEARCH ONLY] — [Zetakey](https://www.zetakey.com/browser.php). HPC:Factor lists builds from 2016 [SEARCH ONLY] — [HPC:Factor SCL 1132](https://www.hpcfactor.com/scl/1132/Zetakey_Solutions_Limited/Zetakey_HTML5_Browser/version_20161025)
- The official WebKit WinCE port descends from Torch Mobile's work and targeted CE 5.0, tested on CE 6.0; the wiki page dates from about 2013 [SEARCH ONLY] — [WebKit Trac WinCE](https://trac.webkit.org/wiki/WinCE)

**D. False leads (do not cite as CE browsers)**
- CHE-11/ce-browser is a Windows desktop browser on Tauri and WebView2; "ce" has nothing to do with Windows CE [OPENED] — [ce-browser](https://github.com/CHE-11/ce-browser)
- The XDA thread "Opera Mobile and TLS 1.2" is in the Nook Touch forum, so it concerns an Android e-reader and not Windows Mobile [SEARCH ONLY; judged from the forum path in the URL] — [XDA thread 3843524](https://forum.xda-developers.com/nook-touch/general/opera-mobile-tls-1-2-t3843524/page2)

### Inferences
- NetSurf is the engine that people actually manage to port to CE in 2026: two independent projects (Positron, netsurf-ce) chose it.
- Positron is ahead of the others in CSS and JavaScript, but Duktape is mostly an ES5 engine, so scripts written for current browsers will often fail to parse. VitaSurf measured exactly this with NetSurf's Duktape (see the last section).
- Several of these projects state that AI tools wrote much of the code (Hawk, Lynx-CE, Lysview, SPAppstore), and nearly all of the 2026 activity started in the second half of the year.

### Gaps
- No independent user report was found for Positron, Hawk or netsurf-ce. All results are self-reported; Hawk is the only one with a device photo that I could view.
- No Positron test on Windows CE 6 or 7 was found; the project does not claim it. Its log says WM 5.0 was tested, while the dedicated CE 5.0 checks are still pending — [Positron HANDOFF.md](https://github.com/lyk82468246/Positron/blob/main/.agents/HANDOFF.md)
- hpcfactor.com could not be opened from this machine, so version details of Endorphin and forum user reports rest on search summaries.
- Searches aimed at Reddit, Hacker News, YouTube, MSFN, 4PDA/Habr and Japanese and Chinese communities returned no additional CE browser. This is weak evidence of absence, because the search tool indexes those sites poorly.
- GitHub topic lists were read only for the first 20 entries each (of 102 for `windows-ce`, 56 for `wince`, 85 for `windows-mobile`).

## Did anybody put a modern browser on Windows CE car head units, and how?

### Takeaway
On Volvo Sensus (Windows CE 7), the one browser whose code I could verify is Lysview's, and it reuses the car's own 2013 Qt WebKit. For Ford Sync 2, Hyundai/Kia, Renault/Dacia, LG MyLink and Chinese CE 6 units, active 2026 modding exists (mostly CarPlay and Android Auto), but no browser was found.

### Cited Findings

**Volvo Sensus (SPA platform)**
- The unit is described as Windows CE 7, ARM, Qt 5.1 [OPENED] — [sensus-slint README](https://github.com/AYastrebov/sensus-slint)
- Lysview has News, Wikipedia and Browser tiles. The browser "uses the web engine that is in the car already, from 2013. Simple pages work best, and it plays no video"; no cookies, no history; "do not log in, bank or pay with it" [OPENED] — [Lysview README](https://github.com/Lystic317/lysviewv2.0)
- Proof level: "Its CarPlay and browser code has run in one car (an IHU 3.2)"; that package itself had not been tried in a car [OPENED] — [Lysview README](https://github.com/Lystic317/lysviewv2.0)
- Technique, from the source: a separate `Web.exe` subclasses `QWebPage` from the car's Qt 5.1, renders without a window and shares the picture through memory. It adds Mozilla root certificates to Qt's SSL sockets, bypasses the unit's proxy ("which denies every site"), opens the firewall, converts JPEG photos to bitmaps for WebKit, and cannot read WebP [OPENED] — [Lysview web/main.cpp](https://github.com/Lystic317/lysviewv2.0/blob/main/web/main.cpp)
- A newer Lysview line by Zephyre195 (2.1.0) keeps the same browser and wording, and adds a beta for IHU 3.0 [OPENED] — [Zephyre195/lysviewv2.0](https://github.com/Zephyre195/lysviewv2.0)
- The app installer is SPAppstore by aaayd, shown in the car as "Homebrew"; it installs through a USB `.vbf` file offered by the car as a Gracenote update, and states support for IHU 3.0, 3.1 and 3.2 [OPENED] — [SPAppstore README](https://github.com/aaayd/SPAppstore)
- The default app catalogue lists CarPlay Full, Android Auto+, Doom, Weather, Fuel, Lichess and others; Lysview is the only entry that mentions a browser [OPENED] — [SPAppstore-Repo](https://github.com/nis057489/SPAppstore-Repo)
- OpenIHU provides an SDK (v0.1) and full-screen CarPlay patch scripts; its SDK sample app had run only in an emulator [OPENED] — [OpenIHU](https://github.com/x119/OpenIHU)
- AYastrebov's apps are written in Rust with Slint. Showcase 0.1.0 ran in one car with IHU 3.2; it bundles BearSSL. None of the listed apps is a browser [OPENED] — [AYastrebov/sensus-apps](https://github.com/AYastrebov/sensus-apps), [sensus-slint](https://github.com/AYastrebov/sensus-slint)
- Search also surfaced `sakramentas/supernova`, described as a browser with its own new engine for Sensus, tested in a car with IHU 3.2 only [SEARCH ONLY] — [sakramentas/supernova](https://github.com/sakramentas/supernova). Its name matches the local working folder, so I did not open it and do not count it as outside evidence.

**Ford**
- sync2hacks for Ford SYNC 2 / MyFord Touch (Windows CE 6, 2010-2016) installs custom software from USB through a flaw in background image handling, and includes AutoKit for CarPlay and Android Auto dongles. Tested only on firmware 3.10. Its README does not mention any browser [OPENED] — [ford-sync2-hacks](https://github.com/dolfies/ford-sync2-hacks)

**Other CE units active in December 2026 (none described as a browser)**
- Hyundai i40 Android Auto mod (LG GEN15), Renault/Dacia Media Nav CarPlay, Alfa Romeo Giulietta Uconnect VP2 apps, Hyundai i30 navigation unit analysis, FineDrive BF300 interface (CE 7) [OPENED] — [GitHub topic windows-ce](https://github.com/topics/windows-ce?o=desc&s=updated)
- LG MyLink custom program installer, Ford SYNC 1.1 reverse engineering [OPENED] — [GitHub topic wince](https://github.com/topics/wince?o=desc&s=updated)
- A Hyundai/Kia/Genesis browser exists for Gen5W units with the GeckoView engine, but those units run Android and not Windows CE [SEARCH ONLY] — [gen5w-web-browser](https://github.com/DeFlight/gen5w-web-browser)
- Threads on Chinese CE 6 head units discuss launching programs by pointing the unit's GPS path to an SD card, and problems with Wi-Fi dongles; no working HTTPS browser is reported [SEARCH ONLY] — [XDA thread 2765809](https://forum.xda-developers.com/showthread.php?t=2765809)

### Inferences
- Lysview is the cheapest route on Sensus (no engine to port), but it is capped at 2013 web features. Modern layouts, ES6 scripts and WebP need a new engine.
- A route that launches unsigned programs exists on Volvo Sensus and Ford SYNC 2, so on those two units the missing piece is the browser and not access.

### Gaps
- Nothing found for Fiat Blue&Me, Ford Sync 1 or Kia CE units with a browser.
- TLS version reached by the Sensus Qt 5.1 was not established; the source only shows that secure sockets are available and that certificates are added.
- I did not find screenshots from a car of Lysview's browser on real sites.

## Who solved modern TLS (1.2/1.3) on Windows CE, and with what?

### Takeaway
This problem is solved: since late 2026 there are at least three public ways reported working on real devices (wolfSSL in CeHttps, Mbed TLS 3.6 in Hawk, Mbed TLS 2.16 in Positron), and TLS 1.3 is shown in a photo on a CE 4.1 device and reported by its author on a CE 5.2 device. No on-device IE Mobile or Opera Mobile revival was found; IE Mobile works only behind a proxy.

### Cited Findings
- **wolfSSL — CeHttps (oseart55):** TLS 1.3 and 1.2 for .NET CF 3.5 and C, own root certificates, verification always on, about 600 KB DLL. Tested on a Zebra MC55A (Windows Embedded Handheld 6.5, CE 5.2, PXA32x 806 MHz), where the author says it runs in production. Other CE 5/6 devices "should work", untested. Licence GPLv3 [OPENED] — [CeHttps README](https://github.com/oseart55/CeHttps)
- CeHttps v1.0.0 was released on 27 November, built with Visual Studio 2008 against wolfSSL 5.9.4 [OPENED] — [CeHttps releases](https://github.com/oseart55/CeHttps/releases)
- CeHttps lessons: ChaCha20-Poly1305 is the fastest cipher without AES hardware; alignment-safe builds are needed on ARMv5; wrong device clocks make root certificates fail, so it includes SNTP clock sync [OPENED] — [CeHttps README](https://github.com/oseart55/CeHttps)
- **Mbed TLS 3.6.7 — Hawk:** TLS 1.3 to Wikipedia on a real Sigmarion III (CE .NET 4.1), shown in a photo [OPENED] — [Hawk photo](https://github.com/stingraze/Hawk/blob/main/sigmarion3-hawk-tls1-3.jpeg)
- **Mbed TLS 2.16.12 — Positron:** verified TLS on WM 6.5 devices; TLS 1.3 not promised [OPENED] — [Positron THIRD_PARTY.md](https://github.com/lyk82468246/Positron/blob/main/THIRD_PARTY.md), [README](https://github.com/lyk82468246/Positron/blob/main/README.en.md)
- **BearSSL — netsurf-ce:** used for HTTPS on CE 6.0, without TLS 1.3 [OPENED] — [netsurf-ce README](https://github.com/Gadgetoid/netsurf-ce). Also bundled in a Sensus CE 7 app [OPENED] — [sensus-slint](https://github.com/AYastrebov/sensus-slint)
- **OpenSSL — nPOPuk.NEXT 3.05 beta (e-mail client):** uses OpenSSL 3.0.7 with wcecompat, requires CE 4.2 or later; testers were asked about TLS 1.2/1.3 [SEARCH ONLY] — [HPC:Factor SCL 2143](https://www.hpcfactor.com/scl/2143/SojunPOPuk/nPOPuk.NEXT/version_3.05.BETA)
- **System TLS on CE 2013:** a Toradex forum post describes enabling TLS 1.2 through SCHANNEL registry keys; the poster ended up using a commercial library [SEARCH ONLY] — [Toradex 29839](https://community.toradex.com/t/tls-1-2-support-on-windows-ce-2013/29839). CE 6 WinInet stops at TLS 1.0 [SEARCH ONLY] — [Toradex 7644](https://community.toradex.com/t/https-on-wince6/7644)
- **Proxy for IE Mobile — PocketStylus:** an Android app that emulates Windows Mobile. It ends the old TLS itself and opens a modern connection with BoringSSL, after installing its own certificate authority. Its documentation reports example.com and Wikipedia opening in IE Mobile on WM 5.0, 6.1.4 and 6.5.3. This is an emulator feature, not a program for a physical CE device [OPENED] — [StylusPPC research-tls-proxy.md](https://github.com/UiharuKazari2008/StylusPPC/blob/main/docs/research-tls-proxy.md)
- The same document measured that IE Mobile sends no SNI and only TLS 1.0 with old ciphers, so a transparent proxy cannot learn the host name from the handshake [OPENED] — [StylusPPC research-tls-proxy.md](https://github.com/UiharuKazari2008/StylusPPC/blob/main/docs/research-tls-proxy.md)

### Inferences
- For a new C or C++ browser, Mbed TLS 3.6 LTS is the best-documented choice: it is the version behind the Hawk photo, and Tilefinch uses the same release on the PSP. It avoids the GPLv3 of CeHttps.

### Gaps
- No stunnel port for CE from this period was found.
- No Opera Mobile (Windows Mobile) revival with a new TLS stack was found.

## Which modern toolchains can build for CE today, and which JavaScript engines have been reported running on CE?

### Takeaway
Toolchains are no longer the obstacle: in 2026 there are at least four public clang/LLVM or GCC toolchains with C++17 to C++23 for CE ARM, plus Rust. For JavaScript, only Duktape and old JavaScriptCore (inside Qt WebKit) are shown running on CE; no public QuickJS port to CE was found.

### Cited Findings

**Toolchains**

| Toolchain | Compiler and languages | CE versions | Date | Proof |
|---|---|---|---|---|
| CeGCC fork by palian-tech | GCC 16.2, C and C++ up to C++23, no threads | ARM CE 6 and 7; SH-4 CE 5.0 | v16.2.0-ce.4, 25 Oct | Test suite passed in emulators |
| grimace | clang/lld, C and C++ (libc++) | CE 1.0 to 6.0; "CE 7.0 and later aren't targets" | llvm-builds v8, 29 Nov | Builds netsurf-ce |
| wince-toolchain (samusun343-ai) | LLVM 23.1.7 clang/lld + Rust 1.100.1-dev with `std` | `armv5te-unknown-wince` | release of 17 Dec | Author's samples |
| clang-retro/wince-sdk | clang, no Microsoft files | CE 5.0+ and WM 5+; ARM, x86, MIPS, SuperH | updated 2026-12-27 | Not checked |
| rust-wince | Rust, `core` and `alloc` | iPAQ 214, WM 6 | updated 2026-12-29 | Experimental |

- CeGCC GCC 16.2 facts [OPENED] — [cegcc-build v16.2.0-ce.4](https://github.com/palian-tech/cegcc-build/releases/tag/v16.2.0-ce.4)
- grimace targets and the CE 7 exclusion [OPENED] — [grimace README](https://github.com/grimace-sdk/grimace); its LLVM fork follows Microsoft's CE ARM calling standard, "which no LLVM release has" [OPENED] — [llvm-builds README](https://github.com/grimace-sdk/llvm-builds), [releases](https://github.com/grimace-sdk/llvm-builds/releases)
- wince-toolchain contents [OPENED] — [wince-toolchain README](https://github.com/samusun343-ai/wince-toolchain); release date [SEARCH ONLY] — [v1.100.1-dev.1](https://github.com/samusun343-ai/wince-toolchain/releases/tag/v1.100.1-dev.1)
- clang-retro SDK [OPENED] — [wince-sdk README](https://github.com/clang-retro/wince-sdk); rust-wince [OPENED] — [rust-wince README](https://github.com/egavriloff/rust-wince)
- **Zig:** Lysview and SPAppstore, both for the CE 7 head unit, are built with `pip install ziglang` and a Python script, with no Microsoft tools [OPENED] — [Lysview README](https://github.com/Lystic317/lysviewv2.0), [SPAppstore README](https://github.com/aaayd/SPAppstore)
- **Rust on CE 7:** a Rust + Slint app ran in one car [OPENED] — [sensus-slint](https://github.com/AYastrebov/sensus-slint)
- **Visual Studio 2008** is still used by Positron and CeHttps [OPENED] — [Positron README](https://github.com/lyk82468246/Positron/blob/main/README.en.md), [CeHttps releases](https://github.com/oseart55/CeHttps/releases)
- An x86 CE compiler based on CeGCC was published in 2024 [SEARCH ONLY] — [colinfinck.de](https://colinfinck.de/posts/a-new-windows-ce-x86-compiler-in-2024/)
- **Emulators for testing:** CERF, a Windows CE emulator in permanent beta, non-commercial licence [OPENED] — [gweslab/cerf](https://github.com/gweslab/cerf)

**JavaScript engines on CE**
- Duktape 2.7.0: running on real WM 6.5 devices inside Positron, including jQuery and Bootstrap on one real site (self-reported) [OPENED] — [Positron HANDOFF.md](https://github.com/lyk82468246/Positron/blob/main/.agents/HANDOFF.md)
- JavaScriptCore: used through the car's own Qt 5.1 WebKit by Lysview on CE 7 [OPENED] — [Lysview web/main.cpp](https://github.com/Lystic317/lysviewv2.0/blob/main/web/main.cpp); and through Qt5WebKit for WEC2013 [OPENED] — [SfQtWebKit](https://github.com/datadiode/SfQtWebKit)
- QuickJS: three differently worded searches found no CE port [SEARCH ONLY]; the nearest hits were desktop Windows builds such as [QuickJS-Windows-Build](https://github.com/mengmo/QuickJS-Windows-Build)

### Inferences
- QuickJS on CE looks feasible: it already runs on other small devices, including a 333 MHz PSP (next section), and the 2026 compilers cover the C it needs. A public CE port would apparently be a first.
- For CE 7, the candidates are CeGCC 16.2, Zig, and the clang-retro SDK; grimace excludes it.

### Gaps
- No report found of Hermes, V8, JerryScript or mujs running on CE, and none of Go targeting CE.
- I did not confirm how Lysview and SPAppstore call Zig (presumably as a C/C++ compiler) or which CE versions its output supports beyond the head unit.
- No public size or speed numbers for these toolchains on CE hardware.

## What did sibling systems do, and would it carry over to CE?

### Takeaway
The approach that carries over is the PSP and PS Vita one: a small HTML/CSS engine, QuickJS and Mbed TLS with strict memory limits. The Chromium ports do not carry over, because they need the Windows NT system interfaces and far more memory.

### Cited Findings

**Small engine + QuickJS (closest to CE)**
- **Tilefinch (Sony PSP):** pages, JavaScript, WebAssembly and video run on the device without a proxy, on a 333 MHz CPU with 64 MB. Known limits: heavy apps are slow (a large chat app can take most of a minute before typing) and Cloudflare managed challenges fail [OPENED] — [Tilefinch README](https://github.com/stjanovitz/tilefinch)
- Architecture: Lexbor DOM, QuickJS, own cascade and layout, curl + Mbed TLS + nghttp2, built-in script code precompiled to QuickJS bytecode, fixed memory budgets per page [OPENED] — [Tilefinch ARCHITECTURE.md](https://github.com/stjanovitz/tilefinch/blob/main/docs/ARCHITECTURE.md)
- Versions: Lexbor 3.0.0, Bellard QuickJS with local changes, Mbed TLS 3.6.7 LTS [OPENED] — [Tilefinch THIRD_PARTY_NOTICES.md](https://github.com/stjanovitz/tilefinch/blob/main/THIRD_PARTY_NOTICES.md)
- Release 0.1.70 on 30 December, with ten releases since 14 December [OPENED] — [Tilefinch releases](https://github.com/stjanovitz/tilefinch/releases). Independent press coverage in October 2026 [SEARCH ONLY] — [Hackaday](https://hackaday.com/2026/10/13/a-modern-browser-for-the-playstation-portable/)
- Reuse limits: the engine library says Windows "is not supported" [OPENED] — [LIBTILEFINCH.md](https://github.com/stjanovitz/tilefinch/blob/main/docs/LIBTILEFINCH.md); the engine is source-available under its own Community License, not an open-source licence [OPENED] — [Tilefinch README](https://github.com/stjanovitz/tilefinch)
- **VitaSurf (PS Vita):** NetSurf with quickjs-ng and hand-written DOM bindings, flexbox, grid, `:has()`, WebAssembly; alpha [OPENED] — [VitaSurf README](https://github.com/Breezyslasher/VitaSurf)
- VitaSurf measured both engines on hardware (merged 2026-09-11). With Duktape every script on the Python docs page failed to parse (4.0 s); with QuickJS they ran (5.7 s). Wikipedia took 14.9 s with Duktape and 20.0 s with QuickJS, running its full module loader [OPENED] — [VitaSurf PR 3](https://github.com/Breezyslasher/VitaSurf/pull/3)
- **netsurf-symbian (Phorepoc OS and Symbian^3 phones):** NetSurf with QuickJS-ng; the package for older phones uses Mbed TLS 3.6, because OpenSSL adds almost a megabyte [OPENED] — [netsurf-symbian README](https://github.com/Phorepoc/netsurf-symbian)

**Full Chromium ports**
- **Venetium (Windows RT / Windows 10 ARM32, Surface RT and Surface 2):** Chromium 150 on top of Supermium, with a set of 76 patches; the author wrote the ARM32 part. v1.0 on 7 October, v1.4 on 24 November [OPENED] — [Venetium README](https://github.com/hamed7ir/venetium), [releases](https://github.com/hamed7ir/venetium/releases)
- V8's ARM JIT was ported to Thumb-2 because Windows RT 8.x runs only Thumb-2 code; 698 of 700 device tests passed at first, Speedometer 3.1 score 1.18 on a Surface RT [OPENED] — [v8-thumb2-rt](https://github.com/hamed7ir/v8-thumb2-rt)
- **Windows 10 Mobile phones:** venetium-w10m, "usable, early", runs on an HP Elite x3 and on a Lumia 650 with 1 GB of RAM [OPENED] — [venetium-w10m](https://github.com/Computershik73/venetium-w10m)
- **Supermium** brings current Chromium to old Windows but only for x86 and x64, according to Venetium's author [OPENED] — [Venetium README](https://github.com/hamed7ir/venetium)

**System TLS replacement**
- **Symbian:** a Mbed TLS 3.4.1 based patch replaces the system SSL library, so existing browsers gain TLS 1.2 and optional 1.3; updated 2025-01-23 [SEARCH ONLY] — [nnproject.cc/tls](https://nnproject.cc/tls/)

### Inferences
- The Chromium technique does not transfer: Venetium patches API gaps between Windows versions of the NT family, while CE has a different kernel, a reduced Win32 and usually 64 to 512 MB of memory. This is my technical judgement, not a sourced test.
- The Symbian technique (replace the system TLS library) could in principle revive IE Mobile or in-car programs on CE. No one was found doing it on CE.
- The VitaSurf comparison is the strongest public argument for QuickJS over Duktape in a NetSurf-based CE browser. The cost is longer load times, because the scripts really run.

### Gaps
- No memory or speed figures for QuickJS on CE exist publicly.
- Tilefinch and VitaSurf results are mostly self-reported, apart from press coverage of Tilefinch that I could not open.
