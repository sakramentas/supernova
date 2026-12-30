# Native browser-engine ports to Windows CE (CE 4/5/6, WEC7, WEC2013, Pocket PC / Windows Mobile 5-6.5)

Evidence labels used on each line:
- **[PRIMARY]** = I opened the source itself (git history, source file, README).
- **[SEARCH ONLY]** = the fact comes from a web-search result summary; the page could not be opened from this machine (host blocked). Treat wording as paraphrase, not quotation.
- **[VENDOR CLAIM]** / **[FORUM CLAIM]** = not independently verified.

Method note: commit histories of WebKit, Chromium (which includes Blink), V8, Gecko, qtbase, QtWebKit and Qt WebEngine were cloned and searched locally by commit message. "No commits found" means no commit message mentions CE; it does not prove no private port existed.

## Overview: which port got furthest in web standards?

### Takeaway
No native CE engine reaches the 2026 baseline (ES2015+ modules, CSS grid, custom properties, TLS 1.3). The newest *mainstream* engine code that still contained a CE port is WebKit trunk r173948 (version 601.1, 25 Sep 2014): complete ES5 plus fragments of ES6, unprefixed flexbox, no usable grid, no CSS variables. The newest CE-specific code with a released toolchain path is QtWebKit 5.6 (538.1). The only projects still moving are small-engine hobby ports, nearly all started in 2026.

### Cited Findings

Inventory table. Sources are in the sections below. Cells about JS level, JIT and TLS that have no matching line below are inferred from the engine's age, not documented:

| Port | Engine / version | CE versions, CPU | JS level, JIT | TLS | Source public? | Last date | State on 2026-12-30 |
|---|---|---|---|---|---|---|---|
| WebKit upstream "WinCE port" | WebKit trunk, up to 601.1 (r173948) | CE 5 recipe on the wiki; after Sep 2013 only toolchains with C++11 (WEC2013) | ES5 + Map/Set/WeakMap/Promise; baseline JIT on by default from Sep 2012 | OS WinINet/Schannel | Yes, WebKit git | Last CE fix Nov 2013; removed 25 Sep 2014 | Dead |
| Zetakey public port | WebKit 537.32 era (about r143561-r143898, late Feb 2013) | WEC2013, ARM Thumb-2 | ES5; hand-written Thumb-2 JIT trampolines | not stated | Yes, 12 modified files | 12 May 2015 | Dead |
| Zetakey commercial browser | WebKit, version undisclosed | CE 5/6, WEC7, WEC2013, WM; ARM, x86 | JavaScriptCore; JIT undisclosed | TLS 1.2 (vendor) | No | Last dated build 18 Jul 2018 | Site up, no newer build found |
| QtWebKit in Qt 5.6 | 538.1 | CE 6, WEC7, WEC2013; ARM, x86 | ES5; JIT off by default on CE | OpenSSL | Yes | Qt 5.6.3, Aug-Sep 2017 | Dead |
| QtWebKit in Qt 4.8 | 534.34 | CE 5, CE 6, WEC7, WM5-6.5; ARM, x86, MIPS, SH4 | ES5 (mostly); JIT off by default on CE | OpenSSL | Yes | 4.8 branch head Jul 2015 | Dead |
| Iris Browser (Torch Mobile) | WebKit 2009 | Windows Mobile 5/6 | SquirrelFish Extreme (listed); JIT on CE unproven | ? | Port code upstreamed | 1.1.9, 6 Jul 2009 | Dead |
| Zebra Enterprise Browser | "WebKit", version undisclosed | CE 6, CE 7, WEH 6.5; ARM | ? | TLS 1.2 with WebKit engine | No | 2.0.1.0, Dec 2018 | Not updated for CE |
| Ekioh Embedded Browser | WebKit, version undisclosed | "Windows CE & Windows Mobile" | ? | ? | No | ? | Still listed; date unclear |
| Bsquare HTML5 engine | undisclosed | CE 6, WEC7; ARM | ? | ? | No | ? | Toradex page unmaintained |
| NetFront Browser NX | WebKit | "Windows CE" in 2011 release | ? | ? | No | announced 7 Jun 2011 | No CE evidence after |
| Opera Devices 10 for WinCE / SDK 10.15 | Presto | "WinCE" | Futhark-era engine (inferred), no JIT data | ? | No | Jan 2010 (beta) | Dead |
| Opera Mobile 10 | Presto | Windows Mobile 5+ | same | ? | No | 16 Mar 2010 | Dead |
| Firefox 3.6 / Fennec alpha | Gecko 1.9.2 era | CE 6 (Firefox), WM6 (Fennec); ARM | ES5 partial; TraceMonkey JIT present | NSS (TLS 1.0 era, inferred) | Yes, Gecko history | 3.6b4/3.6rc1; Fennec alpha 3 (2009) | Dead; code removed 2011 |
| Minimo 0.2 | Gecko | Pocket PC 2003 / WM5 | pre-ES5 | NSS | Yes | Mar 2007 | Dead |
| IE Embedded on WEC7 / WEC2013 | IE7 Trident, IE8 JScript | WEC7, WEC2013 | ES3 class; interpreter | TLS 1.2 after 2018 updates | No | IE7 support ended Oct 2023 | Out of support |
| IE Mobile 6 | IE6 Trident | WM 6.1.4 / 6.5, CE 6 | JScript 5.7 (MS document) | TLS 1.0 | No | 2009 | Dead |
| Positron | NetSurf 3.11 + Duktape 2.7.0 | CE 5.0, WM5, WM6-6.5; ARMV4I | ES5.1 + partial ES6, no modules; interpreter; JS off by default | TLS 1.2 max (Mbed TLS 2.16.12) | Yes | commits on 30 Dec 2026 | **Alive** |
| netsurf-ce | NetSurf git | CE 6.0 (Sharp Brain), ARM | none | BearSSL, no TLS 1.3 | Yes | v0.1.0; 22 Nov 2026 | **Alive**, new |
| pElinks | ELinks renderer | CE 2.0 (SH-3), CE 2.11/3.0, WM2003-6.5; ARM | none documented | HTTPS via Mbed TLS | Yes | v0.13.0, 23 Dec 2026 | **Alive** |
| Hawk | own small engine, unspecified | CE .NET 4.1; ARM | unspecified | TLS 1.3 shown in a screenshot | Yes | 23 Dec 2026 | **Alive**, experimental |

