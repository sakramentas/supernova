# Techniques for a current web engine on Windows Embedded Compact 7 (ARMv7), and the OS limits that decide

State: 2026-12-30. **Evidence labels** used on every line:
- **[READ]** read in source code, local documentation, or the project's own page. Pages fetched from the web were summarised by a small model, so re-check exact wording before quoting.
- **[MEASURED]** measured by this researcher on the official Cobalt 27 ARM softfp release file, by static inspection only. Nothing was executed.
- **[SEARCH]** seen only in a search result summary; the page itself was not opened.
- **[INFERENCE]** own conclusion. **[BACKGROUND]** general knowledge of the researcher, no source opened.

Local paths: `SN` = `/home/user/supernova`, `CO` = `/home/user/youtube/cobalt`, `VE` = `/home/user/hamed7ir/venetium`.

## 1. Which technique fits best? (overall answer)

### Takeaway
The best-supported route to a *current* engine is to load Google's prebuilt Cobalt 27 core (Blink/V8 M138, ARM32 softfp) with an own ELF loader, and to write its platform functions on top of Windows CE. A PS Vita project does exactly this on a non-Linux Cortex-A9 device with far less RAM. Nobody was found who has done it on Windows CE. The biggest open technical question is whether the CE 7 kernel saves NEON registers d16-d31 per thread, because the official binary uses them heavily.

