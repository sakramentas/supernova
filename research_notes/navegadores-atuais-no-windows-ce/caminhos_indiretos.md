# Indirect ways of getting today's web onto Windows CE (modern engine NOT running on the device)

Date of research: 2026-12-30.

**How to read the source tags**
- **[O]** = page or file opened and read directly (GitHub README, source file, release page, wiki page).
- **[S]** = known only from a search result summary; the page itself was not opened (hpcfactor.com is blocked from this machine, and other non-GitHub sites were not tried). Treat wording and dates of [S] items as less certain.
- "CE evidence" means somebody reported using it on a real Windows CE / Pocket PC / Handheld PC / CE head unit, not just that it should work.

## Comparison and verdicts: which indirect route counts as "an up-to-date browser on Windows CE"?

### Takeaway
None of these routes puts an up-to-date browser *on* Windows CE; the best ones put an up-to-date Chromium *next to* it and turn the CE device into a screen. The strongest live options in December 2026 are WRP (with real CE evidence) and the maintained Browservice fork (Chromium 158, but no confirmed CE client).

### Cited Findings

| Route | Real CE evidence | Login | Video | Scrolling | Typing | Needs | Alive Dec 2026? | Verdict |
|---|---|---|---|---|---|---|---|---|
| WRP (page as clickable image) | Yes: forum posts from Jornada 720 and MobilePro 800 (CE 2.0) [S] | Yes, with persistent profile | No (still images) ~ | Page Up/Down or one tall image | Form box, not live | Own PC/Raspberry Pi with Chrome | Yes, 4.16.0 on 25 Dec 2026 | Current web, reached from CE. Not a browser on CE |
| WRP in VNC mode | None found | As above | Possible in principle ~ | Live ~ | Live ~ | Same server + a CE VNC viewer | Yes | Promising, untested |
| Browservice (fork alex-286) | None confirmed; one CE thread is theoretical [S] | Yes; Google sign-in needs a workaround | Yes on ~1 GHz PCs; sound stays on server | Yes | Yes | Own Linux/Windows server; client browser with good JavaScript | Yes, fork 0.9.14.0 on 19 Dec 2026; the original is unmaintained | Same as WRP, if the CE browser's JavaScript copes |
| Opera Mini (vendor servers) | Yes: native WM build to 5.1; CE 4.2 and CE 6.0 R2 listed as compatible [S] | Limited ~ | No ~ | Yes ~ | Yes ~ | Opera's servers | Servers reported answering 2025-2026 (anecdotal) [S] | Closest to "a browser on CE", but an old client and simplified pages: not up to date |
| Skyfire, BOLT | Skyfire yes (WM 5/6) [S]; BOLT none found | - | Skyfire did Flash/YouTube | - | - | Vendor servers | Dead | No |
| VelocityCE (enterprise, server-side WebKit) | Yes, made for CE [S] | Business web apps | Not found | Yes ~ | Yes ~ | Company server + licence | Sales and development ended 31 Dec 2022 per a reseller [S] | No |
| RDP to a modern PC | RDP client is part of CE [S] | Yes (it is a full PC) ~ | Poor to fair ~ | Yes ~ | Yes ~ | Windows host, usually with weakened security | Protocol yes; CE client frozen | Works as a remote PC, not a browser on CE |
| TLS proxy (WebOne) | Pocket IE 4.01+ listed as supported client [O] | Simple sites only ~ | Converts YouTube for old PCs | Native | Native | Own server | Yes, 0.19.1 on 7 Dec 2026 | No: fixes HTTPS, not the old engine |
| FrogFind | Yes: CE share visible in site statistics [S] | No ~ | No ~ | Native ~ | Native ~ | Nothing | Yes | No: a reader for simple pages |
| Phone mirroring (Android Auto, CarPlay, own virtual display) | Yes, many CE head units [O] | Yes, on the phone ~ | Parked only, by unofficial apps | Yes, by touch | Yes ~ | Phone, sometimes a Raspberry Pi | Very active, Dec 2026 | A current browser is on the phone; CE is only the screen |
| Boot Linux from CE | Yes [O]/[S] | - | - | - | - | CF/SD card | Hobby projects active | CE is no longer running, so no |

Sources are in the sections below. A cell marked **~** is my inference from how the route works, not a documented result.

### Inferences
- If the reader accepts "the CE screen shows and controls a current Chromium", then WRP or Browservice on a home server is the honest recommendation. If the reader requires the engine to run on CE, no indirect route qualifies.
- Self-hosted routes (WRP, Browservice, RDP to an own PC) are better for privacy than vendor clouds, because the machine that sees passwords belongs to the user. The weak spot moves to the unencrypted link between CE and server.

### Gaps
- No source measured the same page on the same CE device across several routes. The table compares documented behaviour, not a benchmark.