Feature level of the last WebKit revision that still had the CE port (r173948, parent of the removal commit):
- **[PRIMARY]** Version file says 601.1 — [Version.xcconfig at c14ea5fc](https://github.com/WebKit/WebKit/blob/c14ea5fc7d937d7fe375044dc57277b9d739146b/Source/WebKit/mac/Configurations/Version.xcconfig)
- **[PRIMARY]** In the JavaScript keyword table, `class`, `extends`, `super`, `import`, `export` are only RESERVED, and `let`, `static`, `yield` are reserved in strict mode: no ES6 classes, modules, `let` or generators — [Keywords.table](https://github.com/WebKit/WebKit/blob/c14ea5fc7d937d7fe375044dc57277b9d739146b/Source/JavaScriptCore/parser/Keywords.table)
- **[PRIMARY]** The runtime does contain Promise, Map, Set, WeakMap and typed arrays — [JavaScriptCore/runtime](https://github.com/WebKit/WebKit/tree/c14ea5fc7d937d7fe375044dc57277b9d739146b/Source/JavaScriptCore/runtime)
- **[PRIMARY]** Flexbox properties are unprefixed; grid exists only as `-webkit-grid-*`; transforms and animations are prefixed — [CSSPropertyNames.in](https://github.com/WebKit/WebKit/blob/c14ea5fc7d937d7fe375044dc57277b9d739146b/Source/WebCore/css/CSSPropertyNames.in)
- **[PRIMARY]** CMake defaults: CSS grid OFF, video OFF, WebGL OFF, Web Audio OFF, touch events OFF, IndexedDB OFF; Promises ON, WebSockets ON, template element ON, JIT ON. The CE options file does not override those — [WebKitFeatures.cmake](https://github.com/WebKit/WebKit/blob/c14ea5fc7d937d7fe375044dc57277b9d739146b/Source/cmake/WebKitFeatures.cmake), [OptionsWinCE.cmake](https://github.com/WebKit/WebKit/blob/c14ea5fc7d937d7fe375044dc57277b9d739146b/Source/cmake/OptionsWinCE.cmake)
- **[PRIMARY]** A search of WebCore/css and the CMake files at that revision finds no CSS variables code — [same tree](https://github.com/WebKit/WebKit/tree/c14ea5fc7d937d7fe375044dc57277b9d739146b/Source/WebCore/css)

Published test scores found:
- Iris Browser: Acid3 100/100, one of the first mobile browsers to do so; one table credits official release 1.1.4 on 14 Mar 2009, while Torch Mobile claimed it for 1.1.3 with font glitches **[SEARCH ONLY]** — [Wikipedia](https://en.wikipedia.org/wiki/Iris_Browser), [XDA thread](https://xdaforums.com/t/torch-mobile-iris-browser-v1-1-3-for-windows-mobile-5-6-updated-02-25-09.484417/), [Acid3 table](https://www.wikiwand.com/ja/articles/Acid3)
- Zetakey: 294/450 on html5test.com, dated 22 Jun 2011; the same page also carries 155 HTML5 points and Acid3 95 (measured 93), probably an earlier build **[SEARCH ONLY] [VENDOR CLAIM]** — [Zetakey news](https://www.zetakey.com/news.php)
- IE7 (desktop) fails Acid2 and Acid3 **[SEARCH ONLY]** — [Wikipedia mirror](https://wiki-mirror.cla.umn.edu/wiki/Internet_Explorer_7)

### Inferences
- If "furthest" means *engine code that provably had CE support*, the answer is WebKit trunk, at most the 601.1 level. The last revision with evidence of someone fixing the CE build is from November 2013, so the realistic high-water mark is a WebKit of about October-November 2013.
- If "furthest" means *something you could install*, the best documented candidate is Zetakey's July 2018 build, but its WebKit version is not published, so its real level is unknown.
- If "furthest" means *CSS coverage in a project alive today*, Positron is notable: it documents a bounded grid subset and `var()`, which the 2014 WebKit port lacked. It is far behind WebKit in JavaScript, DOM completeness and speed.
- Most sites of 2026 that ship ES2015+ syntax or ES modules would fail at parse time in every engine listed, because none implements classes, arrow functions and modules (WebKit case proven by the keyword table; the others inferred from age or from their own documentation).

### Gaps
- No HTML5test or Acid3 score found for any CE browser after 2011.
- WebKit versions inside Zetakey (2015-2018), Zebra, Ekioh and Bsquare products are not published in anything I could reach.

## WebKit on Windows CE: Iris / Torch Mobile and the upstream "WinCE port"

### Takeaway
Torch Mobile upstreamed its CE code in mid-2009, was bought by RIM in August 2009, and Patrick Gansterer then maintained the port almost alone until November 2013. It was removed on 25 September 2014 as unmaintained. The JIT did work as a supported configuration on ARM with Microsoft's compiler: it was switched on by default in September 2012.

### Cited Findings

Timeline
- **[PRIMARY]** Sep-Nov 2008: first CE fixes in WebKit come from Trolltech/Nokia engineers (Joerg Bornemann, Simon Hausmann) for QtWebKit — [commit d052594c](https://github.com/WebKit/WebKit/commit/d052594c3513b1f913921b461e696b2d650b7f18), [commit 6705a26b](https://github.com/WebKit/WebKit/commit/6705a26baba4e8c230c21305440cc1685020d6a5)
- **[PRIMARY]** 17 Jun 2009: Torch Mobile (George Staikos, Adam Treat, Yong Li, Joe Mason) starts landing the port under bug 23155 and later bug 27543 — [r44765, commit c83200b8](https://github.com/WebKit/WebKit/commit/c83200b8b21efecf9fa96386f0a1443916ccc1a6)
- **[SEARCH ONLY]** Aug 2009: RIM buys Torch Mobile; Staikos says work on Windows Mobile and Windows CE stops — [Windows Central](https://www.windowscentral.com/rim-purchases-torch-mobile-iris-browser-windows-mobile-will-be-discontinued), [BetaNews](https://betanews.com/article/rim-acquires-webkit-browser-maker-torch-mobile-shuts-down-wm-version/)
- **[SEARCH ONLY]** Last Iris release: 1.1.9, 6 Jul 2009 — [Wikipedia mirror](http://overpedia.math.unipd.it/articles/Iris_Browser)
- **[PRIMARY]** 257 of the commits that mention "wince" between June 2009 and December 2013 are authored by Patrick Gansterer, far more than anyone else (his earliest patches, from Dec 2009, were landed by others) — counted from the [WebKit repository](https://github.com/WebKit/WebKit)
- **[PRIMARY]** 26 Sep 2013, r156443: code for older CE versions is dropped because "old versions do not support C+11, which is required in the meantime" — [commit dcb7a75f](https://github.com/WebKit/WebKit/commit/dcb7a75ff2ac81b882ec3de46494964a81ab95b4)
- **[PRIMARY]** 20 Nov 2013: last feature commit made for the port (spin control), by a Fujitsu engineer — [commit 14eb4a06](https://github.com/WebKit/WebKit/commit/14eb4a0616242d7007263ab1895fecb7534c6e4a)
- **[PRIMARY]** 7 Jan 2014, r161423: the WinCE buildbot is removed from build.webkit.org (bug 126517) — [commit 68ec827d](https://github.com/WebKit/WebKit/commit/68ec827dc8a5f48768296297552f61e61781d528)
- **[SEARCH ONLY]** Aug 2014: removal proposed on webkit-dev with no objection; a reviewer comments being disappointed that nobody thinks WinCE is worth maintaining — [bug 136951](https://bugs.webkit.org/show_bug.cgi?id=136951)
- **[PRIMARY]** 25 Sep 2014, **r173949** (154914@main): "Remove WinCE port from trunk", by Csaba Osztrogonác, reviewed by Alex Christensen. The **last revision with the port is r173948** — [commit e6d26822](https://github.com/WebKit/WebKit/commit/e6d26822c318d1ca51f9d7d9b620ee937ea6a39a), [last tree with the port](https://github.com/WebKit/WebKit/tree/c14ea5fc7d937d7fe375044dc57277b9d739146b)
- **[PRIMARY]** 22 Dec 2026: WebKit deletes a last leftover file used only by the CE port, `FrameGdiWin.cpp` — [commit 1c7b4a25](https://github.com/WebKit/WebKit/commit/1c7b4a25cd511092cbd15c9f5731c43755d67bae)

How it was built
- **[SEARCH ONLY]** The wiki recipe used CMake, Visual Studio 2005 and the STANDARDSDK_500 (ARMV4I) SDK — [trac wiki WinCE](https://trac.webkit.org/wiki/WinCE)
- **[SEARCH ONLY]** Oct 2013 mailing-list replies say newer sources need C++11, so only CE 8 (WEC2013) tools can build them — [webkit-help](https://lists.webkit.org/pipermail/webkit-help/2013-October/003620.html)
- **[PRIMARY]** Graphics were plain GDI and networking was WinINet, so HTTPS depended on the OS TLS stack. The build also needed an external third-party directory (libjpeg, libpng, libxml2, libxslt, sqlite, zlib, `ce-compat`) that was not in the WebKit tree — [OptionsWinCE.cmake](https://github.com/WebKit/WebKit/blob/c14ea5fc7d937d7fe375044dc57277b9d739146b/Source/cmake/OptionsWinCE.cmake), [PlatformWinCE.cmake](https://github.com/WebKit/WebKit/blob/c14ea5fc7d937d7fe375044dc57277b9d739146b/Source/WebCore/PlatformWinCE.cmake)

JavaScriptCore JIT on CE ARM
- **[PRIMARY]** Jan-Mar 2010: Gansterer adapts the JIT stubs for Microsoft's ARM assembler and implements `JIT_OPTIMIZE_NATIVE_CALL` for WinCE — [commit d8bcd509](https://github.com/WebKit/WebKit/commit/d8bcd50971ff9a62a4f217be9d53ec04eb15d5f3), [commit b0c2d450](https://github.com/WebKit/WebKit/commit/b0c2d45079)
- **[PRIMARY]** 8 Aug 2010: "[Qt] Enable JIT on WinCE" — [commit 2493211f](https://github.com/WebKit/WebKit/commit/2493211f46d43264f45d5aa34d0bf4081dd52c43)
- **[PRIMARY]** 23 Sep 2010: the default in `Platform.h` goes back to off, "JIT should be disabled on Windows CE. Broken in r64176" — [commit 31776662](https://github.com/WebKit/WebKit/commit/317766627fdea28a32513aae9acd59c2eb103e99)
- **[PRIMARY]** 27 Sep 2012, r129732: "[WINCE] Enable JIT by default". It deletes the line that forced `ENABLE_JIT OFF`, so the generic CMake default (ON) applies — [commit 267a5495](https://github.com/WebKit/WebKit/commit/267a54957a561f6c7d67059df621e3b66fa04ba0)
- **[PRIMARY]** The optimizing DFG JIT was excluded for the Microsoft compiler two days earlier ("Do not enable DFG JIT for COMPILER(MSVC)") — [commit 18e02a6f](https://github.com/WebKit/WebKit/commit/18e02a6f65)
- **[PRIMARY]** JIT fixes for Microsoft ARM continue until 3 Nov 2013 — [commit 2859a2d8](https://github.com/WebKit/WebKit/commit/2859a2d8362212456ccc24f293c86d7a620a3e70)
- **[PRIMARY]** The JIT calls `CacheRangeFlush`, declared by hand because it comes from a private Platform Builder header — [ExecutableAllocator.h](https://github.com/WebKit/WebKit/blob/c14ea5fc7d937d7fe375044dc57277b9d739146b/Source/JavaScriptCore/jit/ExecutableAllocator.h)

### Inferences
- The baseline JIT was a maintained, default configuration on CE ARM from September 2012 to about November 2013. The history shows intent and upkeep, not benchmark results.
- r173948 should not be recommended as a build base. No CE-specific maintenance is visible after Nov 2013 and there was no buildbot after Jan 2014. A base from about Feb-Sep 2013 is safer: before r156443 (26 Sep 2013) for CE 5/6/WEC7 compilers.

### Gaps
- The text of the August 2014 webkit-dev thread could not be opened ([address cited in the bug](https://lists.webkit.org/pipermail/webkit-dev/2014-August/026829.html)).
- No benchmark of JavaScriptCore with JIT on a CE device was found.
- Whether Iris shipped with the JIT active on Windows Mobile is not documented; the feature list only names SquirrelFish Extreme.

## QtWebKit and Qt WebEngine on Windows CE

### Takeaway
Qt 5.6 LTS is the last line with maintained CE support (CE 6, WEC7, and WEC2013 thanks to KDAB). Its QtWebKit is 538.1 with the JIT off by default on CE. The community revival (5.212) starts from a WebKit from which the CE code had already been deleted, and Qt WebEngine shows no trace of CE at all.

### Cited Findings
- **[PRIMARY]** Qt 5.6.3 docs list "Windows Embedded Compact 6 and 7", supported on ARM and x86, "Compiles on SH4 and MIPS" — [qtdoc v5.6.3 installation.qdoc](https://github.com/qt/qtdoc/blob/v5.6.3/doc/src/getting-started/installation.qdoc)
- **[PRIMARY]** qtbase 5.6.x ships CE build specs for CE 6, WEC7, and `wince80colibri-armv7-msvc2012` (WEC2013 on Toradex Colibri) — [qtbase v5.6.3 mkspecs](https://github.com/qt/qtbase/tree/v5.6.3/mkspecs)
- **[SEARCH ONLY]** KDAB: WEC2013 is fully supported by Qt 5.6, with the same modules as WEC6/7; Qt Multimedia was listed as unsupported on WEC — [KDAB Qt 5.6 post](https://www.kdab.com/qt-5-6-support-windows-embedded-compact-2013/), [KDAB state of WEC](https://www.kdab.com/current-state-windows-embedded-compactwec-platform-support-qt/), [Toradex news](https://www.toradex.com/news/qt-5-6-on-toradex-colibri-modules-wec2013)
- **[PRIMARY]** Removal: March 2016 commits by The Qt Company delete CE from qmake, QtCore, QtGui, QtNetwork. One message says "The platform has been removed in Qt 5.7" — [commit 52623d6d](https://github.com/qt/qtbase/commit/52623d6d9d4a6d768476328d28ef4aa252f92acc), [commit 7fc2864d](https://github.com/qt/qtbase/commit/7fc2864dc5391096a19c2d5f80695129c24cc303)
- **[PRIMARY] CONFLICT:** those commits first appear in tag v5.8.0. Tags v5.7.0 and v5.7.1 still contain the CE build specs and `qfunctions_wince.cpp`; KDAB also wrote that 5.7 would support WEC2013 only — [v5.7.1 mkspecs](https://github.com/qt/qtbase/tree/v5.7.1/mkspecs), [v5.8.0 mkspecs](https://github.com/qt/qtbase/tree/v5.8.0/mkspecs)
- **[PRIMARY]** Last CE commit in the 5.6 line: KDAB, 21 Mar 2017 — [commit 7aebc2d0](https://github.com/qt/qtbase/commit/7aebc2d0faa95b5e711c955613b745114a9f7a99)
- **[PRIMARY]** QtWebKit branch 5.6 reports 538.1 and still has CE conditionals in its build files. WebGL and 3D are disabled on CE because "ANGLE won't compile" — [features.prf](https://github.com/qt/qtwebkit/blob/5.6/Tools/qmake/mkspecs/features/features.prf)
- **[PRIMARY]** QtWebKit 5.6 and Qt 4.8 both exclude CE from the default JIT rule (`&& !OS(WINCE)`) — [Platform.h, QtWebKit 5.6](https://github.com/qt/qtwebkit/blob/5.6/Source/WTF/wtf/Platform.h), [Platform.h, Qt 4.8](https://github.com/qt/qt/blob/4.8/src/3rdparty/webkit/Source/JavaScriptCore/wtf/Platform.h)
- **[PRIMARY]** Qt 4.8 (WebKit 534.34; branch head July 2015) has the widest CE coverage: build specs for CE 5 (ARM, MIPS, SH4, x86), CE 6, WEC7 and Windows Mobile 5, 6, 6.5 — [Qt 4.8 mkspecs](https://github.com/qt/qt/tree/4.8/mkspecs)
- **[SEARCH ONLY] [FORUM CLAIM]** Users report trouble building Qt 4.8.0/4.8.1 for CE; one failing configuration already had WebKit turned off — [Qt forum](https://forum.qt.io/topic/15449/qt-4-8-1-on-windows-ce)
- **[PRIMARY]** Community revival: branch `qtwebkit-5.212` has the upstream CE removal commit in its history, and its CMake files, `Platform.h` and README contain no CE reference. A 25 Jan 2016 commit also removes CE code from the Qt layer — [commit 528027bd](https://github.com/qtwebkit/qtwebkit/commit/528027bd41d3f9b487af204d58ea6f17a8287aeb)
- **[PRIMARY]** The project wiki lists Linux, Windows 7 SP1 and higher, macOS and FreeBSD; no CE — [qtwebkit wiki](https://github.com/qtwebkit/qtwebkit/wiki)
- **[SEARCH ONLY]** 5.212 is based on WebKitGTK 2.12; last release alpha4 (tagged 5 Mar 2020 in Qt's repository, packaged by distributions later) — [QtWebKit blog](http://qtwebkit.blogspot.com/2016/08/qtwebkit-im-back.html), [Repology](https://repology.org/project/qt5-webkit/versions)
- **[PRIMARY]** Qt WebEngine: no commit message in the repository mentions Windows CE, WEC7, WEC2013 or Embedded Compact — [qtwebengine](https://github.com/qt/qtwebengine)
- **[SEARCH ONLY] [FORUM CLAIM]** Qt 5.4 build check: WebEngine builds only for Linux, Windows (MSVC 2013), OS X or Qt for Device Creation — [Qt forum](https://forum.qt.io/topic/49708/cannot-build-qt-5-4-for-windows-embedded-compact-7)

### Inferences
- QtWebKit 5.212 almost certainly never built for CE: the code was gone before the revival began and nobody re-added it.
- Of all the open options, QtWebKit from Qt 5.6 on WEC2013 has the newest engine (538.1) combined with a maintained CE platform layer. It would still be ES5-class with no JIT unless someone re-enables it.

### Gaps
- No primary statement that QtWebKit itself (as opposed to Qt) was shipped or tested on WEC2013. The CE conditionals prove intent only.

## Commercial browsers

### Takeaway
Zetakey, Zebra and Wavelink/Ivanti are the vendors with evidence of CE activity after 2015. The last dated CE builds are from 2018. I found no product with a dated CE release after that, and no vendor that publishes its WebKit version.

### Cited Findings

Zetakey (Hong Kong)
- **[PRIMARY]** Public repository `zetakey/webkit-wec2013`: four commits, 11-12 May 2015, LGPL-2.1. The README says it "takes the inactive Windows CE Port of WebKit" and repackages it for WEC2013 with Visual Studio 11 and Thumb-2 — [repository](https://github.com/zetakey/webkit-wec2013)
- **[PRIMARY, own analysis]** Comparing its `RenderStyle.h` and `Platform.h` against trunk dates the snapshot to about r143561-r143898 (21-25 Feb 2013), when trunk was 537.32. Differences are 2 to 3 lines — [Zetakey sources](https://github.com/zetakey/webkit-wec2013/tree/master/source), [trunk r143829](https://github.com/WebKit/WebKit/commit/36d23cf06ba17af2dfce15619dc785196e0727cf)
- **[PRIMARY]** `JITStubs.cpp` adds a complete Thumb-2 trampoline set for the Microsoft assembler, marked "Zetakey !!!", so JIT on WEC2013 was a goal — [JITStubs.cpp](https://github.com/zetakey/webkit-wec2013/blob/master/source/JITStubs.cpp)
- **[SEARCH ONLY] [VENDOR CLAIM]** Runs on CE 5/6, WEC7, WEC2013, Windows Mobile and WEH; "latest version includes TLS1.2, OpenGLES, Websocket, C++14 compliance". No date given for that version — [Zetakey browser page](https://www.zetakey.com/browser.php), [Windows page](https://www.zetakey.com/browser-win.php), [WEC2013 page](https://www.zetakey.com/browser-wec2013.php)
- **[SEARCH ONLY]** Builds are dated 2015-2018; the newest is 18 Jul 2018 for CE 2013 x86; an ARMv6 build for WEC7 is dated 7 Sep 2017 — [Zetakey downloads](https://www.zetakey.com/download.php), [HPC:Factor 20180718](https://www.hpcfactor.com/scl/1133/Zetakey_Solutions_Limited/Zetakey_HTML5_Browser/version_20180718), [HPC:Factor 20170907](https://www.hpcfactor.com/scl/1131/Zetakey_Solutions_Limited/Zetakey_HTML5_Browser/version_20170907?page=download)
- **[SEARCH ONLY]** Toradex lists it as the HTML5 browser for WEC7 — [Toradex Zetakey page](https://developer.toradex.com/knowledge-base/zetakey-web-browser), [Toradex feature set](https://www.toradex.com/windows-ce-feature-set)

Zebra / Symbol Enterprise Browser
- **[SEARCH ONLY]** Windows devices could choose Internet Explorer or WebKit: MC9200 and MC32N0 (CE 7), Workabout Pro 4, Omnii XT15 and VH10 (CE 6), WEH 6.5 units — [EB 1.6 guide](https://techdocs.zebra.com/enterprise-browser/1-6/guide/about/), [EB 1.8 guide](https://techdocs.zebra.com/enterprise-browser/1-8/guide/about/)
- **[SEARCH ONLY]** Version 2.0 for Windows: WebKit packages 2.0.1.0, December 2018. Release notes warn that CSS gradients and complex shadows cause visual and speed problems on the CE/WEHH WebKit — [EB 2.0 Windows release notes](https://www.zebra.com/content/dam/support-dam/en/documentation/unrestricted/release-notes/Enterprise_Browser_2.0_Windows_Release_Notes.pdf)
- **[SEARCH ONLY]** TLS 1.2 is supported on all CE/WM devices when the WebKit engine is used — [Zebra TLS page](https://techdocs.zebra.com/enterprise-browser/2-0/guide/compliance/)
- **[SEARCH ONLY]** Zebra's support for the Windows MC9200 ends on 30 December 2026 — [Zebra MC9200](https://www.zebra.com/us/en/support-downloads/mobile-computers/handheld/mc9200.html)

Ekioh (UK)
- **[SEARCH ONLY] [VENDOR CLAIM]** The WebKit-based "Embedded Browser" lists Android, BSD, Linux, Windows CE and Windows Mobile; 24 MB footprint including the graphics library; hardware-accelerated ports only for Linux and Android — [Ekioh embedded browser](https://www.ekioh.com/embedded-browser/), [Ekioh products](https://www.ekioh.com/products/)
- **[SEARCH ONLY]** Jan 2020 interview: co-founder Piers Wombwell says that for the non-TV market "we have replaced Internet Explorer Mobile on a line of Windows CE devices". Devices and customer are not named, and the results do not make clear whether he means **Flow** (Ekioh's own clean-room engine) or the WebKit product — [QuirksBlog](https://www.quirksmode.org/blog/archives/2020/01/new_browser_on.html)
- **[SEARCH ONLY]** Flow's own page lists Linux, Android, Raspberry Pi and Windows, not Windows CE — [Flow browser](https://www.ekioh.com/flow-browser/)

Others
- **Bsquare** **[SEARCH ONLY]**: HTML5 rendering engine for ARM on CE 6.0 and WEC7; the Toradex page is no longer maintained. A forum post says it supports accelerated compositing, WebGL and audio/video — [Toradex Bsquare page](https://developer.toradex.com/knowledge-base/bsquare-web-browser), [MSDN forum](https://social.msdn.microsoft.com/Forums/de-DE/77ad9844-bac4-4ed6-ad4e-afddcc079431/browsers-that-support-html5-in-windows-ce-60)
- **ACCESS NetFront Browser NX** **[SEARCH ONLY]**: WebKit-based, announced 7 Jun 2011 with Linux, Android, Unix and Windows CE as supported systems — [ACCESS press release](https://www.access-company.com/en/news_event/archives/2011/20110607_nfbnx/), [Japanese Wikipedia](https://ja.wikipedia.org/wiki/NetFront_Browser_NX)
- **Opera Devices** **[SEARCH ONLY]**: at CES in January 2010 Opera announced the Opera Devices 10.15 SDK for Linux and Windows CE, plus "Opera Devices 10 for WinCE" (beta), Presto engine — [Opera press release](https://press.opera.com/2010/01/06/opera-to-bring-more-web-services-to-connected-devices/), [Telecompaper](https://www.telecompaper.com/news/opera-releases-two-new-sdks-browser-for-wince-at-ces--711575)
- **Opera Mobile** **[SEARCH ONLY]**: 10 final on 16 Mar 2010 for Windows Mobile 5+; described as the last version for Windows Mobile — [GSMArena](https://m.gsmarena.com/final_versions_of_both_opera_mini_5_and_opera_mobile_10_released-news-1515.php), [Wikipedia](https://en.wikipedia.org/wiki/Opera_Mobile)
- **Wavelink / Ivanti VelocityCE** **[SEARCH ONLY] [VENDOR CLAIM]**: industrial client for Windows Mobile/CE; one reseller says it uses WebKit; another says development and licence sales ended 31 Dec 2022 — [Peak Technologies](https://www.peaktech.com/blog/6-reasons-your-its-mobile-deployment-needs-a-better-web-browser/), [Mobility Solutions](https://www.mobilitysolutions.cz/eng/products/wavelink-software/terminal-emulation/wavelink-velocity)
- **Honeywell Enterprise Browser** **[SEARCH ONLY]**: runs on IE or an "HTML5 browser engine"; its CE 6.0 configuration uses IE6 — [user guide](https://automation.honeywell.com/content/dam/honeywell-edam/sps/ppr/en-us/public/products/mobile-computers/common/documents2/sps-ppr-ebrowse-w-en-ug.pdf)
- **Espial** **[SEARCH ONLY]**: WebKit TV browser on set-top boxes and Intel "CE" media processors, where CE means consumer electronics. No link to Windows CE found — [Canadian Reviewer](https://www.canadianreviewer.com/cr/2010/11/3/espial-tv-browser-set-top-box-another-way-to-watch-the-web-o.html)

### Inferences
- Zetakey's public snapshot matches WebKit 537.32, but the 2018 binaries may use something newer. "C++14 compliance" could suggest a later WebKit; that is speculation without a user-agent string or revision.
- The Ekioh statement most likely refers to the WebKit-based product, since that is the one advertised for Windows CE. If it did refer to Flow, it would be the most modern engine ever run on CE. Worth one e-mail to the vendor.

### Gaps
- Obigo and Esmertec on CE: nothing found. UC Browser for Windows Mobile: only a garbled, unreliable document; no trustworthy version or date.
- No price, licence terms or current sales confirmation for Zetakey, Ekioh or Bsquare on CE in 2026. Vendor sites could not be opened.

## Gecko: Minimo, Firefox for Windows CE, Fennec

### Takeaway
Mozilla had two serious CE efforts in 2009-2010: desktop Firefox 3.6 for CE 6 (Tegra hardware) and Fennec for Windows Mobile 6. Both included the TraceMonkey JIT on ARM. They ended in March 2010 when Microsoft closed Windows Phone 7 to native applications, and the code was deleted in April-June 2011.

### Cited Findings
- **Minimo** **[SEARCH ONLY]**: first public CE build Feb 2005 (Pocket PC 2003 SDK); final 0.2 at the end of March 2007 (sources give 27 or 31 March), requiring Windows Mobile 5; project declared unsupported 27 Nov 2007 — [Wikipedia](https://en.wikipedia.org/wiki/Minimo), [German mirror](https://www.wikiwand.com/de/Mozilla_Minimo), [LinuxInsider](https://www.linuxinsider.com/story/56650.html)
- **Fennec** **[SEARCH ONLY]**: alpha 1 on 15 May 2009, tested on the HTC Touch Pro, with TraceMonkey; alpha 2 in late June 2009; alpha 3 followed in 2009 and is the last alpha found — [alpha 1 notes](https://website-archive.mozilla.org/www.mozilla.org/fennec_releasenotes/projects/fennec/1.0a1-wm/releasenotes/), [alpha 2 notes](https://website-archive.mozilla.org/www.mozilla.org/fennec_releasenotes/projects/fennec/1.0a2-wm/releasenotes/), [alpha 3 notes](https://website-archive.mozilla.org/www.mozilla.org/fennec_releasenotes/projects/fennec/1.0a3-wm/releasenotes/)
- **Firefox 3.6 for CE** **[SEARCH ONLY]**: localized CE nightlies in January 2010; 3.6rc1 build notes include a WinCE build; the final 3.6 notes say no WinCE done. An ARM package of 3.6b4 for CE 6.0+ is archived at HPC:Factor — [Zambrano blog](https://armenzg.blogspot.com/2010/01/localized-windows-ce-builds-for-firefox.html), [3.6 build notes](https://wiki.mozilla.org/Releases/Firefox_3.6/BuildNotes), [3.6rc1 build notes](https://wiki.mozilla.org/Releases/Firefox_3.6rc1/BuildNotes), [HPC:Factor 3.6b4](https://www.hpcfactor.com/scl/1862/Mozilla/Firefox/version_3.6b4?page=download)
- **[PRIMARY]** JIT on CE ARM was real: fixes for nanojit code allocation "WINCE only" and for illegal-instruction probing on "arm,wince" (Aug-Sep 2009) — [commit e730b814](https://github.com/mozilla/gecko-dev/commit/e730b814a26fb04d953b0e4d31de2dbc818cd940), [commit a2beb406](https://github.com/mozilla/gecko-dev/commit/a2beb406bfb2e5b17b49d42edc89f6299b8c673f)
- **[PRIMARY]** WebGL through EGL was enabled on Maemo and WinCE, 6 Dec 2009 — [commit 7e80dba7](https://github.com/mozilla/gecko-dev/commit/7e80dba7f5f945f6bde3e42d99d009c27b4df44f)
- **Cancelled** **[SEARCH ONLY]**: 22 Mar 2010, Stuart Parmenter: Microsoft closed Windows Phone 7 to native development, so work for Windows Mobile stops; coverage says the browser was close to done on Windows CE 6 — [Parmenter's post](https://pavlovdotnet.wordpress.com/2010/03/22/stopping-development-for-windows-mobile/), [BetaNews](https://betanews.com/2010/03/23/without-native-apps-for-windows-phone-7-mozilla-cancels-fennec-for-wm6-also/)
- **[PRIMARY]** Code removal, April-June 2011, by Ed Morley and others; last SpiderMonkey remnants 26 Sep 2012 — [commit 6c5524ea](https://github.com/mozilla/gecko-dev/commit/6c5524ea80d4a2f0018d2c141a6847aad605858d), [commit 8c8368ef](https://github.com/mozilla/gecko-dev/commit/8c8368ef8b3de8049265cc6eba3c7ada68a528d3)

### Inferences
- The last Gecko trees with CE code are from about April 2011 (Firefox 5-6 era), but active CE development stopped a year earlier, so a usable base is Gecko 1.9.2 (Firefox 3.6).

### Gaps
- None of the release notes found names the exact Gecko version of the Fennec alphas for Windows Mobile.

## Microsoft: Internet Explorer Embedded / IE Mobile

### Takeaway
WEC7 and WEC2013 both ship an IE7-generation Trident with the IE8 script engine brought back. It is out of support since October 2023. TLS 1.2 came through 2018 updates; CE 6 never received it.

### Cited Findings
- **WEC2013** **[SEARCH ONLY]**: Microsoft's lifecycle table lists Internet Explorer 7 as its browser; IE7 is described as a component of WEC7 and WEC2013, with an end date of 10-11 Oct 2023 — [Lifecycle FAQ](https://learn.microsoft.com/en-us/lifecycle/faq/internet-explorer-microsoft-edge), [IE7 lifecycle](https://learn.microsoft.com/en-us/lifecycle/products/internet-explorer-7)
- **WEC7** **[SEARCH ONLY]**: based on IE7 with speed work from IE8, and the IE8 JScript engine back-ported; optional Flash 10.1; Microsoft's Compact 7 scripting page points to the JScript 5.8 documentation — [e-con Systems](https://www.e-consystems.com/Articles/Windows-CE/WindowsCE6vs7.asp), [e-con PDF](https://www.e-consystems.com/Windows-CE-6-vs-7-Article.pdf), [Microsoft script support page](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ee497786(v=winembedded.70))
- **Windows Mobile 6.5** **[SEARCH ONLY]**: IE Mobile 6 uses the desktop IE6 Trident. Conflict on script: Microsoft's document says JScript 5.7 from IE7; 2009 press coverage says IE8 — [Microsoft WM6.5 PDF](https://download.microsoft.com/download/E/B/0/EB0212B9-D40D-4A82-88C1-36A99891367C/WhatsNewInWM65.pdf), [Network World](https://www.networkworld.com/article/760675/microsoft-s-internet-explorer-mobile-6-a-browser-to-love.html)
- **TLS on WEC7** **[SEARCH ONLY]**: an update adds TLS 1.1/1.2 (a localized page links it to the March 2018 monthly update). On by default for clients using browser settings — [Microsoft support](https://support.microsoft.com/en-gb/topic/update-to-add-support-for-tls-1-1-and-tls-1-2-in-windows-embedded-compact-7-608b4129-2081-ddde-d078-a94665853b9b)
- **TLS on WEC2013** **[SEARCH ONLY]**: TLS 1.2 arrives in the October 2018 update — [Microsoft support](https://support.microsoft.com/en-us/topic/tls-1-1-and-1-2-support-on-windows-embedded-compact-2013-1e3de10f-8a92-b6f7-6c4c-aab0cadcbe75), [GuruCE](http://guruce.com/blogpost/tls-12-support-and-fix-for-rtos-bug-released-for-wec2013)
- **TLS on CE 6** **[SEARCH ONLY] [FORUM CLAIM]**: Toradex support states the TLS 1.2 extension was never offered for CE 6 — [Toradex community](https://toradex.com/community/questions/37731/wec-70-on-colibri-vf61-with-tls-12-support.html)
- **[PRIMARY]** Third-party TLS fixes appeared in November 2026: `CeHttps` (TLS 1.3 and 1.2 through wolfSSL for WM5-6.5 and CE 5/6, tested only on a Zebra MC55A) and `CeTls` (replacement for the system SChannel; its history mentions TLS 1.3 from version 1.2.0) — [CeHttps](https://github.com/oseart55/CeHttps), [CeTls](https://github.com/oseart55/CeTls)

### Inferences
- JScript 5.8 is ES3 with a few additions, so IE on WEC7/WEC2013 fails on ES5-only code as well as on ES2015+.
- A working `CeTls` could restore HTTPS access for old engines that use WinINet (IE, upstream WebKit port). It would not improve their HTML, CSS or JavaScript.

### Gaps
- No Microsoft page found that states the exact MSHTML build of WEC7/WEC2013, nor any Acid score measured on those systems.
- The `CeTls` repository description (as shown by search) says TLS 1.3 is not there yet, while its commit log mentions it. I did not test it.

## Small engines on Windows CE

### Takeaway
This is where the activity is. Four independent projects published CE browsers or browser runtimes between May and December 2026; one of them uses a new Clang/LLVM toolchain for CE. They fix the TLS problem more than the web-standards problem.

### Cited Findings
- **Positron** (`lyk82468246/Positron`) **[PRIMARY]**
  - Started 28 May 2026; 1,292 commits; latest on 30 Dec 2026; rolling nightly CAB installer — [repository](https://github.com/lyk82468246/Positron)
  - NetSurf 3.11 for HTML/CSS/DOM, Duktape 2.7.0 for JavaScript, Mbed TLS 2.16.12, FFmpeg 3.4.14, SQLite. MIT for its own code, GPLv2 obligations in binaries with NetSurf — [THIRD_PARTY.md](https://github.com/lyk82468246/Positron/blob/main/THIRD_PARTY.md)
  - One ARMV4I binary for CE 5.0, WM 5.0 and WM 6/6.5, built with Visual Studio 2008. README says porting Chromium, Blink or Gecko there is not realistic — [README](https://github.com/lyk82468246/Positron/blob/main/README.md)
  - Documented as supported: bounded CSS grid (added 24 Dec 2026), flex, `var()`, `calc/min/max/clamp`, `@layer` unwrapping, `:is()/:where()`, `color-mix()` — [KNOWN_LIMITATIONS.md](https://github.com/lyk82468246/Positron/blob/main/.agents/KNOWN_LIMITATIONS.md)
  - Documented as missing: TLS 1.3, ES modules, dynamic import, WebAssembly, workers, canvas, WebSocket, HTTP/2, MutationObserver, container queries, CSS nesting, `grid-template-areas`, sticky positioning, general transforms. Browser JavaScript is off by default and "experimental" — [KNOWN_LIMITATIONS.md](https://github.com/lyk82468246/Positron/blob/main/.agents/KNOWN_LIMITATIONS.md), [CAPABILITIES.md](https://github.com/lyk82468246/Positron/blob/main/docs/CAPABILITIES.md)
  - Duktape is ES5/5.1 compliant with partial ES2015/ES2016 — [Duktape README](https://raw.githubusercontent.com/svaarala/duktape/master/README.md)
- **netsurf-ce** (`Gadgetoid/netsurf-ce`) **[PRIMARY]**: NetSurf for CE 6.0 on the Sharp Brain, HTTPS over BearSSL; tag v0.1.0; commits 29 Oct to 22 Nov 2026. Not supported: JavaScript, SVG, TLS 1.3 — [repository](https://github.com/Gadgetoid/netsurf-ce)
- **grimace** **[PRIMARY]**: CMake + Clang/LLD toolchain for CE 1.0 to 6.0 on ARM, MIPS, SH3 and x86, with a C++ standard library in its LLVM builds; started Oct-Nov 2026. "CE 7.0 and later aren't targets" — [grimace](https://github.com/grimace-sdk/grimace), [llvm-builds](https://github.com/grimace-sdk/llvm-builds)
- **pElinks** (`roge-rm/pElinks`) **[PRIMARY]**: ELinks renderer for CE 2.0 (SH-3), CE 2.11/3.0 (StrongARM) and Windows Mobile 2003-6.5; HTTP, HTTPS, Gopher, Gemini; v0.9 on 15 Dec and v0.13.0 on 23 Dec 2026; tested only in an emulator — [repository](https://github.com/roge-rm/pElinks)
- **Hawk** (`stingraze/Hawk`) **[PRIMARY]**: sample browser with Mbed TLS, working on a Sigmarion 3 (CE .NET 4.1) with a TLS 1.3 screenshot; 37 commits, 9-23 Dec 2026; engine features not documented; the author says it was built with AI assistance — [repository](https://github.com/stingraze/Hawk)
- **Lynx-CE and tinybrowser**, same author **[PRIMARY]**: text-only and alpha-quality; Lynx-CE commits from Dec 2024 to Aug 2026 — [Lynx-CE](https://github.com/stingraze/Lynx-CE), [tinybrowser](https://github.com/stingraze/tinybrowser)
- **cehta** (`datadiode/cehta`) **[PRIMARY]**: not an engine; an HTML-application host over the system IE; Nov 2022 — [repository](https://github.com/datadiode/cehta)

### Inferences
- The grimace toolchain removes the main historic blocker (no modern C++ compiler for CE 5/6). That makes a port of a small modern JavaScript engine plausible on CE 6 and earlier. Nobody was found doing it, and WEC7/WEC2013 are outside its targets.

### Gaps
- Dillo, w3m, Links and Konqueror-embedded on CE: searches found no port. That is absence of evidence, not proof.
- None of the 2026 projects was tested by me; claims come from their own documentation.

## Chromium, Blink, V8, CEF, Servo or Android WebView on Windows CE

### Takeaway
No port was found, not even a failed one. The clearest primary statement is a Blink commit of April 2013 that deletes the CE conditionals "as blink and chromium does not support WinCe".

### Cited Findings
- **[PRIMARY]** 20 Apr 2013, weeks after the fork from WebKit: "Remove OS(WINCE) as blink and chromium does not support WinCe." — [Chromium commit 628ba5a9](https://github.com/chromium/chromium/commit/628ba5a99a1a3b7257a90ecb5ab59d0a0d615ed3)
- **[PRIMARY]** Chromium history (1,908,916 commits): no commit message describes porting the browser to CE, and none mentions "WEC7", "WEC2013" or "Windows Embedded Compact". Most CE mentions are WebKit commits inherited through Blink — [chromium](https://github.com/chromium/chromium)
- **[PRIMARY]** One nuance: between Oct and Dec 2008 the Chromium tree had build scripts for **Google Gears** on WinCE, including an installer. Gears was a browser plug-in, not the Chromium browser or V8 port — [commit 25ab0c6f](https://github.com/chromium/chromium/commit/25ab0c6f745), [commit b9e30c21](https://github.com/chromium/chromium/commit/b9e30c21c4f)
- **[PRIMARY]** Servo history (60,206 commits): no message mentions WinCE, Windows CE, Windows Mobile or Embedded Compact — [servo](https://github.com/servo/servo)
- **[PRIMARY]** V8 history (108,667 commits): zero messages mention WinCE, Windows CE or Windows Mobile — [v8](https://github.com/v8/v8)
- **[SEARCH ONLY]** Two extended web searches for Chromium, CEF or V8 on Windows CE returned nothing relevant — [CEF, Wikipedia](https://en.wikipedia.org/wiki/Chromium_Embedded_Framework)
- **[SEARCH ONLY]** A search for WebKit, QtWebKit, Servo, QuickJS or Ladybird ports to CE in 2025-2026 returned only Positron and similar small projects — [Positron](https://github.com/lyk82468246/Positron)

### Inferences
- A native Chromium-class engine on CE should be treated as non-existent, not as "hard to find".

### Gaps
- Private OEM ports would not show in these searches.
- CEF and Android WebView were covered by web search only, not by a repository history check.