### Cited Findings
- **Precedent: Cobaltium (PS Vita).** [READ] Uses Google's prebuilt `libcobalt.so` (Cobalt 27, Starboard 18, ARM *hard-float*) without recompiling Chromium. Its own loader reserves 64 MiB, applies about 139,000 relocations and resolves 271 imports (246 unique symbols) to its own libc, pthread, socket, EGL/GLES and Starboard code. — [Cobaltium README](https://github.com/WolffsRoom/Cobaltium)
- [READ] Same project, memory: about 365 MB of user RAM in extended mode. Budget: library image 64 MiB, page arena ~206 MiB, graphics 16 MiB + 64 MiB video RAM, thread stacks ~22 MiB. Stacks capped at 512-768 KiB, "about 33 threads". — [Cobaltium README](https://github.com/WolffsRoom/Cobaltium)
- [READ] Same project, JIT and drawing: interpreter plus baseline JIT only (Maglev and TurboFan off). V8's Linux cache-flush system call had to be patched in the binary. Page raster runs on the CPU, because GPU raster reached 2-3 fps. WebGL is off. — [Cobaltium README](https://github.com/WolffsRoom/Cobaltium)
- [READ] Same project, how far proven: v0.18 is an alpha. Start-up works on retail hardware; the 365 MB figures were measured in an emulator; video is still being validated on the console. Pages take several seconds, heavy sites over a minute. Captchas may not complete. — [Release v0.18](https://github.com/WolffsRoom/Cobaltium/releases/tag/v0.18)
- **Precedent: venetium.** [READ] Chromium 150 *recompiled* for 32-bit ARM Windows (RT 8.1 and Windows 10 build 15035). It runs on Surface RT (Tegra 3) and Surface 2 (Tegra 4) with sandbox, JIT and hardware H.264. — `VE/README.md`, `VE/RECIPE.md`; [GitHub](https://github.com/hamed7ir/venetium)
- [READ] Its cost: patches numbered 0001-0076 (five numbers dropped), plus a repaired LLVM and rustc because the stock ones miscompile 32-bit ARM Windows code. One arm32 release build takes about 21 hours at `-j8` on the author's build server. — `VE/RECIPE.md`
- **Local browser (the "ship in a bottle" technique).** [READ] A static Linux ARM program (musl) is joined into the CE `.exe`; `svc 0` is replaced by a C function. Only one thread per program, no files, sockets, signals, shared libraries or real `mprotect`. — `SN/docs/architecture/linux-on-ce.md`
- **Native CE toolchains now exist.** [READ] `clang-retro/wince-sdk` merged libc++ with C++26 for Windows CE on 2026-12-21. Tests pass under its emulator `cerun`; no real device is mentioned. — [PR #4](https://github.com/clang-retro/wince-sdk/pull/4)
- [READ] `wince-toolchain`: clang/LLD 23.1.7, libc++ and Rust `std` for CE, but ARMv5TE and soft-float; execution on a real device is stated as unconfirmed. — [GitHub](https://github.com/samusun343-ai/wince-toolchain)

### Inferences
Techniques compared (all [INFERENCE], built on the findings above and below):

| Technique | For | Against | Closest proof |
|---|---|---|---|
| A. Load the prebuilt Cobalt 27 softfp binary, write the POSIX + Starboard layer on CE | Current engine with JIT; no Chromium build; softfp matches the unit; fixed, countable interface | Needs real threads, files, sockets, epoll, `mprotect` and GLES on CE; d16-d31 question; browser UI (address bar, tabs) must be added | Cobaltium on PS Vita (hard-float, alpha) |
| B. Rebuild Cobalt or `content_shell` from source for CE | Can avoid d16-d31 where the code allows; can drop features | Full Chromium build plus toolchain work; no CE target exists | venetium on NT-based Windows |
| C. Continue with small libraries (local browser) | Already runs in a car; ~6 MB package; low memory | Never becomes a full engine: no iframe, WebGL, MSE, CSS animation | The project itself |
| D. WPE WebKit 2.52.6 with JIT | Last WebKit with ARMv7 JIT | Branch ended and lacks later security fixes; multi-process; GLib and GStreamer needed | iPad 4 on Linux only |
| E. WPE WebKit 2.54+ | Maintained | On ARMv7 only the slow CLoop interpreter | Same |

- A is the only route where a *current* engine, a JIT, softfp and a single process already exist in one official binary.
- A and C can be combined: the host program, network permission, sound, tile handling and drawing of the local browser stay useful for A. Its system call layer is too small for Cobalt and would need real multi-threading.
- Suggested order of proof before any large investment: (1) run the existing NEON register check in the car; (2) load and relocate `libcobalt.so`; (3) threads, TLS and locks; (4) V8 start with JIT; (5) first page.

### Gaps
- Nobody was found who has run Cobalt, Chromium or a current WebKit on Windows CE 7.
- Whether the unit's software accepts an app that needs several hundred MB is unknown. The manifest field `MemoryKB` is 20480, and the project does not know what the unit does with it (`SN/docs/architecture/head-unit.md`).

## 2. How modern is the local browser, and how far is it proven?

### Takeaway
It opens many sites built with modern frameworks and has unusually good CSS translation for its size, but it is not a complete engine. By its own words it is experimental: proven in cars with IHU 3.2 only, and the two latest versions ran in the simulator only.

### Cited Findings
**Engine**
- [READ] QuickJS-ng (JavaScript), linkedom 0.18.15 (DOM), litehtml (layout), plutovg (painting), BearSSL (TLS), FFmpeg 7.1.1 (media). — `SN/README.md`, `SN/tools/build/fetch-deps.sh`, `SN/src/runtime/package.json`
- [READ] ES level: the project's documents name no edition. QuickJS-ng itself "aims to support the latest ECMAScript specification". No JIT. — [quickjs-ng README](https://github.com/quickjs-ng/quickjs)
- [READ] Limits: 32 MiB for page scripts, 256 MB for the engine, 24 MB for decoded images; package ~6 MB, 14 MB unpacked. — `SN/docs/architecture/overview.md`, `head-unit.md`

**CSS**
- [READ] Works: flexbox, grid, custom properties, `calc()`/`clamp()`, nesting, `@layer`, `@supports`, `oklch()`, `color-mix()`, 2D `transform`, `:has()`. — `SN/docs/architecture/css-support.md`
- [READ] Missing: `transition`, `animation`/`@keyframes`, `filter`, `backdrop-filter`, `clip-path`, `mask`, `@font-face`, italics, `letter-spacing`, relative colours. `@container` asks the window, not the container. No kerning, joined scripts or right-to-left text. — `SN/docs/architecture/css-support.md`, `rendering.md`
- [READ] **Conflict in its documents:** `css-support.md` says `position: sticky` does not work; `rendering.md` and the changelog for 0.7.2 describe support for sticky controls. The newer text is probably right ([INFERENCE]).

**Web APIs**
- [READ] Not there: `iframe` (so no captchas or embedded players), WebGL, `WebSocket`, `MediaSource`, file upload, tabs, downloads, service workers, module workers. — `SN/docs/user-guide.md`, `SN/docs/roadmap.md`, `rendering.md`
- [READ] `WebAssembly`, `indexedDB` and `attachShadow` do not occur in `SN/src/runtime` (text search), so they appear to be missing too.
- [READ] Canvas 2D works in part; two classic workers with 6 MiB each, which take turns with the page. — `SN/docs/architecture/rendering.md`

**Network and media**
- [READ] TLS 1.2 only, own certificate list from Mozilla, HTTP/1.1, one connection and one request at a time, only https on port 443. — `SN/docs/architecture/networking.md`, `SN/src/host/http/response.c`
- [READ] Video: H.264, VP8, VP9 up to 1280×736 in software; HLS; no DRM, DASH, H.265 or AV1; YouTube does not play. — `SN/docs/architecture/media.md`

**How far proven, in the project's words**
- [READ] README table: opening sites and site apps proven in "a car with IHU 3.2 (version 0.4.0)"; React sites, sign-in, video and new design "the simulator … not yet in a car"; IHU 3.0 simulator only; IHU 3.1 not tried. — `SN/README.md`
- [READ] Changelog is newer: 0.6.0, 0.7.0 and the 0.7.2 preview also ran in a car with IHU 3.2. 0.7.0 still showed a black screen on a heavy page, and videos were not heard. **0.7.3 and 0.7.4 (current) are "simulator only".** — `SN/CHANGELOG.md`
- [READ] Marked "not yet in a car": catching an engine fault, the NEON check, the driving signal, permission for the car's sound. — `SN/docs/architecture/head-unit.md`
- [READ] A unit with IHU 3.2 reported 2076 MB RAM, 1415 MB free while the browser was open (car). — `SN/docs/architecture/head-unit.md`

### Inferences
- [INFERENCE] Its lasting value for a bigger engine is the proof, from a car, that Linux/ARM machine code compiled as softfp runs inside a CE 7 process.
- [INFERENCE] The project rejected a port of WebKit or Cobalt as "tens of megabytes" and "years of patches" (`SN/docs/architecture/decisions.md`, no. 1). That judgement did not consider loading the prebuilt Cobalt binary.

### Gaps
- No speed measurements from a car were found in the documents, only simulator instruction counts.

## 3. Engine candidates compared

### Takeaway
Only Cobalt 27 officially ships a current engine as an ARMv7 softfp, single-process binary. WebKit removed its ARMv7 JIT in summer 2026. Servo, Ladybird and Ultralight document only 64-bit desktop targets or no 32-bit ARM at all.

### Cited Findings

| Candidate | ARMv7 32-bit today | softfp | Single process | Without JIT | Size / memory | Licence | Interface to write |
|---|---|---|---|---|---|---|---|
| **Cobalt 27** (Blink/V8 M138) | Yes, official [READ] | Yes, official build [READ, MEASURED] | Yes, default [READ] | V8 has the `--jitless` switch in the binary [MEASURED]; not tested | 68.2 MB library [MEASURED]; docs reserve 64 MB storage [READ] | Apache 2.0 headers in Cobalt files [READ]; Chromium parts BSD-style [BACKGROUND] | Starboard + POSIX, see below |
| **Full Chromium** (venetium 150) | Yes, community patches [READ] | No: Windows ARM32 is hard-float [READ] | Multi-process with sandbox [READ] | Not documented | Not stated; tested on 2 GB tablets [READ] | GPLv3 for the patches [READ] | Win32/NT API, Direct3D 9 |
| **WPE WebKit 2.52.6** | Yes, last with JIT [READ] | Not found | No, separate web process [READ] | Yes | ~260-272 MiB PSS in one test of 2.52.3 on a 975 MiB board, architecture not stated [SEARCH] | LGPL/BSD [BACKGROUND] | EGL, GLES 2, GStreamer [SEARCH]; GLib [BACKGROUND] |
| **WPE WebKit 2.54+** | Yes, CLoop only [READ] | Not found | No | It is the only mode | as above | as above | as above |
| **Servo** | README lists 64-bit targets and Android; its JS engine ships an ARMv7 *Android* build [READ] | Not found | Not found | Not found | Not found | MPL 2.0 [BACKGROUND] | Rust std, GL, threads |
| **Ladybird** | No 32-bit mention [READ] | No | No: "multi-process architecture" [READ] | Not found | Not found | BSD 2-clause [READ] | POSIX/Windows, C++23 (gcc-16, clang-22) |
| **NetSurf 3.13** | Portable C; RISC OS on ARM [SEARCH] | Likely [INFERENCE] | Yes [BACKGROUND] | Has no JIT (Duktape, ES5.1) [SEARCH] | 4.0 MB installed on RISC OS [SEARCH] | GPLv2 [SEARCH] | Small: framebuffer front end "simplest" [READ] |
| **litehtml + JS engine** | Yes, proven in a car (local browser) [READ] | Yes [READ] | Yes | Yes | ~14 MB unpacked [READ] | New BSD + Apache 2.0 parser [READ] | Drawing, network, DOM and web APIs all by oneself |
| **Sciter.JS** | Yes, Linux arm32 for Raspberry Pi [READ] | Not found | Yes, a library [SEARCH] | QuickJS inside, no JIT | 4-8 MB [SEARCH] | Proprietary, free and paid [SEARCH] | Closed source; GTK or lite build |
| **Ultralight** | No: Linux x64/arm64 only [SEARCH] | No | Library | Not found | 9-17 MB [SEARCH] | Proprietary [SEARCH] | Not possible without ARMv7 binary or bought source |

**Cobalt 27 details**
- [READ] Version 27 moved to a Chromium-based Blink engine (M138); `chrome/VERSION` says 138.0.7204.311. — `CO/cobalt/CHANGELOG.md`; [GitHub](https://github.com/youtube/cobalt/blob/main/cobalt/CHANGELOG.md)
- [READ] Default switches on Starboard platforms: `--single-process`, `--no-zygote`, `--no-sandbox`, low-end device mode, ANGLE on `gles-egl`, no concurrent marking. — `CO/cobalt/app/cobalt_switch_defaults_starboard.cc`
- [READ] Build comments: partners need to support only up to GLES 2.0; Vulkan, SwiftShader, FFmpeg, dav1d and libvpx are off, so the platform must decode video itself. — `CO/cobalt/build/configs/linux_common.gn`, `common.gn`
- [READ] Evergreen lists armv7 32-bit as supported, **V8 as the only JavaScript engine**, and requires `mmap` with `PROT_WRITE`/`PROT_EXEC`. `kSbCanMapExecutableMemory` must be true; the loader checks it. — `CO/starboard/doc/evergreen/cobalt_evergreen_overview.md`, `CO/starboard/elf_loader/elf_loader_impl.cc`
- [READ] ABI file for softfp: ARM v7a, EABI, `floating_point_abi: softfp`, `floating_point_fpu: vfpv3`. — `CO/starboard/sabi/arm/softfp/sabi-v18.json`
- [READ] Thread limit constant in the reference ports: `kSbMaxThreads = 90`. — `CO/starboard/stub/configuration_constants.cc`
- [SEARCH] No official minimum RAM for Cobalt 27 was found. A 27.lts change sets GPU memory to at least 64 MB and at most 1/8 of RAM on 32-bit devices. — [PR #14382](https://github.com/youtube/cobalt/pull/14382)
- [SEARCH] One measurement of Cobalt 27.lts.13 with a software renderer: 244 MB PSS idle on the home screen. Architecture not shown in the summary. — [Qiita](https://qiita.com/rairaii/items/731e585d2e851c0589da)

**The platform interface of Cobalt, counted**
- [READ] `exported_symbols.cc` on main registers **302** names, not 303: 104 Starboard functions, 10 Starboard constants and 188 POSIX/libc functions. The 303rd hit of a simple text search is the macro parameter `s`. — `CO/starboard/elf_loader/exported_symbols.cc`
- [READ] The changelog counts the Starboard API differently: reduced "from 273 to 117 functions". — `CO/cobalt/CHANGELOG.md`
- [MEASURED] The official release 27.lts.30 (`arm-softfp … release.crx`, SHA-256 `d2416281…dda1af`) imports only **248** names: 91 Starboard and 157 others. Four of these are weak and not in the map, so about 244 have to be answered. — [Release 27.lts.30](https://github.com/youtube/cobalt/releases/tag/27.lts.30)
- [MEASURED] Among them: `epoll_*`, `eventfd`, `pipe2`, `mmap`, `mprotect`, `madvise`, `pthread_*` including read-write locks and `pthread_getattr_np`, `sigaction`, `inotify_*`, `recvmmsg`, `getifaddrs`.

**The official binary, measured**
- [MEASURED] `libcobalt.so` 68,196,564 bytes; needs 65.7 MiB of contiguous address space, of which 56.4 MiB code and 1.7 MiB writable; 144,362 relocations plus 630 function slots; one library, no other shared library needed.
- [MEASURED] No thread-local segment in the file, and no direct read of the thread register found in the Thumb code. Thread data goes through `pthread_getspecific`. V8's embedded builtins were not checked separately.
- [MEASURED] softfp confirmed in machine code: in a 6 MB sample, 15 functions return a `double` in r0/r1 and none in d0. The ELF header flag says "hard-float", which contradicts this, so a loader should ignore that flag.
- [MEASURED] Built for ARMv7 with **NEON**. In the first 8 MB of code, over 84,000 decoded lines use d16-d31 (linear decoding, so approximate).

**WebKit**
- [READ] Upstream commit `857bd4334690` "Remove ARMv7 JIT support (ARMv7 is CLoop-only now…)", in the range 25 July to 2 August 2026, together with removal of 32-bit JSValues and 32-bit libpas. — [Bun PR #36794](https://github.com/oven-sh/bun/pull/36794)
- [READ] WebKit main today: JIT is switched off for every CPU without 64-bit addresses; WebAssembly is off on `CPU(ARM)`. — [PlatformEnable.h](https://raw.githubusercontent.com/WebKit/WebKit/main/Source/WTF/wtf/PlatformEnable.h)
- [READ] 2.52.6 is the last 2.52 release. Three security advisories followed (29 Sep, 18 Nov, 18 Dec 2026) that it does not include. — [OrchardLinux issue #130](https://github.com/OrchardLinux/packages/issues/130)
- [READ] **Minor conflict:** an Igalia engineer wrote in August that 2.54 "still has jit support for ARMv7 but seems a bit broken"; Igalia's year-end report and the measurement below say 2.54 is CLoop only. — [meta-webkit PR #602](https://github.com/Igalia/meta-webkit/pull/602); [Igalia report, SEARCH](https://mariospr.org/2026/11/25/igalia-and-webkit-status-update-and-plans-2026/)

**Others**
- [READ] Servo: "currently developed on 64-bit macOS, 64-bit Linux, 64-bit Windows, 64-bit OpenHarmony, and Android". — [README](https://github.com/servo/servo). JS engine assets include `libmozjs-armv7-linux-androideabi`. — [mozjs releases](https://github.com/servo/mozjs/releases)
- [READ] Ladybird: "alpha software, so some websites won't work, and it will crash sometimes". — [README](https://github.com/LadybirdBrowser/ladybird)
- [READ] litehtml: "Using it as a full-featured browser engine is not recommended." — [README](https://github.com/litehtml/litehtml)
- [READ] Sciter.JS platforms: Linux i64 and arm32 (Raspberry Pi). — [README](https://gitlab.com/sciter-engine/sciter-js-sdk)
- [SEARCH] NetSurf 3.13 released 28 Dec 2026. — [netsurf-browser.org](https://www.netsurf-browser.org/)

### Inferences
- [INFERENCE] The unit expects softfp: the local project found that the unit's OpenGL library takes floats in other registers than its own hard-float host code (`SN/docs/architecture/head-unit.md`). Cobalt's softfp build matches; venetium's hard-float ABI does not.
- [INFERENCE] venetium cannot simply be started on CE 7. It relies on NT-family DLLs and sandbox features; even Windows RT 8.0 needed replacement code (`VE/patches/0064-windows-rt-8.patch`). It is useful as a list of ARM pitfalls, for example the alignment crash fixed in its patch 0048.
- [INFERENCE] Cobalt is an engine for one TV app. Address bar, tabs, keyboard, downloads and file choice are not part of it. Cobaltium shows that such an interface can be added outside the engine.

### Gaps
- Not found: softfp statements for WPE, Servo and Sciter; official RAM minimum for any candidate; installed size of venetium; Servo's behaviour without JIT.

## 4. JavaScript engines on ARMv7: V8, QuickJS-ng, JavaScriptCore

### Takeaway
In December 2026 V8 is the only one of the three with a maintained JIT for 32-bit ARM. Without JIT, V8 is roughly twice as fast as QuickJS-ng but many times larger. No published test compares all three on ARMv7.

### Cited Findings
**Support status**
- [READ] V8 main still builds its Maglev JIT by default for `arm`, and a comment says "we always require v7+ and neon". JIT-less mode is available at run time. — [V8 BUILD.gn](https://raw.githubusercontent.com/v8/v8/main/BUILD.gn)
- [READ] V8's documentation lists ARM as supported, without separating 32 and 64 bit. — [V8 ports](https://github.com/v8/v8.dev/blob/main/src/docs/ports.md)
- [READ] Warning sign: Electron 44 and later is published only for 64-bit; Linux armv7l support ends with v43 in January 2027. No reason is given. — [Electron breaking changes](https://github.com/electron/electron/blob/main/docs/breaking-changes.md)
- [READ] JavaScriptCore: ARMv7 JIT removed, see section 3.
- [READ] QuickJS-ng has no JIT and runs on ARMv7 in the local browser. — `SN/README.md`

**Numbers**

| Test | Result | Machine | Source |
|---|---|---|---|
| WebKit integer loop, 5 million steps | 0.045 s with JIT (2.52.6), 0.385 s with CLoop (2.54.5): **8.56×** | iPad 4, ARMv7, 1.39 GHz | [READ] [OrchardLinux #130](https://github.com/OrchardLinux/packages/issues/130) |
| Speedometer, venetium, all JIT tiers | about 1.20 → 1.79 with PGO + ThinLTO (benchmark version not stated) | Surface 2, Tegra 4 | [READ] `VE/pgo/README.md` |
| Speedometer 3.1, Thumb-2 build | 1.18 | Surface RT, Tegra 3 | [READ] [v8-thumb2-rt](https://github.com/hamed7ir/v8-thumb2-rt) |
| V8-v7 suite: Node 24 `--jitless` / QuickJS-ng 0.17 | 2,360 / 1,144; peak memory 464 / 155 MiB | x86-64, CPU not named | [READ] [quickjs-turbo](https://github.com/wangcch/quickjs-turbo) |
| Mixed suite, V8 / JSC / QuickJS-ng 0.19 (V8 and JSC with JIT, presumably) | 49,751 / 53,999 / 1,428 | macOS arm64 | [READ] [js-engine-benchmark](https://github.com/ahaoboy/js-engine-benchmark) |
| V8 7.4 without JIT | Speedometer 2.0 about 40% slower, Web Tooling Benchmark 80% slower | x64 desktop, 2019 era | [SEARCH] [v8.dev/blog/jitless](https://v8.dev/blog/jitless) |

- [READ] Size of the stand-alone programs on macOS arm64: V8 27.8 MB, JSC 79.2 MB, QuickJS-ng 1.2 MB. — [js-engine-benchmark](https://github.com/ahaoboy/js-engine-benchmark)

### Inferences
- [INFERENCE] The iPad 4 loop is one small test that favours a JIT. Real pages gain less.
- [INFERENCE] With executable memory available on the unit (section 5), there is no reason to give up V8's JIT. Starting with the baseline JIT only, as Cobaltium does, saves memory and lowers risk.

### Gaps
- No ARMv7 figures for QuickJS-ng against V8 `--jitless` or JSC CLoop were found.

## 5. Limits of Windows Embedded Compact 7

### Takeaway
Address space, RAM, executable memory and several cores do not rule out a Cobalt-class engine. The two hard points are the unproven saving of NEON registers d16-d31 and the missing POSIX-style services (asynchronous I/O, epoll, signals, lazy stacks), which must be built by hand.

### Cited Findings

| Topic | What is known | Evidence |
|---|---|---|
| **Process address space** | 2 GB per process, upper 2 GB for the kernel (documented for CE 6; CE 7 described as continuing it) | [SEARCH] [Microsoft, CE 6.0](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ee483001(v=winembedded.60)); [Advantech/Microsoft paper on Compact 7](https://www2.advantech.com/embcore/promotions/Whitepaper/Windows_Embedded_Compact7.pdf) |
| **Division of the 2 GB** | 512 MB shared region for user DLLs and a 255 MB system heap (CE 6 book). Shared heap at 0x70000000-0x7FFFFFFF (Compact 2013 page) | [SEARCH] [CE 6.0 Fundamentals](https://www.esys.ir/Files/Ref_Books/WindowsEmbedded/WinCE6/esys.ir_winCE6%20Fundamentals.pdf); [VirtualAlloc, Compact 2013](https://learn.microsoft.com/ru-ru/previous-versions/windows/embedded/ee488564(v=winembedded.80)) |
| **Trap in `VirtualAlloc`** | Before Compact 2013, reserving 2 MB or more with `PAGE_NOACCESS` automatically went to the *shared* memory region | [SEARCH] same Compact 2013 page |
| **Maximum RAM** | 3 GB (CE 6 R3: 512 MB); support is optional for the device maker | [SEARCH] [e-con Systems](https://www.e-consystems.com/Articles/Windows-CE/WindowsCE6vs7.asp) |
| **RAM on the unit** | 2076 MB, 1415 MB free | [READ] car, `SN/docs/architecture/head-unit.md` |
| **Threads** | Limited by virtual memory: with 1 MB stacks at most 32 threads in CE 3.0's 32 MB space. Up to 64K kernel handles in CE 6 | [SEARCH] [CreateThread, CE 3.0](https://learn.microsoft.com/en-us/previous-versions/ms939170(v=msdn.10)); [MSDN Magazine, CE 6](https://learn.microsoft.com/en-us/archive/msdn-magazine/2006/december/mobilize-explore-the-new-features-in-windows-embedded-ce-6-0) |
| **Stack** | Grows page by page and only in order; Linux code that skips a page crashes, so stacks must be touched first | [READ] `SN/docs/architecture/linux-on-ce.md` |
| **Scheduling** | Strict priorities: a busy thread stops all less important ones | [READ] `SN/docs/architecture/head-unit.md` |
| **Executable memory** | `VirtualAlloc(PAGE_EXECUTE_READWRITE)` works for an ordinary app; new code runs; W→X flip works; write protection is enforced | [READ] **car, IHU 3.2, 2026-12-30**, probe by a third project: [PSXensus](https://github.com/pengee/PSXensus) |
| **Cache flush** | Code re-ran correctly after `FlushInstructionCache` in the same car test. `CacheRangeFlush` and `CacheSync` are exported by CE 6's `coredll` | [READ] PSXensus; [coredll6.def](https://github.com/MaxKellermann/mingwrt/blob/master/coredll6.def) |
| **File I/O** | `ReadFile`: `lpOverlapped` unsupported, "Windows CE does not support asynchronous read operations on files" (CE 5.0 text) | [SEARCH] [ReadFile, CE 5.0](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms891445(v=msdn.10)) |
| **Socket I/O** | Overlapped sockets exist, but overlapped and normal calls cannot be mixed on a socket, and a completion routine costs a thread (CE 5.0) | [SEARCH] [WSASendTo, CE 5.0](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms898767(v=msdn.10)) |
| **Completion ports** | `CreateIoCompletionPort`, fibers and `QueueUserAPC` are absent from CE 6's `coredll` list | [READ] [coredll6.def](https://github.com/MaxKellermann/mingwrt/blob/master/coredll6.def) |
| **Thread-local storage** | `TlsAlloc` with at least 64 slots per process (CE 3.0 text). The ARM thread register belongs to the OS | [SEARCH] [TlsAlloc, CE 3.0](https://learn.microsoft.com/en-us/previous-versions/ms913348(v=msdn.10)); [READ] `linux-on-ce.md` |
| **Several cores** | CE 7 is the first with SMP; an i.MX6 board package ran all four Cortex-A9 cores. The number of supported cores differs by source (8 or "up to 250") | [SEARCH] [Adeneo note at NXP](https://community.nxp.com/pwmxy87654/attachments/pwmxy87654/imx-processors@tkb/1722/1/Adeneo%20Embedded%20-%20Technical%20Note%20for%20WEC%20i.MX6%20BSP%20Hang%20Issue.pdf); [iWave test](https://community.nxp.com/t5/i-MX-Solutions-Knowledge-Base/iWave-Systems-Symmetric-Multi-Processing-SMP-support/ta-p/1126099) |
| **Cores on the unit** | IHU 3.2 has an R-Car H2 with four Cortex-A15 cores | [READ] PSXensus |

**NEON registers d16-d31, the critical point**
- [SEARCH] **CE 6.0 R2/R3 saves only D0-D15.** The device maker's hook covers only eight extra 32-bit registers, not enough for the rest. — [TI wiki](http://processors.wiki.ti.com/index.php/WinCE-TIBSP_Neon/VFP_Considerations)
- [SEARCH] For CE 7 no statement by Microsoft was found. A TI forum thread asks the question without a clear answer. — [TI E2E](https://e2e.ti.com/support/processors-group/processors/f/processors-forum/115877/vfp-in-windows-embedded-compact-7)
- [SEARCH] Hint in favour: CE 7's compiler has the option `/arch:VFPv3-D32`, and an Arm article used it on a Cortex-A8 under CE 7. — [Arm Community](https://developer.arm.com/community/arm-community-blogs/b/embedded-and-microcontrollers-blog/posts/utilizing-vector-floating-point-of-arm-processors-in-compact-framework)
- [READ] The local browser already contains a test for exactly this (four threads fill the upper registers and compare). Its result from a car is not known. — `SN/src/host/video/neon_check.c`, `SN/docs/architecture/head-unit.md`

### Inferences
- [INFERENCE] About 1 GB of the 2 GB should be left for the program's own code, heaps and stacks: 2 GB minus DLL region, mapped files and shared heap. This follows the CE 6 layout and was **not** confirmed for CE 7. Cobalt's 66 MiB image plus an arena of a few hundred MB would fit.
- [INFERENCE] If d16-d31 are not saved, the official Cobalt binary cannot run safely with several threads. Pinning all threads to one core does not help, because the loss happens at every thread switch. The way out would be a rebuild without the upper registers, and V8's stated NEON requirement makes that uncertain.
- [INFERENCE] V8 reserves address space first and commits it later, so the `PAGE_NOACCESS` trap matters: its reservations could land in the shared region. Cobaltium's design, one large block managed by an own page table, avoids this.
- [INFERENCE] `epoll`, `eventfd` and `pipe` can be imitated with `select` or socket events plus CE events, as Cobaltium does on the Vita. File access can stay blocking, on worker threads.
- [INFERENCE] The JIT needs one more change: V8 flushes the cache with a direct Linux system call (`svc 0`, `CO/v8/src/codegen/arm/cpu-arm.cc`). It must be patched to call `FlushInstructionCache`.

### Gaps
- `learn.microsoft.com` and `e2e.ti.com` could not be opened from here. Most Microsoft statements come from search summaries, often for CE 3.0, 5.0, 6.0 or Compact 2013 rather than CE 7. They need checking against the Compact 7 documentation.
- Not found for CE 7: exact address map, thread maximum, TLS slot count, documented core maximum.
- Whether the *unit's* CE 7 image has SMP switched on is not proven; the four cores are a property of the chip.
- The local project describes "one processor for everything" (`SN/docs/architecture/overview.md`), which does not settle it.

## 6. Has anybody else run Linux programs or a POSIX layer on Windows CE?

### Takeaway
POSIX *source* layers for Windows CE existed and carried real software, but most are long abandoned. No other project that runs Linux *binaries* inside a CE process was found. The local browser appears to be alone in this, as far as these searches reach.

### Cited Findings
- [READ] **CELIB / CELIB2**: ANSI C and POSIX functions for CE, needed because the system's own C runtime is "very poor, incomplete and underfunctional". CELIB2 aimed at a Python port and is "stopped and deprecated"; it points to a newlib-based GCC port. — [celib.sourceforge.net](https://celib.sourceforge.net/)
- [SEARCH] **PocketConsole**: a console driver that helps to port programs writing to standard output. **Portlib** adds NT-style console and C functions. — [urian.eu](http://www.urian.eu/developers/articles/console_internals.htm)
- [READ] **CeGCC**: GCC for CE. Listed as working: ScummVM, OpenSSL 0.9.8e (with patches), ACE/TAO, Flite. Programs that need MFC or ATL "will never work". — [software-that-works](https://cegcc.sourceforge.net/software-that-works.html)
- [READ] **New in December 2026**: clang and libc++ toolchains for CE, see section 1. These compile source code natively and do not run Linux binaries.
- [SEARCH] Running Linux ELF files on *desktop* Windows is common (WSL 1, Elfo, HelloElf and others). None targets CE. — [Elfo](https://github.com/erycson/Elfo), [HelloElf](https://github.com/trungnt2910/HelloElf)
- [READ] The opposite direction exists: `cerun` runs CE programs on Linux. — [wince-sdk PR #1](https://github.com/clang-retro/wince-sdk/pull/1)
- [READ] Same technique, other system: Cobaltium and its sister project YouTubeOnVita load the ARM Linux `libcobalt.so` on the PS Vita. — [Cobaltium](https://github.com/WolffsRoom/Cobaltium), [YouTubeOnVita](https://github.com/WolffsRoom/YouTubeOnVita)

### Inferences
- [INFERENCE] The hard part of technique A has been solved twice separately: Linux machine code inside a CE 7 process (local browser, in a car, one thread) and `libcobalt.so` on a non-Linux Cortex-A9 (Cobaltium, many threads). Nobody has joined the two.
- [INFERENCE] The old POSIX layers are no usable base for Cobalt. They date from the Pocket PC era, and nothing found shows `epoll`, modern pthreads or ARMv7 hard requirements covered.

### Gaps
- `wcecompat` and "Portable SDK": no usable source was reached (the guessed repository address returned 404).
- "Nobody else" rests on a handful of searches. Old forums and closed-source products may contain more.