## Server-side rendering to images or simplified pages: what was used on Windows CE, and with what results?

### Takeaway
WRP is the only actively maintained renderer with real reports from Windows CE handhelds: it works even in Pocket IE 3, but slowly and page by page. Browservice is richer and its fork carries Chromium 158, but it depends on JavaScript that many CE browsers lack, and no confirmed CE client was found. The commercial cloud browsers that did run on Windows Mobile are gone, except Opera Mini's servers.

### Cited Findings

**WRP (Web Rendering Proxy, tenox7)**
- Runs a modern Chrome/Chromium/Brave on a server and sends each page to the old browser as a GIF/PNG/JPG with a clickable image map, or as simplified HTML. The client needs only HTML forms and ISMAP — [WRP README](https://raw.githubusercontent.com/tenox7/wrp/master/README.md) [O]
- The README does not mention Windows CE, Pocket PC or Handheld PC — [WRP README](https://raw.githubusercontent.com/tenox7/wrp/master/README.md) [O]
- CE evidence: HPC:Factor members say WRP "doesn't require javascript and works even with PIE 3 (although slooooowly)" — [HPC:Factor, "Using Browservice and CE"](https://www.hpcfactor.com/forums/forums/thread-view.asp?tid=21216&start=1) [S]
- CE evidence: a member posted to the HPC:Factor forum from an NEC MobilePro 800 (Windows CE 2.0) through WRP on a Raspberry Pi; the login made on a Jornada 720 was still valid when he moved to the MobilePro — [HPC:Factor thread 20407](https://www.hpcfactor.com/forums/forums/thread-view.asp?tid=20407&start=1) [S]
- Speed: a Jornada 720 owner reported about 15 seconds for the large Wikipedia Main Page over slow wireless; another called it fairly good for static sites with few pictures — [HPC:Factor WRP thread](https://www.hpcfactor.com/forums/forums/thread-view.asp?tid=18729&start=1) [S; the search summary did not say exactly which of the HPC:Factor WRP pages held each remark]
- HPC:Factor carried a news item on WRP 4.9.5 as a tool for Windows CE and Pocket IE — [HPC:Factor news 905](https://www.hpcfactor.com/news/905/web-rendering-proxy-495) [S]
- Login: `-profile` keeps cookies between runs; log in once with a visible window, then run headless. The README says version 4.1 made Gmail login possible — [WRP README](https://raw.githubusercontent.com/tenox7/wrp/master/README.md) [O]
- Typing: text goes into a "K" box and is sent with Go. Scrolling: Up/Down buttons, an in-image scroll bar, or one tall image, which the README calls experimental and memory-hungry — [WRP README](https://raw.githubusercontent.com/tenox7/wrp/master/README.md) [O]
- Some sites block headless browsers; the README calls this "a cat and mouse game" — [WRP README](https://raw.githubusercontent.com/tenox7/wrp/master/README.md) [O]
- Alive: release 4.16.0 dated 25 December (asset timestamps 2026) — [WRP releases](https://github.com/tenox7/wrp/releases) [O]
- **New in 2026:** WRP has a VNC server mode (`-vnc :5901`), "a live interactive browser for any VNC viewer" — [WRP README](https://raw.githubusercontent.com/tenox7/wrp/master/README.md) [O]. The code accepts old RFB 3.3 viewers and falls back from Tight to Zlib, Hextile or Raw, although the file's header comment still says "Tight encoding only". Its VNC password check accepts any password, so the listening address is the only access control — [vnc.go](https://raw.githubusercontent.com/tenox7/wrp/master/vnc.go) [O]
- **New in 2026:** Archaic, a small native client for WRP with live typing, scrolling, dragging and live page updates. Its platform table has Windows NT 3.1 and newer (x86, MIPS, Alpha, PowerPC, ARM), but **no Windows CE build**, and CE is not on the roadmap — [Archaic README](https://raw.githubusercontent.com/tenox7/archaic/main/README.md) [O]. Release 0.15 is dated 25 December — [Archaic releases](https://github.com/tenox7/archaic/releases) [O]

**Browservice**
- Renders the browser window on the server and shows it through a JavaScript application in the client browser, with keyboard and mouse input — [Browservice README](https://raw.githubusercontent.com/ttalvitie/browservice/master/README.md) [O]
- The original project was declared unmaintained on 2026-09-11. The author warns that the last release (v0.9.12.2, 2026-02-09) ships a Chromium that will not be updated — [Browservice README](https://raw.githubusercontent.com/ttalvitie/browservice/master/README.md) [O]
- A maintained fork exists: alex-286/browservice 0.9.14.0 (2026-12-19) with Chromium 158.0.8127.108. It now sends only the changed parts of the view — [fork README](https://raw.githubusercontent.com/alex-286/browservice/master/README.md) [O]
- The table of confirmed clients covers Windows 3.11 to XP, OS/2, Debian 3.1 and PlayStation 3, with IE 4 or newer, Firefox, Netscape, Opera 10.63 and Chrome. **Windows CE is not in it** — [fork README](https://raw.githubusercontent.com/alex-286/browservice/master/README.md) [O]
- On CE, an HPC:Factor poster reasoned that the MobilePro 900c and a MobilePro 900 upgraded to CE 4.2 *should* work, while the Jornada 720 should not because of its weak scripting support. The question whether anyone had it running was left unanswered — [HPC:Factor thread 21216](https://www.hpcfactor.com/forums/forums/thread-view.asp?tid=21216&start=1) [S]
- Video: about 1 GHz PCs can pass 10 frames per second on a 100 Mbit/s network. H.264/AAC are missing from the prebuilt package, and sound plays on the server, not on the client — [fork README](https://raw.githubusercontent.com/alex-286/browservice/master/README.md) [O]
- As of 15 December 2026, YouTube often stops after jumping inside a video, in both the fork and the original — [fork README](https://raw.githubusercontent.com/alex-286/browservice/master/README.md) [O]
- Google sign-in needs a user-agent workaround that the README says may stop working at any time — [fork README](https://raw.githubusercontent.com/alex-286/browservice/master/README.md) [O]
- Privacy: the link between server and client is not encrypted; cookies are shared among all clients of one instance; use only on a trusted network — [fork README](https://raw.githubusercontent.com/alex-286/browservice/master/README.md) [O]

**Opera Mini (vendor servers)**
- A native Windows Mobile client (no Java needed) was released as Opera Mini 5 beta for Windows Mobile 5 and 6 — [Fusion Informatics](https://www.fusioninformatics.com/blog/opera-mini-native-version-for-windows-mobile-5-and-6-phones/) [S]. The last version listed for Windows Mobile 2003/5/6 is 5.1, from 2010 — [Wikipedia, Opera Mini](https://en.wikipedia.org/wiki/Opera_Mini) [S]
- HPC:Factor's compatibility list marks Opera Mini 5 as compatible with CE .NET 4.20 and CE 6.0 R2, from 17 user reports — [HPC:Factor SCL](https://www.hpcfactor.com/scl/709/Opera/Opera_Mini/version_5?page=compatibility) [S]
- The Java version 4.2 was reported to run "very well" on a MobilePro 900c through phoneME in 2009 — [HPC:Factor thread 14445](https://www.hpcfactor.com/forums/forums/thread-view.asp?tid=14445&start=1) [S; exact thread attribution comes from the search summary]
- Servers: users reported in 2025 and 2026 that the servers still answer very old clients. This is anecdotal; Opera has not confirmed it — [Hacker News 2025](https://news.ycombinator.com/item?id=44127027), [Hacker News, "Getting old Java phones online again"](https://news.ycombinator.com/item?id=50627726) [S]. A 2025 article warns the server side could be shut off at any time — [Spacebar](https://www.spacebar.news/the-flip-phone-web-browsing-with-the-original-opera-mini/) [S]
- Those reports are about Java and S60 phones, **not** about the Windows Mobile/CE client [S, same sources]

**Skyfire**
- Rendered pages on its servers and sent compressed output; version 1.5 supported Windows Mobile 5, 6 and 6.x — [WAP Review](http://wapreview.com/5847/) [S]. A 2008 review reported YouTube playing inside the browser — [CBS News](https://www.cbsnews.com/news/skyfire-browser-stomps-pocket-internet-explorer/) or [Auctioneer Tech](https://auctioneertech.com/2008/skyfire-browser-for-windows-mobile-and-symbian/) [S; the search summary did not say which]; a forum user called the video choppy but watchable — [XDA](https://xdaforums.com/t/windows-mobile-browser-that-supports-flash.632808/) [S]
- The browser was discontinued in 2014 — [Wikipedia, Skyfire](https://en.wikipedia.org/wiki/Skyfire_(company)) [S]

**Others**
- BOLT: the proxy server was shut down in December 2011 and the browser stopped working — [Wikipedia, Bolt](https://en.wikipedia.org/wiki/Bolt_(web_browser)) [S]. No CE evidence found.
- UC Browser: early versions existed for Windows Mobile, with server-side compression — [SiliconPin](https://siliconpin.com/topic/uc-browser) [S; weak secondary source]. No evidence that the old client still works.
- Puffin: alive. CloudMosa launched a new Puffin Secure Browser in November 2026 for Windows and macOS — [Business Wire](https://www.businesswire.com/news/home/20261106387605/en/CloudMosa-Launches-Latest-Puffin-Secure-Browser-Offering-an-Alternative-Architectural-Approach-to-Strengthening-Enterprise-Security-in-the-AI-Era) [S]. No Windows CE client found.
- FrogFind: strips pages for old browsers — [FrogFind](https://frogfind.com/) [S]. The statistics page of the German FrogFind site lists Windows CE (Pocket PC) at 0.8% in December 2026 and 1.5% in May 2026, so CE devices do reach it — [FrogFind.de statistics](http://frogfind.de/stats.php?lg=en-us) [S]
- Browsh: renders Firefox to text for a terminal, or over an HTTP service — [Browsh README](https://raw.githubusercontent.com/browsh-org/browsh/master/README.md) [O]. No CE evidence found.
- VelocityCE (Wavelink/Ivanti) is the enterprise version of the same idea: the server processes the page with WebKit and sends a lightweight result to the CE client — [VelocityCE User Guide 2015](https://download.wavelink.com/Files/VelocityCE-ug-24032015.pdf) [S]. Details in the enterprise section.

### Inferences
- WRP is the safer first try on a CE device, because it needs no JavaScript. Browservice is worth trying only with the most capable CE browser available (IE Mobile 6 class or Opera Mobile 10), since Opera 10.63 works on Windows 95/98.
- WRP's VNC mode combined with an old CE VNC viewer would give live typing and scrolling without any JavaScript on CE. The code is compatible on paper; nobody was found who tried it.
- Archaic uses plain Win32 GDI and Winsock on NT, including NT on ARM and MIPS, so a CE port looks feasible. It does not exist today.
- Any server that renders the page sees its decrypted content, passwords included. With Opera Mini that is a third party; with WRP or Browservice it is the user's own machine.

### Gaps
- No report found of the Opera Mini Windows Mobile/CE client being tested against the servers in 2025-2026.
- When Skyfire ended its Windows Mobile version (before the 2014 closure) could not be confirmed.
- TeaShark: no source found.
- No frame-rate or latency measurement for WRP or Browservice on a CE device beyond the forum remark of about 15 seconds.

## Remote desktop, VNC, thin clients and cloud browser isolation: practical from CE in 2026?

### Takeaway
Windows CE ships with an RDP client, and Windows Embedded Compact 7 is documented with TLS and Network Level Authentication (NLA). So a full modern browser on a remote PC is reachable on paper. No source was found that tests a CE client against Windows 11 or Server 2022/2025, and lowering the host's security is the likely price on older CE versions.

### Cited Findings
- Protocol level: the CE client derives from Microsoft's MSTSC. CE 5.0 supports RDP 5.2 and CE 6.0 R2 supports RDP 6.0 — [Microsoft Learn, Remote Desktop Protocol](https://learn.microsoft.com/en-us/previous-versions/aa917490(v=msdn.10)), [RDP Support in Windows Embedded CE](https://learn.microsoft.com/en-us/previous-versions/aa913400(v=msdn.10)) [S]
- Compact 7: Microsoft's component list for the base RDP client includes SSL/TLS, server authentication, NLA and 32-bit colour — [Microsoft, Compact 7 catalog items](https://msdn.microsoft.com/ru-ru/windows/desktop/ee483562) [S]
- Compact 7's RDP is described as version 7.1, with RemoteFX added by a separate update for thin clients — [Microsoft, RemoteFX display drivers paper](https://download.microsoft.com/download/2/4/A/24A36661-A629-4CE6-A615-6B2910A1367A/Designing%20and%20Implementing%20RemoteFX%20Display%20Drivers%20in%20Windows%20Embedded%20Compact%207.pdf), [RemoteFX update](https://legacyupdate.net/download-center/download/26501/windows-embedded-compact-7-rdp-remotefx-update) [S]
- Known fault: Compact 7 devices failed with error 0x80090304 against Windows Server 2008 with default security, until a May 2013 update — [Microsoft Support](https://support.microsoft.com/en-us/topic/fix-0x80090304-authentication-error-when-you-try-to-establish-an-rdp-session-on-a-windows-embedded-compact-7-based-device-4180452b-c38b-9987-4bd3-6d2cb565dc15) [S]
- A Microsoft update adds TLS 1.1 and 1.2 to Compact 7. The article describes browser settings and does not mention RDP or TLS 1.3 — [Microsoft Support](https://support.microsoft.com/en-gb/topic/update-to-add-support-for-tls-1-1-and-tls-1-2-in-windows-embedded-compact-7-608b4129-2081-ddde-d078-a94665853b9b) [S]
- RDP is not part of the standard Compact licences, according to Toradex, so not every CE device has it — [Toradex, RDP on Windows CE](https://developer.toradex.com/windows-ce/knowledge-base/remote-desktop-protocol-rdp-on-windows-ce/) [S]
- Honeywell documents how to run RDP on its CE devices — [Honeywell support](https://sps-support.honeywell.com/s/article/How-to-run-RDP-on-Windows-CE) [S]
- Clients that cannot do NLA need it switched off on the host; guides describe this as a weakening of security — [Windows Report](https://windowsreport.com/disable-nla/), [IT Bros](https://theitbros.com/remote-computer-requires-network-level-authentication-nla/) [S]
- VNC: HPC:Factor hosts and reviews VNC 3.3.7 for Windows CE 2.0 and up, aimed at users without an RDP client — [HPC:Factor VNC review](https://www.hpcfactor.com/reviews/software/realvnc/vnc-3-3-7/) [S]
- **Measured VNC speed on CE:** a hobby project wrote its own VNC client for a Windows CE 6.0 car radio (MIPS, 800x480). The radio's network stack limited it to about 2 MB/s, or about 2.6 full frames per second. The author blames the radio's 32 KB TCP window, not the server. The project is paused — [sonic-mylink-android-auto README](https://raw.githubusercontent.com/treypop/sonic-mylink-android-auto/main/README.md) [O]
- Citrix's Windows CE client: the last 12.x line ended on 12 November 2015 — [Citrix lifecycle](https://www.citrix.com/support/product-lifecycle/workspace-app.html?_ga=2.47948388.2145711330.1542527074-1886028237.1542527074) [S]

### Inferences
- With RDP, login, typing and scrolling are those of the remote PC, so any site works. Video is limited by the CE client's speed, and RemoteFX decoding exists only where the maker built it in.
- CE 5.0 and 6.0 clients predate or lack documented NLA, so a Windows 11 host would have to drop the NLA requirement. That is acceptable only on an isolated network or behind a VPN run by another device.
- An Android or Linux host running xrdp, or WRP's VNC mode, avoids weakening a Windows PC.
- Cloud browser isolation products normally deliver the remote browser into a modern HTML5 browser, so they do not help a CE device directly.

### Gaps
- No test found of a CE or Compact 7 RDP client against Windows 10, 11 or Server 2019/2022/2025. This is the biggest open question for this route.
- No source confirms whether current Windows still accepts the oldest RDP security layer by default.
- No cloud isolation vendor was found that mentions Windows CE.

## TLS-stripping or down-converting proxies (WebOne, Protoweb, stunnel, Crypto Ancienne) with IE Mobile or Opera on CE

### Takeaway
A proxy such as WebOne solves the "cannot open HTTPS" problem and is alive in December 2026, with Pocket IE listed as a supported client. It does not modernise the page engine, so script-heavy sites stay broken.

### Cited Findings
- WebOne 0.19.1 was released on 7 December 2026 — [WebOne releases](https://github.com/atauenis/webone/releases) [O]
- Its wiki lists "Microsoft Pocket Internet Explorer: 4.01 and up" and Opera 5.0 and up as supported clients, and recommends Opera 6 or newer because older ones have SSL problems — [WebOne wiki, HTTPS and SSL](https://github.com/atauenis/webone/wiki/HTTPS-and-SSL) [O]
- It works as a man in the middle: it decrypts HTTPS, can re-encrypt with old ciphers, and its own root certificate must be installed on the client. It can also convert images and swap heavy script files — [WebOne README](https://raw.githubusercontent.com/atauenis/webone/master/README.md), [wiki](https://github.com/atauenis/webone/wiki/HTTPS-and-SSL) [O]
- The author states it "is not intended for daily use", because removing encryption and using very old browsers may cause security problems — [WebOne README](https://raw.githubusercontent.com/atauenis/webone/master/README.md) [O]
- HPC:Factor has a thread on opening HTTPS sites in Pocket IE; one poster calls TLS on these small handhelds an impossible challenge — [HPC:Factor thread 20404](https://www.hpcfactor.com/forums/forums/thread-view.asp?tid=20404&start=1) [S]
- Crypto Ancienne (`carl`) offers an HTTP/HTTPS proxy mode for old browsers, but its README does not mention Windows CE — [cryanc README](https://raw.githubusercontent.com/classilla/cryanc/master/README.md) [O]
- Modern TLS on CE itself is possible: CeHttps gives native and .NET applications TLS 1.2/1.3 through wolfSSL. It was tested on one device, a Zebra MC55A (CE 5.2 based). It is a library, not a proxy, and the page does not mention IE Mobile — [CeHttps](https://github.com/oseart55/CeHttps) [O]

### Inferences
- A CeHttps-style library shows that TLS is no longer the hard limit on CE. The page engine is.
- A TLS proxy is a useful complement for reading simple sites in IE Mobile, or to feed a native CE browser that lacks TLS 1.3.

### Gaps
- No user report found of WebOne running with a real CE device; only the project's supported-client list.
- Protoweb and stunnel on Windows CE: no source found.

## Enterprise vendors: which engine did they ship on CE, when did it stop, and what did they advise?

### Takeaway
Vendors shipped Internet Explorer or a frozen WebKit on CE, never an up-to-date engine, and one (Wavelink/Ivanti) moved the rendering to a server. All those with a documented position ended up advising a move to Android or Linux.

### Cited Findings

**Zebra (Enterprise Browser, RhoElements)**
- On CE the product offered two engines, Internet Explorer and Zebra's WebKit; older models such as the MC3090 and MC9000 had Internet Explorer only — [Enterprise Browser 1.5](https://techdocs.zebra.com/enterprise-browser/1-5/guide/about/) [S]
- With the WebKit engine, all Zebra Windows Mobile/CE devices get TLS 1.2 — [Enterprise Browser 1.7 TLS page](https://techdocs.zebra.com/enterprise-browser/1-7/guide/compliance/) [S]
- Enterprise Browser 2.0 for Windows still listed CE 7.0 on MC32N0, VC70, MK3100/MK3190 and WT41N0, with both engines — [2.0 Windows release notes](https://www.zebra.com/content/dam/support-dam/en/documentation/unrestricted/release-notes/Enterprise_Browser_2.0_Windows_Release_Notes.pdf) [S; undated in the results, the search tool's page age points to about 2019]
- From version 1.8 the Android and Windows CE editions are separate downloads — [3.0 About page](https://techdocs.zebra.com/enterprise-browser/3-0/guide/about/) [S]. Release notes from 3.0 (July 2020) are titled "for Android devices", yet the documentation text keeps mentioning Windows Mobile/CE — [3.0 release notes](https://www.zebra.com/content/dam/support-dam/en/documentation/unrestricted/release-notes/ReleaseNotes_EnterpriseBrowser_v3.0.pdf), [3.3.0.5 notes](https://www.zebra.com/content/dam/support-dam/en/documentation/unrestricted/release-notes/ReleaseNotes_EnterpriseBrowser_v3.3.0.5.pdf) [S]
- Advice: a 2017 Zebra developer post treats WebKit on CE as a stepping stone, held back by old hardware and not comparable to an Android WebView, and explains how to migrate to Android — [Zebra developer blog](https://developer.zebra.com/community/home/blog/2017/06/27/migrating-from-wmce-to-android-with-enterprise-browser) [S]

**Ivanti Wavelink**
- VelocityCE rendered pages on a server with WebKit. The 2015 guide lists clients for Pocket PC 2003, Windows Mobile 5.0 and CE .NET 4.2/5.0 — [User Guide 2015](https://download.wavelink.com/Files/VelocityCE-ug-24032015.pdf) [S]. A partner explains that a CE5-class device loads web apps quickly because it needs no engine of its own — [Peak Technologies](https://www.peaktech.com/ie/blog/6-reasons-your-its-mobile-deployment-needs-a-better-web-browser/) [S]
- Development and licence sales ended on 31 December 2022, according to a reseller, not to Ivanti — [Mobility Solutions](https://www.mobilitysolutions.cz/eng/products/wavelink-software/terminal-emulation/wavelink-velocity) [S]. Ivanti's product page was still listing VelocityCE and Industrial Browser — [Ivanti Browser Solutions](https://www.ivanti.com/en-nz/products/browser-solutions) [S]
- Industrial Browser (the former Naurtech product): the engine is restricted to Internet Explorer, according to Zebra, a competitor — [Zebra developer blog](https://developer.zebra.com/community/home/blog/2017/06/27/migrating-from-wmce-to-android-with-enterprise-browser) [S]. A reseller lists it as end of life — [POSGuys](https://posguys.com/ExtendedCatalog/Wavelink-Avanti/Wavelink-Industrial-Browser/) [S]
- Advice: Ivanti presents Velocity on Android as the path for CE customers — [Ivanti blog](https://www.ivanti.com/blog/simplifying-benefiting-app-migration) [S]

**Honeywell**
- Enterprise Browser for Windows devices works with either Internet Explorer or an HTML5 engine; the engine's name was not given — [Honeywell user guide](https://automation.honeywell.com/content/dam/honeywell-edam/sps/ppr/en-us/public/products/mobile-computers/common/documents2/sps-ppr-ebrowse-w-en-ug.pdf) [S]
- Advice: move to Android, with a migration partner — [WebWire](https://www.webwire.com/ViewPressRel.asp?aId=246365) [S]

**HMI and embedded vendors**
- Siemens: the browser on CE-based Comfort Panels is roughly Internet Explorer 7/8 level — [Industrial Monitor Direct](https://industrialmonitordirect.com/de/blogs/knowledgebase/opening-html-files-on-siemens-comfort-panels-via-tia-v13-sp1) [S; third party]. The successor Unified Comfort Panels support HTML5 and use Chromium or Firefox, depending on the image version — [Siemens manual](https://support.industry.siemens.com/cs/attachments/109795870/HWUnifiedComfortPanelsenUS_en-US.pdf) [S]
- Exor: JMobile 4.5 no longer supports CE panels and tells users to stay on JMobile Studio 4.0 for them. The new HTML5 browser component (WebEngine) comes with 4.5, which needs Linux — [Exor, What's new](https://doc.exorint.net/jmobile/v4.05.01/en/Content/Manual/Whats%20new.htm?TocPath=User%27s+Manual%7CGetting+started%7C_____2) [S]
- Beckhoff: the TwinCAT 3 HMI *server* supports Windows CE, but the client must be an HTML5 browser — [Beckhoff TF2000](https://www.beckhoff.com/en-en/products/automation/twincat/tfxxxx-twincat-3-functions/tf2xxx-hmi/tf2000.html) [S]. A Beckhoff employee wrote that he was still looking for a usable HTML5 browser for CE — [LinkedIn article](https://www.linkedin.com/pulse/twincat-3-hmi-windows-ce-mattias-nilsson?articleId=6704464777521037312) [S]
- Toradex: its CE browser pages (Internet Explorer, Bsquare, Zetakey, Opera Mini, Minimo) are marked as no longer actively maintained, and point readers to Torizon OS, its Linux system — [Toradex web browser](https://developer.toradex.com/knowledge-base/web-browser), [Bsquare page](https://developer.toradex.com/knowledge-base/bsquare-web-browser) [S]
- Zetakey still advertises a WebKit browser for CE 5/6 and Compact 7/2013, but its pages may be stale — [Zetakey](https://www.zetakey.com/browser-win.php) [S]

### Inferences
- The industry's answer to "current web on CE" was replacement of the device or its system. The one vendor that kept old CE hardware useful did it with server-side rendering, the same idea as WRP and Browservice.

### Gaps
- The exact WebKit version in Zebra's CE engine was not found.
- No official end-of-support date for the CE edition of Zebra Enterprise Browser, Honeywell Enterprise Browser or Ivanti Industrial Browser was found.
- Datalogic, B&R, Advantech, WAGO and kiosk vendors: searches returned nothing usable about their CE browsers.

## Replacing or bypassing the OS: Linux/Android boot, Android runtimes, phone mirroring on CE head units

### Takeaway
Phone mirroring onto CE head units is the liveliest area in December 2026: Android Auto runs full screen on Volvo Sensus and other CE radios. A browser is possible this way only through unofficial means, because official Android Auto leaves browsers out. Booting Linux from CE still works on some handhelds, but then CE is no longer running.

### Cited Findings

**Android Auto on Volvo Sensus (Windows CE 7)**
- "Android Auto+" is an unofficial app that shows Android Auto on the full Sensus screen, by cable or Wi-Fi, with picture, touch, music and spoken directions, without changing the car's system. The README says it is "almost entirely written by an LLM" and warns that unofficial software can permanently damage the head unit — [kamilpiwko/SensusAndroidAutoPlus](https://raw.githubusercontent.com/kamilpiwko/SensusAndroidAutoPlus/main/README.md) [O]
- The two copies differ on support: the kamilpiwko copy says head unit version (IHU) 3.2 only; the aaayd copy says 3.0, 3.1 and 3.2 — [kamilpiwko](https://raw.githubusercontent.com/kamilpiwko/SensusAndroidAutoPlus/main/README.md), [aaayd](https://raw.githubusercontent.com/aaayd/SensusAndroidAutoPlus/main/README.md) [O]
- On version 3.2 the unit's own library decodes the phone's video. On 3.0 it was seen working in one car (an S90 of 2018, December 2026): picture, touch and music. A long drive, a call, the reversing camera and Wi-Fi had not been seen there — [project details](https://raw.githubusercontent.com/kamilpiwko/SensusAndroidAutoPlus/main/docs/DETAILS.md) [O]
- Version 3.6.0 is dated 29 December; its new parts were "tested on a PC, not in a car". With an earlier version the head unit restarted once, seconds after the experimental live map began; the cause is unknown — [releases](https://github.com/aaayd/SensusAndroidAutoPlus/releases) [O]
- It is installed through the community app store "Homebrew" — [SPAppstore](https://raw.githubusercontent.com/aaayd/SPAppstore/main/README.md) [O]. OpenIHU reports full-screen CarPlay as well — [OpenIHU](https://raw.githubusercontent.com/x119/OpenIHU/main/README.md) [O]
- Video playback by a native app is also shown on Sensus: Senstream plays films from a user's own Jellyfin server while parked, tried in one car per head unit version — [Senstream](https://raw.githubusercontent.com/mackattack3k/senstream/main/README.md) [O]

**Other CE head units**
- Hyundai i40/i30 and Kia Ceed (GEN15 radio): full-screen Android Auto with touch at 30 frames per second, cable only, slight touch lag; marked experimental — [Hyundai-Gen15-AA-Mod](https://raw.githubusercontent.com/kvonloraque/Hyundai-Gen15-AA-Mod/main/README.md) [O]
- Hyundai Veloster 2014 (CE 6, MIPS): wireless Android Auto through a Raspberry Pi that the car sees as a USB stick; beta — [aaview-ce](https://raw.githubusercontent.com/TheSecondPath/aaview-ce/main/README.md) [O]
- Renault Clio 4 (CE 6.0): wired CarPlay at 20 frames per second, tested on one car — [MediaNavCarPlay](https://raw.githubusercontent.com/ewblom/MediaNavCarPlay/main/README.md) [O]
- Ford SYNC units on CE: AutoKit with a Carlinkit USB dongle — [Ford-WINCE-Autokit](https://raw.githubusercontent.com/typlo-gh/Ford-WINCE-Autokit/main/README.md) [O]. A Carlinkit product listing says it does not work well on WinCE cars — [Amazon listing](https://www.amazon.com/Carlinkit-Wireless-Navigation-Function-Bluetooth/dp/B07S1M8C34) [S; the listing is the most likely source, the search summary did not name the page]
- Chevrolet Sonic 2016 (CE 6.0): about 2.6 full frames per second over VNC; paused. The radio's stock MirrorLink client is itself a VNC client — [sonic-mylink-android-auto](https://raw.githubusercontent.com/treypop/sonic-mylink-android-auto/main/README.md) [O]

**Does a browser work through the phone?**
- Officially, no: a 2026 XDA article says Vivaldi and a parked-mode Chrome reached some Android Automotive cars (Google built in), while Android Auto users were left out. The workaround is to install third-party apps such as AA Browser, only for use when parked — [XDA](https://www.xda-developers.com/yes-you-can-use-a-web-browser-in-android-auto-when-youre-parked/) [S]
- Mirroring any phone app, without Android Auto, has been shown: on a FineDrive unit with Compact 7 the phone opens a virtual screen and sends it as MJPEG over Wi-Fi, at "a few frames per second", with touch sent back. The code is not public — [finedrive-custom-head-unit](https://raw.githubusercontent.com/YaroslavPetrukha/finedrive-custom-head-unit/main/README.md) [O]
- MirrorLink-Pi shows any installed phone app on a MirrorLink car screen at about 20 frames per second and roughly a quarter second of delay. It was proven on a VW Polo, **not** on Windows CE; the car blocks the picture while moving — [mirror-link-pi](https://raw.githubusercontent.com/rsyrnicki/mirror-link-pi/main/README.md) [O]

**Booting another system from CE**
- HaRET is a CE program that starts Linux from inside CE — [XDAndroid wiki](https://xdandroid.com/wiki/HaRET) [S]. It started Android on the HTC HD2 (Windows Mobile 6.5) from the SD card; later builds ran from internal memory with another loader — [Nura wiki](https://wiki.nura.eco/wiki/HTC_HD2_(htc-leo)), [Pocketnow](https://pocketnow.com/how-to-run-android-on-htc-hd2-from-nand-memory-video/) [S]
- Active in 2026: Linux 7.3 on the HP Jornada 680/690, started from CE by the `hpcboot` loader. It has a text console, SSH, networking and internet radio; no web browser is listed. The 690 has 32 MB of memory — [jornada6xx-linux](https://raw.githubusercontent.com/aisaiev/jornada6xx-linux/main/README.md) [O]
- Replacing CE with Android on Chinese car units: forum users concluded it was not possible or not worthwhile, because of weak chips and little memory — [XDA thread](https://xdaforums.com/t/q-install-android-on-china-navigator-wince-6.778298/), [android-headunits.com](https://android-headunits.com/wince-specifications/) [S]

### Inferences
- For a Volvo with Sensus, the shortest indirect route to a current browser is Android Auto+ plus an unofficial browser app on the phone, used while parked. Each step is documented separately; the full chain was not found demonstrated.
- Sensus 3.2 plays H.264 in home-made apps (Android Auto+, Senstream). A remote Chromium streamed as H.264 to a small Sensus client is therefore technically plausible, and would be much smoother than image-based WRP. No such app was found in the `spappstore` topic on GitHub.
- Mirroring costs no extra server: pages, passwords and cookies stay on the phone. The cost is trust in unofficial software with full access to the head unit.

### Gaps
- No working Android runtime on Windows CE was found; one forum post about an "Android icon" on a CE unit is unverified.
- Whether AA Browser runs inside Android Auto+ on Sensus was not found.
- MirrorLink with an old phone browser on a CE head unit: no usable source.
- A search also surfaced a *native* web browser for Volvo Sensus on GitHub whose repository has the same name as this local project. It was not opened, because the instructions bar that name from requests, and native engines are outside this topic. The same applies to Positron, a native CE browser engine seen in GitHub's `windows-ce` topic.
