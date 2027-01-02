# Port32: what is not in C yet

Status 2026-12-12, ghal at 316181405.

**Source of truth.** This file compares the geodes that the 16-bit build
ships with what CMake builds for Port32:

- **Shipped:** the reference tree `Local/gbuild/localpc/ensemble`, 340
  `.geo` files, 338 distinct names. Each geode's source directory comes
  from `GEODE =` in `Installed/**/Makefile`.
- **Built:** the `.geo` files of `build-amd64` and `build-djgpp`.

**Size** is the number of lines of `.asm` and `.def` in the geode's
source directory. A second number, where given, counts the C/GOC lines
already there: Breadbox and upstream C code that has never been built
for Port32. A directory that holds sub-geodes counts them too.

Re-create the lists with the commands at the end of this file.

## Summary

The shipped/built/missing columns of the earlier tables counted geodes
by name and have not been kept up. The audit of 2026-12-23 (ABI.md 13ew)
counts source directories with a `.gp` file instead, and asks CMake: a
directory counts as built if the `add_subdirectory` chain from the
top-level `CMakeLists.txt` reaches it (or its parent's CMake file names it).

| Class | `.gp` directories | Not built | of those: SDK samples, test programs, backups | Real candidates |
|---|---|---|---|---|
| Applications (`Appl`) | 402 | 208 | 165 | 43 |
| Libraries (`Library`) | 187 | 49 | 4 | 45 |
| Drivers (`Driver`) | 210 | 69 | 0 | 69 |

The candidates are listed in "Audit of 2026-12-23" below; the 69 drivers
are almost all the hardware, DOS and obsolete groups (D of the sources
section). The per-geode tables that follow are older and still give the
dependencies of what was ported late; the "Missing" counts in their
headings are out of date.

22 C files still have "Port32: no …" stubs (list below). Missing also
includes geodes that are obsolete for Port32 by design (marked *obsolete*).

## Libraries (80 missing)

### Networking (dependency of Term, the Breadbox internet apps and mail)

| Geode | Source | Size | Host |
|---|---|---|---|
| socket | Library/Socket | 21086 | stage 2b C port (13cx): datagram + sequenced sockets, load-on-message, domain/medium queries, resolving; both |
| loopback | Driver/Socket/Loopback | 1347 | stage 2b C port (13cx): datagrams, connections, info, resolve; UI controllers open; both |
| tcpip | Driver/Socket/TCPIP | 17496 / 9526 C | C port stages 1-2 (13db, 13de): IP incl. fragments, UDP, ICMP, raw IP, TCP streams and retransmission on all five; DHCP lease, renewal, expiry (13df) on all but djgpp (not yet run); address UI open |
| hsttcpip | Driver/Socket/HstTCPIP | 7035 | linux model for host sockets (GHAL-Concept §5) |
| resolver | Library/Resolver | 11620 | C port (13da), both |
| accpnt | Library/AccPnt | 8297 | C port (13cv), both |
| net | Library/Net | 6027 | both |
| netutils | Library/NetUtils | 4832 | C port (13cw), both |
| irlmp | Library/Irlmp | 24395 | C port in progress (13hz, 13ia, 13ih): Irdb (IR object database), the library entry, Utils, Isap, the IrLAP/Station/LSAP state machines as plain C with an event queue, the IrLMP API (stage 13ih 1), TinyTP (13ih 2), IAS client and server (13ih 3); the address controller next; needs the IRLAP driver (Driver/Socket/IRLAP, 25.6k asm) for a real link; read against the asm again in 13iu (the two directions of the negotiated parameters) |
| irlap | Driver/Socket/IRLAP | 27724 | C port in progress (13ig), stages 1-12 (datagrams too) (the socket functions irlapSocket.c, the .ini file irlapInitExit.c, the native interface irlapNative.c: client table, driver thread, NIR_* requests; serial side and station on a line: irlapPort.c, irlapSerial.c, sniff in irlapSniff.c, unacked-data list, secondary states, FRMR, exchange of roles in irlapXchg.c): the information transfer (irlapData.c, irlapPXfer.c: primary side, irlapSXfer.c: XMIT_S and RECV_S), the station and event loop (irlapMachine.c), discovery (irlapDiscovery.c), connection set-up (irlapConnect.c), the negotiation of the connection parameters (irlapNegotiate.c), the wire layer (irlapUtil.c: FCS, escapes, frame writer and reader, random numbers), the event tables (irlapTables.c) and the event dispatch (irlapEvent.c: lookup of the action of an event, sequence number check); `irlap.geo` with a control hook; test `library.irlap`. the address controller (irlapAddrCtrl.goc, box irlapAddressControl.ui, test `app.irlapactest`). Not yet: the preference controller, the address dialog of the socket side; read against the asm again in 13iu (connect request to a sniffer) |
| irport | Driver/Stream/IRPort | 1499 / 700 C | C port (13ii 1): the IrLPT printer port over the IrLMP library: discovery by nickname, IAS query (IrLPT, JetEye spelling, IrCOMM class), connect, packets from the stream notification, close with the status wait; test `driver.irport` (Linux hosts: pty) |
| ircomm | Driver/Stream/IrCOMM | 6000 / 1500 C | C port (13ii 2): serial driver over IrCOMM/TinyTP (IrCOMM/*.c, PortEmulator/*.c, one C file per asm file); the process class is a thread; test `driver.ircomm` (Linux hosts: pty); the server side (passive open, IAS entry, connect indication, data, a second open refused, close) is tested too (13is) |
| ppp | Driver/Socket/PPP | 12658 / 21997 C | C port (13dm, 13dn): protocol core, MS-CHAP, socket link driver + serial side; address controller, passive mode, counters, CCP Predictor 1; manual login (13ed), modem, password dialog done; PAD, ECI open |
| modem | Driver/Modem | 5320 / 1480 C | C port (13ds): Hayes dialer, response parser, notifiers; PPP dials over it; PAD, ECI open |
| modemc | Library/ModemC | 1046 | both |
| dhcp | Library/DHCP | 1432 | dos32 |
| etherpkt | Driver/Socket/EtherPKT | 2160 | dos32 |
| etherodi | Driver/Socket/EtherODI | 3266 | dos32 |
| comm | Driver/Net/Comm | 4591 | dos32 |
| idialc | Library/IDialC | 1443 | both (ported, 13dz) |
| streamc | Library/StreamC | 4386 | both |
| ssl | Library/SSL | 54299 C (SSLeay 0.9.0b, client; 13el) | both (amd64, arm64, djgpp tested) |
| cookies | Library/Cookies | 1834 C | 13du, amd64 + djgpp |
| mailhub, mailpop3, mailsmtp | Library/Mail/* | 9377 C | mailhub (13dz); mailpop3 + mailsmtp (13fk): POP3/SMTP over the TCP/IP loopback, amd64 tested (the matrix runs the rest) |
| inetmsg | Library/Breadbox/INetMsg | 3900 C | 13dq, amd64 + djgpp |
| urldrv (wmg3ext, wmg3ftp, wmg3http) | Library/Breadbox/UrlDrv | ~7500 C | 13dr (ftp: amd64, djgpp download open), 13du (http: amd64 + djgpp), 13el (https over ssl.lib) |
| tlounge | Appl/EduApps/TLounge | 2900 C | 13dt, amd64 + djgpp |
| ftplib | Library/Breadbox/ftplib | 2024 C | 13de, all five |
| sitelist, flllib | Library/Breadbox/* | 0 / 7600 C | both |
| wmg3http, wmg3ftp, wmg3ext | Library/Breadbox/UrlDrv/* | 22 / 7118 C | both |
| html4par | Library/Breadbox/Html4Par | 284 / 30622 C | both (WebMagick, the dos32 browser); built on Port32 (HTMLParseData, ABI 13do), test app.h4ptest |
| ibms | Library/Breadbox/Ibms | 0 / 1211 C | both |
| bbxmlib | Library/dil/bbxmail | 8357 C (13hh) | both (amd64 tested) |

### Games and sound

| Geode | Source | Size |
|---|---|---|
| cards | Library/Cards | 11905 |
| game | Library/Game | 4837 |
| wav | Library/Wav | 3094 |

### Import/export (Impex translation libraries)

| Geode | Source | Size |
|---|---|---|
| lot123ss | Library/Trans/SSheet/Lotus123 | ported (ABI.md 13ey) |
| csv, dbase3, dbase4 | Library/Trans/Database/* | ported (ABI.md 13ex) |
| dib | Library/Trans/Graphics/Bitmap/Dib | 2968 |
| bmp, pcx, clp, ico, tif, webp | Library/Trans/Graphics/Bitmap/* | 4440 / 31907 C |
| svg, htmlimpx | Library/Trans/* | 333 / 272 C |
| impgraph, impdoc | Library/Breadbox/* | 4300 / 5406 C |
| gif, jpeg, png, rtf, winword8, wfwlib | Library/Breadbox/Impex/* | 1333 / 15136 C |

### Other libraries

| Geode | Source | Size | Note |
|---|---|---|---|
| conview | Library/ConView | 22488 | content viewer (Reader, help books) |
| ffile | Library/FlatFile | 154 / 47933 C | ported: ABI.md 13fi |
| isui | Library/SpecUI/ISUI | 3329 | second specific UI (ISDesk) |
| hostif | Library/HostIf | 1027 | basebox host interface; check what Port32 needs |
| mapheap | Library/MapHeap | 987 | |
| borlandc, watcomc | Library/Math/Compiler/* | 3972 | compiler runtime helpers; maybe obsolete |
| int8087, intx87 | Library/CoProcessor/* | 416 | *obsolete* (math is GEOS-80 software float) |
| swap | Library/Swap | 2064 | *obsolete* (no swapping, GHAL-Concept §5) |
| cdaudio, cdados | Library/Breadbox/CD* | 708 / 960 C | ported (ABI.md 13eh): CDADOS driver in C with a file-backed mock drive and MSCDEX on dos32/djgpp; `library.cdaudio` |
| zlib, minizip | Library/Breadbox/* | 0 / 9299 C | |
| svglib, pnglib, webplib, thumbdb, fjpeg | Library/* | 402 / 24051 C | built; webplib (webpfilter.c twin) and Graphvwr tested (ABI.md 13ec) |
| bmptools, rsftool, icmtool | Library/RabeSoft, IcmTool | 0 / 19611 C | |
| basicdb, treplib, extui, gsol, sstor, n2txt, wmlib, ps2pdf | Library/Breadbox/* | 176 / 13728 C | dependencies of the apps below |

## Drivers (27 missing, plus the 5 Toshiba DBCS keyboard layouts)

| Geode | Source | Size | Host / note |
|---|---|---|---|
| IFS/DOS: ms4, mslf, msnet, dri, os2, ntfat, cdrom | Driver/IFS/DOS/* (Common 57130) | 99541 total | dos32. **Decided 2026-12-15: keep HostFS on `ghal_fs` on dos32, do not port IFS/DOS now.** DOS already gives HostFS what IFS/DOS served (8.3 and LFN names, drives, the DOS file functions through DJGPP); floppies and their formatting have their own path (`[hostfs] drives = A=A:\`, DOS IOCTL). Reasons to port it later, one by one and each a driver of its own on DOS primitives: a CD-ROM drive as a GEOS drive with its media (cdrom), DOS network drives and file sharing (msnet), direct sector access to fixed disks (partition formatting). Until one of these is wanted, 100k asm lines buy nothing |
| logibus, msbus | Driver/Mouse/* | 1141 | dos32 bus mice |
| absgen, kbmouse, gdipoint | Driver/Mouse/* | 3714 | absgen: digitizers; kbmouse: keyboard mouse; gdipoint: GDI pointer (check) |
| t1000 | Driver/Keyboard/Tandy1000 | 1130 | dos32, Tandy 1000 keyboard |
| 5 Toshiba keyboard layouts | `Driver/Keyboard/Toshiba/*/kmap*.def` | – | DBCS (Japanese): not built; every other `kmap*.def` has its `geos_keyboard` entry |
| emm, xms, extmem, disk | Driver/Swap/* | 6785 | *obsolete* (no swapping) |
| taskmax, bnf, nonts | Driver/Task/* | 7553 | *obsolete* (task switchers) |
| networking drivers | see Libraries | | |

**Video:**
- *Not to port:* `Cyber16` (IGS CyberPro, no emulator).
- *Separate drivers, not in the reference tree:* `Simp2Bit`, `Simp4Bit`, `Simp2or4`, `Null`.

## Applications (58 missing)

| Geode | Source | Size | Needs (beyond the ported core) |
|---|---|---|---|
| term | Appl/Term | 64355 (with subdirs) | streamc, modem, serial; socket for telnet |
| cword | Appl/Games/CWord | 38754 | wav |
| hearts | Appl/Games/Hearts | 14729 | cards, wav |
| sokoban | Appl/Games/Sokoban | 14387 | game |
| amateur | Appl/Games/Amateur | 9266 (C port, 13ep; app.amateur) | game, sound |
| gwpoker | Appl/Games/GWPoker | 8410 (C port, 13er; app.gwpoker) | game, cards, wav |
| soli | Appl/Games/Solitaire | 7730 (C port, 13dc; app.solitaire) | cards, wav |
| hearts | Appl/Games/Hearts | 15.7k asm (C port, 13dd; app.hearts) | cards, wav, sound |
| bjack | Appl/Games/BJack | 7073 (C port, 13eq; app.bjack) | game, cards, wav |
| uki | Appl/Games/Uki | 6496 (C port, 13es; app.uki) | sound |
| pyramid | Appl/Games/Pyramid | 3469 (done, 13cp) | cards |
| msweep | Appl/Games/Mine | 2442 (done, 13cs) | game |
| geoladde | Appl/Games/GeoLadder | 0 / 9596 C | sound |
| launcher | Appl/Launcher | 2332 (C port, 13hk; app.launcher) | the DOS program launcher (the master launcher runs the command interpreter through DosExec); GeoManager makes and edits DOS launchers as launcher files (13if) |
| bstartup | Appl/Startup/BStartup | 2529 (C port, 13hl; app.bstartup) | the Bullet's startup: welcome, pen calibration (Zoomer emulation on the host), date and time; IStartup, JStartup, RStartup are blocked on missing libraries |
| sclock, trayapps | Appl/SysTray/* | 972 / 1852 C (C ports: trayapps 13fc, app.trayapps; sclock 13fd, app.sclock) | |
| reader | Appl/Reader | 440 (C port, 13fb; app.reader) | conview |
| swarm, worms (+ options) | Appl/Saver/* | 3111 | saver |
| maze | Appl/Breadbox/FunPak/Maze | 0 / 6904 C | game, sound |
| idialup | Appl/IDialup | 605 / 6094 C | socket, accpnt |
| geofile | Appl/GeoFile | 554 / 21948 C | ported: ABI.md 13fj |
| pdfvu | Appl/PDFViewer | 91 / 33956 C (C port as it is, 13hn; app.pdfvu, app.pdfvu.docs) | zlib, ijgjpeg |
| grafcalc | Appl/GrafCalc | 7811 C (built as it is, 13ff; app.grafcalc, a smoke test) | |
| geopoint | Appl/GeoPoint | 6433 C (built as it is, 13fe; app.geopoint, a smoke test) | |
| wordmat | Appl/WordMat | 4536 C (ported) | wmlib; `app.wordmat` (13eb) |
| instc, instf | Appl/Install/* | 16282 C (built as it is, 13ho; app.icreat, app.instf, app.instf.install, app.icreat.open) | |
| isdesk | Appl/FileMgrs2/ISDesk | (CommonDesktop) | isui |
| Breadbox internet: bbxbrow, newsread, bbxchat, ftpc, webbox | Appl/Breadbox/* | ≈ 2000 / 122000 C | the networking libraries above |
| bbxmail (Appl/dil/bbxmail) | 26.8k | 13hi, amd64 (start and quit) |
| email (Appl/GPCMail, Global Email) | 38.6k | 13hj, amd64 (start and quit) |
| bindery (Appl/Bindery, Studio) | 55k | 13hm: ported, app.bindery on amd64/i686/arm64/armhf; open: tgOptimize graphic compression stub |
| Breadbox other: bnkr30, bbxcd (ported, 13eh), hmbase, geozip, hinv10, graphvwr, bbgrmt, row4, vacman, munch, snake, battle, column, frcell, ffind, dirlist, macror | Appl/Breadbox/* | ≈ 500 / 125000 C | game, sound, cards, extui, minizip, svglib … |
| EduApps: fontmgck, laserl, oliner, xwm | Appl/EduApps/* | 31 / 24418 C | gsol, basicdb, treplib, compress |

## Audit of 2026-12-23: directories with a `.gp` that CMake does not build

How it was made (commands at the end of this file): the `.gp` directories
(`find Appl Library Driver -name '*.gp'`, directory of each) against the
directories reached by `add_subdirectory` from the top-level
`CMakeLists.txt` (commented lines ignored, `foreach` lists followed), and a
directory whose name no uncommented line of a parent `CMakeLists.txt`
mentions. The SDK samples (`Appl/SDK_Asm`, `Appl/SDK_C`, `Library/SDK_C`),
the Breadbox test programs (`Appl/Breadbox/testapps`) and the backup
copies (`Hop.bak`, `old_LastWords`, the `Template` samples) are left out.
The translators ported in the same rounds (ABI.md 13ew: Webp, Svg,
HtmlImpx; 13ex: CSV, DBase3, DBase4; 13ey: Lotus123; 13ez: Wmf) are not in the lists any more.

**Applications (38, after Reader and TrayApps: ABI.md 13fb, 13fc).** `Bindery`, `Breadbox/{babase, BIM, Bnkr30, GPCBnkr,
NView, palmview, radio}`, `dil/bbxmail`,
`FileMgrs2/ISDesk`, `GClient`, `GeoFile`, `GeoPoint`, `GPCMail`,
`GrafCalc`, `GServer`, `Installers/{ftpinst, gzipinst}`,
`Install/{Instc, Instf}`, `Launcher`, `NinFnt`, `NTaker`, `PDFViewer`,
`Saver/Album`, `Saver/Letter/LetterPrefVM`,
`Startup/{IStartup, JStartup, RStartup, Welcome,
WinDemo}`, `Test/WebServ`,
`Tools/ProtoBiffer`. (`WClock` is ported: ABI.md 13fg; `Slides`: ABI.md 13fh; `GeoFile`: ABI.md 13fj; `FreeCell`: ABI.md 13fs; `NTaker`: ABI.md 13fu, tested on amd64 only for now; `Safari2`: 13ic; `SafBuild`: 13id.) Most of them are rated in the sources
section below (A to E); the ones that are new to it: 
`WClock` (12.7k asm),
`NinFnt` (9.6k asm), `NTaker` (13.7k asm),
`Bindery`, `GPCMail`.

**Libraries (44).** `Breadbox/{Impex/RTF, ImpGraph, NViewLib, radiolib,
X10DRVR}`, `CoProcessor/{Int8087, Intx87}`, `dil/bbxmail`,
`GDI/GenPC`, `HostIf`, `Inkfix`,
`Irlmp`, `Mailbox`, `MapHeap`,
`Math/Compiler/{BorlandC, WatcomC}`, `ModemC`, `PCCom`,
`Pref/{Preffax, Preffax2, Prefui (the old
predecessor of Preflvl, stays)}`, `Safari`, `Swap`,
`Trans/Graphics/Bitmap/Pcx/Redwood`. (`SpecUI/BBoxUI`, `Pcx/Redwood`, `Swap` and the gauge: looked at, not ported, ABI.md 13ie.) (Wmf and Lotus123 are ported, ABI.md 13ez and 13ey.) The next ones that
predecessor of Preflvl, stays)}`, `SpecUI/BBoxUI`, `Swap`,
`Trans/Graphics/Bitmap/Pcx/Redwood`. (Wmf and Lotus123 are ported, ABI.md 13ez and 13ey; `Safari`: 13ib.) The next ones that
need only what is built already: (CSV, DBase3 and DBase4 are ported, ABI.md 13ex)
`Hash` and `ProfPnt` are ported (ABI.md 13fp, 13fq); `MapHeap` stays (the
GPC video memory windows, no host service). `Hyperlink` is ported (ABI.md 13fr).
`Mailbox` and `Irlmp` need the unbuilt
networking and mail layers (B in the sources section).

**Drivers (69).** Obsolete or hardware nobody can run (D in the sources
section): `Font/{Bitstream, Nimbus}`, `IFS/DOS/*` (CDROM, DRI, MS3, MS4,
MS7, MSLF, MSNet, NetWare, NTFat, OS2: HostFS stays, DOS drivers come when
wanted), `IFS/GEOS/{CVGFS, MegaFile, PGFS}`, `IFS/RFSD`, `Keyboard/GDI`,
`Keyboard/Toshiba/*` (5), `Mailbox/{Data/FileDD, Data/VMTree,
Transport/SpoolTD}` (need the mailbox library), `Mouse/{AbsGen, GDIPointer,
KBMouse, LogiBus, MSBus}`, `Net/{Comm, NW, Standalone}`, the blocked
printers (CanonRGB, Escp2, Gemini9, Iwriter9, Nike56, Red64, PSB: ABI.md
13ev), `Printer/Fax/*` (4), `Socket/{EtherLink, EtherODI, EtherPKT,
HstTCPIP, SLIP}` (IRLAP: stage 1, 13ig), `Sound/{Tandy, WinNT}`, `Stream/{IrCOMM (13ii), IRPort (13ii),
Netstr}`, `Swap/{Disk, EMS/EMM, EMS/HWEMS, ExtMem, XMS}`, `Task/{BNF,
DOS5, NonTS, TaskMax}`, `Video/Dumb/{Null, Simp2Bit, Simp2or4,
Simp4Bit}`, `Video/VGAlike/Cyber16`.

## Partial ports ("Port32: no …" markers)

| Place | Missing piece |
|---|---|
| Library/Kernel/Format/format.c | `DiskFormat`: done for dos32 floppy drives (DOS IOCTL, ctest `kernel.format`); missing: fixed disks and partitions, the BIOS-only paths for DOS before 3.2 (not needed), floppies on GonWare |
| Library/Kernel/Diskcopy/diskcopyHigh.c | `DiskCopy`: done for dos32 floppy drives (whole disk in memory; ctest `kernel.diskcopy.*`, two drives; the one-drive swap is written but has no test) |
| Library/Kernel/Dosappl/dosapplMain.c | `DosExec` (run a DOS program, restart GEOS); dos32; decided not to port now: the asm shut GEOS down and had the 16-bit loader restart it after the program, which Loader32 does not do (it needs the video mode, keyboard, timer and mouse given back and taken again, ghal_cleanup in reverse, and the DJGPP image kept in memory); linux later: host programs (PLAN P8a) |
| Appl/FileMgrs2/CommonDesktop/CMain/cmainLauncher.goc | DOS launchers (launcher files, ABI.md 13if) |
| Appl/FileMgrs2/CommonDesktop/CMain/cmainZoomer.goc | RFSD (remote file system, Zoomer link) |
| Library/Bitmap/tool.goc | `ToolCallBitmap`: not a gap (`if 0` in bitmapC.asm, "NOT SUPPORTED" in bitmapC.goh) |
| Library/User/Help/helpHelp.goc | `ThreadBorrowStackSpace` (not needed) |
| Library/User/Help/helpFile.goc | the `MULTI_LANGUAGE` help directory (`[system] systemLanguage` below `SP_HELP_FILES`): a product switch of the MULTILANG product, open with the languages (ABI.md 13it) |
| Library/Mailbox/Inbox/inboxAppToken.c | the tree of the application directories and the file change callbacks: done, as a flat table of IDs (ABI.md 13it) |
| Library/Text, SpecUI/CommonUI, GrObj, Spool, PScript, EPS export | single "no …" notes: TRT_SEGMENT_CHUNK, pen input, registers, MessageDataStruct (grep `Port32: no`) |

The kernel has no geode of its own to port: `geos.geo` is the C kernel.
There are about 90 asm files in `Library/Kernel` without a C file
beside them (about 61k lines). Most are manager files, tables or
DOS-only code that the one-C-per-asm split left as glue
(`one-c-per-asm-status`). Format, DiskCopy and DosExec are the real
gaps among them.

## Known open items (not missing geodes)

- 16-bit `vga.geo`, `vga8.geo` and `svga.geo` do not build in
  `Installed/`, so there is no reference to compare those ports with.
- The 16-bit GeoCalc crashes (KR-05) on 86Box.
- HGC detection fails on 86Box.
- ATT6300 and DSCGA are untested.
- The splotch bitmap of the Dribble saver is read at the wrong offset.
- The saver list in Preflo shows file names: HostFS gives geodes no
  notice. Fixing that needs a notice field in `GeosModuleInfo`, an ABI
  decision.
- `MSG_META_ATTACH()` without arguments reaches GenControl with a null
  parameter block.
- Flakes: arm64 `app.calendar.doc16` (twice, different checks); djgpp
  and amd64 `library.spool` and printer tests under load.
- The Prefvid list on Linux is the host display only (P8a for more).
- `FileRead`/`FileWrite` with the no errors flag are strict as the asm (any error, a short transfer too, is fatal); the callers were audited against the asm (ABI.md 13in). Not done: the Breadbox, Mail, Gopher, GClient and palmview C sources (16-bit originals, they pass TRUE as before). The one variable flag (`FileWriteNZ` in rsftool) is FALSE at all callers (13iq).
- `MF_CAN_DISCARD_IF_DESPERATE` refuses a message below 200 free handles as the asm (ABI.md 13io); `@send` cannot tell the caller. `app.cword.board` and `kernel.dosexec` on armhf could not be reproduced (ABI.md 13io).

## Proposed order (dependencies first)

(Sokoban: fully ported, with document control, high scores, external
   levels and the level editor (ABI.md 13dg to 13di).)

1. **Games base:** `game`, `cards`, `wav` (≈ 20k asm), then the asm
   games:
   - Solitaire, Pyramid, Hearts, BJack, GWPoker, Mine, Sokoban,
     Amateur, Uki, CWord (≈ 115k asm with CWord);
   - the C games (GeoLadder, Breadbox arcade and FunPak, Maze).
2. **(done: Swarm, Worms, 29 layouts)** about
   3k asm for the savers. The 26 layouts only need their build entries,
   since `kmapgen` already makes the maps.
3. **Impex translators:**
   - asm: `dbase3`, `dbase4`, `csv`, `dib`;
   - C already there: `bmp`, `pcx`, `clp`, `ico`, `tif`, `gif`, `jpeg`,
     `png`, `rtf`, `winword8` and the rest.

   GeoWrite, GeoCalc and GeoDraw import and export through them.
4. **`conview` and Reader** (22k asm). GeoFile with `ffile`
   (C).
5. **dos32 system gaps:**
   - `DosExec` (13hk: host programs through `ghal_exec`; dos32 compiled only) and the launcher app (13hk); GeoManager's DOS launchers are launcher files (13if) (`DiskFormat` and `DiskCopy` are done for floppies);
   - bus mice and `t1000`;
   - the IFS/DOS decision is made (HostFS stays, see the Drivers table;
     DOS drivers for CD-ROM and network drives come when wanted).
6. **Networking:**
   - `socket` and `streamc`;
   - `tcpip` over `etherpkt` on dos32, the host sockets on linux (on the
     `hsttcpip` model);
   - `resolver`, `accpnt`, `net`, `netutils`, `dhcp`, `ppp`, `modem` and
     `modemc`.
7. **Term** (64k asm with subdirectories): needs `streamc`, `modem` and,
   for telnet, `socket`.
8. **The internet apps:**
   - the Breadbox internet libraries (`ssl`, mail, `inetmsg`, `ftplib`,
     `UrlDrv`, `html4par`, `cookies`);
   - the apps: WebMagick browser, NewsRead, BbxMail, FTP, Chat,
     IDialup.
9. **The rest of Breadbox and EduApps,** PDF viewer and installers:
   mostly C already, so the work is building, fixing for 32-bit, and
   tests.
10. **Decide what stays out:**
    - obsolete: swap, task switchers, coprocessor libraries;
    - the compiler runtime libraries;
    - `isui` and ISDesk, `hostif`, `gdipoint`, RFSD.

## Sources outside the 16-bit build

The first sections compare against the shipped geodes. This one compares
all 796 source directories that hold a `.gp` file with two things: the
checked-in `Installed/` makefiles (the 16-bit build) and the Port32 CMake
trees. Counts are directories, not geodes.

| In 16-bit `Installed/` | Shipped in the reference | Built by Port32 | Directories |
|---|---|---|---|
| yes | yes | yes | 177 |
| yes | yes | no | 138 |
| yes | no | yes | 35 (Pref/saver `*Pref` pieces, Calendar, HostFS, ...) |
| yes | no | no | 201 |
| no | no | no | 228 (SDK samples 141, printer variants 33, rest 54) |
| no | no | yes | 8 (Port32-only helpers) |
| no | yes | any | 9 (renamed directories) |

So 228 directories exist in the tree but never were in the 16-bit build.
Ratings for them:

- **A, port now (small, no new dependency):**
  - `Appl/Breadbox/NView` + `Library/Breadbox/NViewLib` (2k C; the `.goh`
    include is missing, so it was never finished: rate C if not repaired);
  - (`Appl/Calc` is ported and tested, `app.calc`, `app.calcmath`, `app.calcui`, ABI.md 13ij;)
  - `Appl/Calendar/CDPlayer` (needs `Library/CDRom` only; ported 2026-12-15, see ABI.md 13cz);
  - `Appl/Test/KernelErrorTest` (ported, 13im, `app.kerr.*`), `TestTextDir` (ported);
  - (the Pref modules `Prefsndn`, `Prefbrow`, `Prefpag`, `Prefint` are ported and tested: `library.pref.*`;)
  - (old note:) Pref modules with a C or small asm body: `Prefsndn` (1.1k C; the
    `.goh` is missing), `Prefbrow`, `Prefpag`, `Prefint`;
  - the `Appl/Saver` leftovers `Album` and `Template` (two v1 savers: the
    old library-style model, blocked, see the saver notes below and 13im);
- **B, needs a dependency first:**
  - (`Appl/GClient` 13fn and `Library/Navigate` 13fm are ported); `Appl/GServer` and `Library/Gopher` (7k C, ported 13fl) needed the
    socket stack;
  - `Appl/Startup/{IStartup,JStartup,
    RStartup}`: blocked (13hl): the libraries they call (`iclas`, `jlib`+`jwtime`+`hp.def`, `rwtime` with its data files) have only headers in the repository, no sources; BStartup is ported (13hl);
  - `Library/CDRom` (1.9k asm): needs MSCDEX through `ghal_dos_int` on
    dos32 and has no meaning on linux;
  - `Driver/Stream/{IrCOMM,IRPort,Netstr}`, `Driver/Socket/EtherLink`
    (packet driver on dos32), `Driver/Net/Standalone`;
  - `Driver/IFS/GEOS/{CVGFS,PGFS}` (3k asm): need a real second GEOS file
    system, otherwise untestable; `RFSD` is rated D;
  - `Driver/Font/Bitstream` (38k C, 9k asm): needs the Bitstream
    rasteriser source in the tree to be complete (it is, but it has never
    been compiled for 32 bits; large).
- **C, needs a missing tool or an outside library:**
  - `Library/Breadbox/Impex/Xjpeg` (870 C lines): the JPEG decoder needs
    libjpeg or the Breadbox copy; minizip and svglib are not in the
    tree either (decision for the user);
  - `Library/Pref/Preffax*`, `Driver/Printer/Fax/*` (13k asm): need fax
    class 1/2 software and `ComPort` hardware; no emulator checks them;
  - `Driver/Printer/HP/PSB`, `Red64`, `Nike56`: need the matching
    printer; only the driver tables can be tested.
- **D, obsolete or hardware that nobody can test:**
  - the Zoomer, JEDI and Pizza printer variants (33 directories, about
    200 lines each; they are `.gp` copies of the desktop drivers for
    pen devices that never shipped in Ensemble);
  - the pen mice `AlpsPen`, `CandTPen`, `CasioPen`, `Gazelle`, `GridPen`,
    `Pqpen`, `Scripen` (7.4k asm in total);
  - `Driver/Video/VGAlike/Cyber16` (IGS chip, no emulator),
    `Driver/Swap/EMS/HWEMS`, `Driver/Sound/Tandy`, `Driver/Mouse/Gazelle`;
  - `Driver/IFS/RFSD` (10k asm, the remote file system of the swat
    stub), `Driver/IFS/DOS/MS3` and `MS7` (IFS/DOS is not ported);
  - `Appl/Startup/{Welcome,WinDemo}` (no source), `Appl/Saver/Hop.bak`,
    `Appl/EduApps/Oliner-OLD`, `Appl/Installers/hainstorig` (backup
    copies), `Library/Trans/Text/TextSetUp/Template`.
- **E, samples:** `Appl/SDK_C` (all but `no_go` and the 4 whose library is not built are in `goc_sdk.txt`; smoke tests `app.sdk_*` 81, ABI.md 13ik), `Appl/SDK_Asm` (44, asm
  samples with no C counterpart) and `Library/SDK_C`. 81 SDK_C samples
  are built already (`Port32/Tests/Geode/goc_sdk.txt`). `goc -cg`
  translates 102 of the 137 other `.goc` files in the directories above;
  the rest fail only on a missing header (`small.goh`, `oliner.goh`,
  `clientir.goh`, `ttpc.goh`, ...), so they were never compilable.
  The translated ones are worth adding to `goc_sdk.txt` in groups
  (`UICtrl`, `View/*`, `Vis/*`, `Tutorial/*`, `MultThrd/*`,
  `Mailbox/SongList`, `IACP`, `PCCom`; ProcThrd, mchrt2, mchrt3 and SongList are tested since ABI.md 13il). The asm samples are teaching
  material for the 16-bit assembler; they only matter as test input for
  `esp`-free conversion, and are not ported.

### In the 16-bit build, not shipped, not ported (201 directories)

These are the "old programs and libraries that are not in the Port32
build". Per group (asm and C lines, from the table above):

| Group | Dirs | Size | Rating and remark |
|---|---|---|---|
| `Appl/Breadbox` | 44 | 52k asm, 189k C | Mostly C: build + 32-bit fixes. `ArabicWP` (52k asm) last. Games and tools first (`Arcade/noid, paddle`, `FunPak/{Follow,Mine,Treas}`, `EntPak/*`, `Cards/spider`, `frotz`, `DirList`, `radio`, `GeoCon3`, `Dose`, `Webbox`). Banking apps `GPCBase`, `GPCBnkr`, `BBGrmt`, `BIM` and `babase` are data apps with C only. Needs `cards` for `Cards/*`. |
| `Appl/EduApps` | 13 | 70k C | **Ported** (all have a CMakeLists and `app.<name>` smoke tests, ABI.md 13dt and later; `Oliner-OLD` too) |
| `Appl/Installers` | 26 | 325k C | **Ported**: every installer has a CMakeLists and a smoke test (`app.<name>inst`) |
| `Appl/Saver` | 13 | 11k asm | **Ported** except `Album`, `Template`, `Hop.bak`, `old_LastWords` (no CMakeLists; backups and the unfinished Album) |
| `Library/Pref` | 10 | 13k asm | **Ported** except the fax modules (need fax); `HPrefCN` is ported (13en), its link (RFSD) is not |
| `Library/Breadbox` | 9 | 2k asm, 7k C | `Impex/Xjpeg`, `NViewLib`, `X10DRVR`, HTML/JPEG pieces |
| `Driver/Keyboard` | 5 | – | only the 5 Toshiba DBCS maps (`Toshiba101J`, `101M`, `101US`, `106J`, `84J`) |
| `Appl/Tools` | 5 | 55k asm | `sngen`, `WListGen` (plain goc) and `PrntScrn` (asm and .ui to goc) are ported (13en). `ProtoBiffer` is not: it patches the protocol numbers in the `ExecutableFileHeader` of 16-bit geodes, which the geodes of the port do not have. `Localize` (49k asm, the translation tool of the 16-bit build) is under way (13et): the translation file, the geode reader, the lists, texts, clipboard, mnemonics, build, Count, Search, the ASCII export/import, Update (merge and commit) Patch (`CREATE_PATCH_FILE`, `CREATE_NULL_PATCH_FILE`) and Print (into a gstring, tested headless) are ported and tested with a real 16-bit geode (`app.resedit`, `app.resedit.build`, `app.resedit.objects`; 13eu) |
| `Driver/Video` | 4 | 7.7k asm | `Cyber16` (D), `Simp2Bit`, `Simp4Bit`, `Simp2or4` (small, but no device uses them) |
| `Driver/IFS` | 4 | 35k asm | IFS/DOS family: decided not to port |
| `Appl/Test` | 6 | 3k | `DocUI`, `Talk`, `TestTextDir`, `WatcomCFloat` ported (13em, `app.docui`, `app.talk`, `app.ttextdir`, `app.wccfloat`); `KernelErrorTest` ported (13im, `app.kerr.*`: the errors of the kernel, the notifications and the host's faults); `WebServ` (650 lines asm web server sample) not ported |
| `Appl/Games` | 4 | 14k asm, 10k C | Solitaire, Mine, Taipei, GeoLadder, Uki (13es), GWPoker (13er), BJack (13eq), Amateur Night (13ep) ported. |
| `Driver/Sound` | 4 | 18k asm | `BSD16` (SB16) and `BSD8ST` (SB Pro), the BestSound drivers of Breadbox, are **ported** (13eo, `driver.bsd16`, `driver.bsd8st`): DAC through a secondary DMA buffer, mixer, recording, NewWave play, on ghal_io, GHAL_IRQ_HW and Driver/DMA; the BestSound library that calls the extensions is not in the tree, so only the driver side is tested, and QEMU's SB16 has no ADC (recording is started, no data comes back). `Tandy` (Tandy 1000 PSG and DAC, 1.4k) and `WinNT` (the NT console box, 1k) are D: no emulator has the Tandy chip, the NT driver is for a host that is not ours |
| `Driver/Socket` | 3 | 36k asm | `socket`, `tcpip`, `ppp`: see networking below |
| `Driver/Printer` | 3 | 14k asm | Looked at one by one. `Gemini9` includes `printcomStarSGCursor.asm`, `Iwriter9` and `Escp2` include `citoh9*`/`epson24*` files; none of them is in the tree, so they never assembled. `CanonRGB` (GlobalPC 1999), `Nike56` and `Red64` have all their includes but need about 12 PrintCom files each in C that no driver has yet (jobStartCanonRGB, canonRGBColor, the Canon RGB page and graphics, the Redwood and Nike cursors, graphics and buffers; 1k to 2k asm lines each) and printers that no emulator has; `PSB` misses `printcomVariable.def` and the old `printcomCursor.asm` (in no repository state), `HP/Test` is a DeskJet variant and ported (`driver.testprdr`, 13ev). `CanonRGB` needs the rgb2cmyk library (only its `.def` is in the tree), `Red64` and `Nike56` talk to the hardware (gate array ports, BIOS DMA) that no emulator has; reasons in 13ev. All of them but `HP/Test` are open |
| `Driver/Mailbox` | 3 | 8k asm | `outbox`, `inbox`, transmit: need `Library/Mailbox` |
| `Library/SpecUI` | 2 | 10k asm | `isui` and ISDesk: obsolete (D) |
| `Library/*` single libs | about 20 | see below | |

Single libraries and apps among the 201, by size:

- `Library/Mailbox` (83k asm), `Appl/Calendar` (79k asm; Calendar itself
  is ported as `geoplann`), `Appl/ArabicWP` (52k asm), `Appl/Bindery`
  (48k asm), `Appl/IconEd` (48k C), `Appl/GPCMail` (36k C).
- `Library/Irlmp` (24k asm), `Library/PCCom` (22k asm), `Appl/CDex`
  (24k C), `Appl/PicAlbum` (13k C), `Appl/NTaker` (14k asm), `Appl/WClock`
  (13k asm), `Library/Gadgets` (15k asm), `Appl/NinFnt` (9.6k asm).
- under 10k: `Library/HotSpot`,
  `PhotoPC`, `CGadget`, `BckRst`, `BkRt`, `CWrite`, `CTEdit`, `FFinder`,
  `FirstRun`, `WavPlay`, `TicTac`, `Bounce`, `coop`,
  `Hash`, `GDI`, `Inkfix`, `ProfPnt`, `Task`.

### Best candidates to port next

1. `Appl/Games`: Solitaire, Mine, Taipei, GeoLadder: `game` and `cards`
   exist, so they are the next test of that stack (about 24k lines).
2. `Appl/EduApps` small apps (about 40k C): no asm and no dependency
   outside the UI.
3. `Appl/Breadbox` games (`Arcade/*`, `FunPak/*`, `EntPak/*`, `Cards/spider`):
   about 80k C; all in C and run through `goc -cg`.
4. Small C tools of Appl: `WavPlay` (needs `wav`, built), `TicTac`,
   `FFinder`, `CTEdit`, `CWrite`, `FirstRun`, `Bounce`, `BkRt` (about
   25k lines together).
5. `Appl/IconEd` (48k C) and `Appl/CDex` (24k C), `Appl/PicAlbum` (13k C):
   larger C apps that use the Impex and the now ported `dib` translators.
6. `Library/CGadget`, `HotSpot`, `BckRst`, `PhotoPC` (C libs, 14k lines).
7. `Appl/Calc` and the Calendar `CDPlayer` (small asm, `cdaudio` built).
8. The goc-clean SDK samples: add the 102 translated files to `goc_sdk.txt`
   in groups; they are a regression test of `goc` and `uic`.
9. (Prefsndn, Prefbrow, Prefint and Prefpag are done: `library.pref.*`.)
10. `Appl/Saver` remainder (the 5 Toshiba DBCS layouts are the only keyboards left).

The large asm items (`Library/Mailbox`, `Bindery`, `Calendar`'s other
modules, `ArabicWP`, `Irlmp`, `PCCom`) stay behind the networking and
internet steps of the order below.

### Decisions for the user

- External code: the JPEG decoder, `minizip` (GeoZip) and `svglib`
  (PDF/SVG viewers) are not in the tree. Take them from upstream or
  leave those apps out?
- Third-party Breadbox code (`GPCBase`, `GPCBnkr`, `BBGrmt`, `Dose`,
  `frotz`, `Webbox`, `ArabicWP`): the licence of each is not stated in the
  sources. Port them into this repo, or only keep a list?
- The 33 Zoomer/JEDI/Pizza printer variants and the pen mice: confirm
  they stay out (rated D).
- The 26 Installer directories: port with their products only, or not
  at all (the Port32 build has its own installer)?

## How the lists were made

```sh
cd Local/gbuild/localpc/ensemble && find . -iname '*.geo'      # shipped
grep -r -m1 '^GEODE' Installed --include=Makefile              # name -> source dir
find build-amd64 build-djgpp -name '*.geo' -not -path '*/Tests/*'  # built
grep -r 'Port32: no' --include=*.c --include=*.goc Library Driver Appl

# the audit of 2026-12-23: .gp directories no CMake file reaches
find Appl Library Driver -name '*.gp' | sed 's|/[^/]*$||' | sort -u > gpdirs.txt
# R.txt: the directories reached from ./CMakeLists.txt by add_subdirectory
# (lines starting with # skipped; the words of a foreach() that are
# directories followed), one loop of a shell script
comm -23 gpdirs.txt R.txt | while read d; do   # not reached:
  b=$(basename $d); dd=$(dirname $d); hit=0   # and not named by a parent
  while [ $dd != . ]; do grep -v '^\s*#' $dd/CMakeLists.txt 2>/dev/null \
    | grep -qwF $b && hit=1; dd=$(dirname $dd); done
  [ $hit = 0 ] && echo $d
done | grep -v 'SDK_\|testapps\|\.bak\|old_\|Template'
```

## External libs (J5, 2026-12-15)

No download was needed: the sources of ijgjpeg, zlib, minizip, svglib, fjpeg, xjpeg, pnglib and the Breadbox Impex libs are in the tree.
Built and tested on amd64 (ctest): jpeg translator (library.jpeg, also djgpp), zlib (library.zlib), minizip (library.minizip).
svglib: import and export tested (library.svglib).
Open: see the J5 rounds below (the later rounds ported all of these).

J5 (cont.): pnglib (Library/PngLib) and the PNG translator (Library/Breadbox/Impex/PNG, png.geo) are built and tested on amd64, i686, arm64 and djgpp (library.pnglib, library.png).
Fixes in shared sources (under GEOS_PORT32 or neutral): `unsigned long` -> `dword` in pnglib; IHDR struct packed to 13 bytes; the IDAT zlib stream is now finished with Z_FINISH (the original only sync-flushed: strict decoders such as ImageMagick rejected the files).
(Later rounds ported the Breadbox GIF translator as `bbgif`, fjpeg, xjpeg, PicAlbum, IconEd and CDex.)

### 2026-12-15 (J5, continued)

- **CDex** (`Appl/CDex`, goc only, never in the 16-bit build): built from
  its own goc, with the warnings of old goc code only
  (`GEOS_OLD_GOC_OPTIONS`); `app.cdex` (Port32/Tests/Appl/test_cdex.c) drives
  the card, New/Previous/Next, the both view, save, close, reopen and the
  release in the file.  CDex's export/import methods
  (`Impex/Export.goc`, `Import.goc`) are asm in comments (never ported by
  the authors), so they are not tested.
- **Libraries:** `icmtool`, `bmptools`, `rsftool` (RabeSoft), `photopc`,
  `fjpeg` (the far pointers are `FJ_FAR`, empty on Port32; the DGROUP
  switch `PUSHDS`/`GeodeLoadDGroup` is a no-op there) and the translator
  `xjpeg` (`library.xjpeg`, on hand-made cjpeg files).  rsftool's
  "char* or optr" parameters are `FileToolPtrOrOptr` (64 bit on Port32:
  an optr does not fit a pointer of a 32-bit host).
- **Applications:** `iconed` (smoke test `app.iconed`: the application, its
  primary and a window; loads spline, bitmap, grobj, impex, bmptools,
  rsftool, icmtool) and `picalbum` (smoke test `app.picalbum`, with
  extgraph, streamc and photopc loaded).
- **`streamc`** (`Library/StreamC`, `streamc32.gp`): the C stream library of
  `streamC.h` (`StreamOpen`, `SerialOpen`, `ParallelOpen` ...), one C file
  to each asm file.  The calls go through the driver's strategy routine
  with a `DriverRegs`; a notification routine is called by the driver
  itself, so the asm's callback list (`SCD`, semaphore) has no C
  counterpart.  `32.gp` has no `export X as Y`: the `SerialRead` ...
  names that `streamC.h` makes macros of `StreamRead` ... have no entry of
  their own (the entry numbers after them differ from `streamc.gp`).
  `library.streamc` (a pty as COM1, the test at its far end) calls the
  library through its entries: device map, open/format/modem, read, write,
  data notifier, `DriverCallEntryPoint`, linger close.
- **Direct tests of the four libraries:** `library.rabesoft` (icmtool HSV
  both ways; rsftool path and protocol/release comparison; bmptools
  offscreen 8-bit bitmap, flips, 180 degree rotation, clip),
  `library.photopc` (a pty as COM1 and a thread as the camera: signature,
  speed command, register reads for `PPCCount`/`PPCQuery`, close).
- **photopc on Port32:** its debug `printf`, `strerror`, `init`, `running`,
  `storing`, `CLOSE` and `WRITE` are renamed in `config.h` (a DXE3 cannot
  export the libc's names: the geode died silently at load on dos32), and
  `WRITE` waits for the output buffer to empty before its flush (the flush
  drops what the driver has not sent yet).

## EduApps, ExtUI and the small tools (status)

- **Ported, each with a geode and an `app.<name>` test** (amd64 and djgpp):
  Flash, hangman, laserl, mflash, numbers, pvault, Thinker, TTkr, wsm,
  WSPlay, XWPlay, XWM, OLiner, Ttype, TGen, Fontmgck (with the library
  `gsol`, test `library.gsol`), TAide, Oliner-OLD (the older Outliner on
  the library `extui`), and Bounce, CWrite, BkRt, TicTac, FFinder, CTEdit,
  WavPlay, FirstRun.  `Appl/EduApps/Oliner-OLD` is therefore not
  "never built" any more (see the list of dead variants above).
- **ExtUI:** `Library/Breadbox/ExtUI` (with `CInclude/ExtUI/*.goh`) exists
  in the tree and is in the git history since the first import; it is
  built as `extui` (status bar, hidden button, table, tree, titled
  moniker, `ExtUIUtilsDrawTextLimited`).  The library has an `extui32.gp`
  that exports the C routine under its C name (the 16-bit gp has it
  uppercased).  Oliner-OLD's `<ExtUI/tree.goh>` was only a case problem
  (the file is `Tree.goh`).  No test of its own yet; `app.oliner_old`
  loads and realizes the tree class.
- **TAide, deliberate behaviour change:** the sort callback for the
  subject column in `SNT_MTDS.goc` declared `char *string1, string2;`
  (so `string2` was a one-byte `char`) and compared `&string1`/`&string2`,
  the addresses of the pointers, not the strings.  Ported as `char *string1,
  *string2;` comparing the strings themselves, which is what the code was
  meant to do; on 16-bit the buggy form compared garbage (or the 2-byte
  near pointers).  Sort order of the subject column can therefore differ
  from the DOS build.  `StuDefaultsCallBack` (FNCTNS.goc) was renamed
  `StuDefaultsCallback` (16-bit pascal names are case-insensitive).
- **TLounge:** ported, 13dt (IRC client; `app.tlounge` against an in-test
  IRC server, amd64 + djgpp).

## Preferences modules, savers, keyboards (status)

- **Done, with `library.pref.<module>` tests** (module loaded, dialog brought up and
  closed): Prefsndn (new sound module, goc), Prefbrow, Prefint (with the
  modem dialog).  The tests do not yet check setting values.
- **Done savers** (each `library.saver.<name>`, amd64 and djgpp): Logo (`logosavr`), Rotate, BlackHole (`blackhol`, options module `blackpf`), Hopalong (`hopalong`, options `hopapf`), Palette (`palette`, `paletpf`; a "still" saver: it changes the video driver's palette, not pixels; the driver call through `WinGetInfo(WIT_STRATEGY)` and `DR_VID_GET_PALETTE`/`DR_VID_SET_PALETTE`), Letter (`letter`, options `ltrpref` with the font control and its font-change notification), Pith & Moan (`pith`, options `pithpf`; the text object's paragraph attribute chunk comes from `pithUIClasses.goh` through `CHUNKS`, the test tree has a `USERDATA/GAME/MESSAGES.TXT`; the asm's lost last character of the file and off-by-one chunk growth are not kept), Eyes (`eyes`, `eyespf`; the 16-bit tree has no `eyes.gp`, `eyes32.gp` is new, the bare `ret` of `MSG_SAVER_APP_GET_WIN_COLOR` is the superclass's colour), Spotlight (`spotligh` -- the geode name is the gp name cut to 8 characters --, options `spotpf`; the screen grabbed into a huge bitmap of the clipboard file; the asm leaks the spotlight bitmap's gstate on unset, here it is destroyed).
- **Pref modules done:** Prefsndn, Prefbrow, Prefint, Prefpag (`library.pref.prefpag`: load, dialog realised and closed; the add/remove path and the IACP messages to the Pager Watcher are not driven by the generic test, and the watcher itself is not in the tree: `CInclude/pagerwatcher.goh` has only its message numbers). Prefpag needed `UserAddAutoExec`/`UserRemoveAutoExec` in `Library/User/User/userUtils.goc` (+ `ui32.gp`), which the C `ui.geo` did not have.
- **Blocked:** `Album` and `Template` are library-style (v1) savers (`Template` is the 1991 sample for the same model, checked in 13im): its `AlbumStart/Stop` entry points, `options.def` UI (`OptInteraction`, `METHOD_SAVER_CALL_SPECIFIC`) have no host in the C `saver.geo` and there is no `options` library source in the tree (only `Include/options.def`/`.uih`); it needs that library and a library-saver host first. `Appl/Calendar/CDPlayer` needs `Library/CDRom` (MSCDEX through `ghal_dos_int`, no CD primitive in GHAL/GAPI yet), which is class B above.
- **Keyboards:** every `kmap*.def` but the 5 Toshiba DBCS ones has a
  `geos_keyboard` entry.

### 2026-12-15 (J5, GIF / CGadget / HotSpot / goc_sdk)

- **Breadbox GIF translator** (`Library/Breadbox/Impex/GIF`): ported as geode
  `bbgif` (`bbgif.lib`, "Gif Translator"; the stock `gif` translator keeps its
  name). New `API/gifMain.goc` replaces apiManager.asm/manager.ui; export UI
  (GifExpBit1/4/8) and options as in the original. Exports take a graphics
  string chain; giflib writes no `;` trailer (as the 16-bit original).
  Test `library.bbgif` (amd64, i686, arm64, armhf, djgpp).
- **CGadget** (`Library/CGadget`: DateInput, TimeInput, RepeatTrigger): builds
  warning-free. The static const control-info tables hold optrs, so
  `MSG_GEN_CONTROL_GET_INFO` fills them at run time. Fixes: `&timeBuf`,
  missing `return` in RptTrig.goc. Test `app.cgtest` (Geode/cgtest.goc:
  objects built by the specific UI, set/get date, time, increment).
- **HotSpot** (`Library/HotSpot`): `GrObjBodyProcessSelectedGrObjsCommonPassFlag`
  calls take the Port32 parameter-structure form (helpers in headbody.goc),
  optr/handle types, `CMessageDispatchP`. Test `app.hstest` (a HotSpotText
  object duplicated, text set and its size read back).
- **goc_sdk.txt**: now 97 entries (nested directories get `sdk_<a>_<b>`
  names, Benoit is built from its sub directories, `GCNComm/Server` under
  the permanent name `gcnsrv` because `server` is IACP/Server's). The 15
  samples that did not compile as C on 64-bit were fixed (NULL used as a
  handle or optr, `PtrToSegment`/`PtrToOffset`, inline `push ds`,
  `word clientHandle` for a 32-bit `ClientHandle`, pointer types). Built on
  all five configs. Not added: `no_go/*`.
- **Small Breadbox libs** (all new geodes with C-name `*32.gp`, each tested on
  amd64, i686, arm64, armhf and djgpp):
  `n2txt`, `impdoc`, `ps2pdf` (only loaded: runs a DOS batch file), `arabtool`
  (loaded) -> `library.bbsmall`; `sbarutil` -> `app.sbutest`; `sstor` (OLE2
  compound files; test builds one by hand) -> `library.sstor`; `dirlist`
  (index arrays, icon types; `IndexArrayBlockHeader` packed to its 16-bit
  layout; the original `IndexArrayAppendFile` called itself forever, now it
  calls the `Ex` variant) -> `library.dirlist`; `thumbdb` (item structs
  packed to the 16-bit layout so the bitmap data follows at `sizeof`; fixed
  an interior pointer given to `HugeArrayDirty` and `ThreadFreeSem` on a
  thread lock) -> `library.thumbdb`; `ibms` -> `library.ibms`; `easyarr` and
  `plugcol` (Meyer K.; `easyarr` no longer writes a terminator behind its
  element) -> `app.mktest` (needs the UI's clipboard file).
- **Kernel fix found on the way:** `GrGetGStringBounds` returned TRUE on a
  coordinate overflow; the C entry of the asm returns TRUE when the bounds
  fit (FALSE on overflow). Kernel and the five callers written for the
  wrong sense (bitmap, bitmapTransfer, bodyImpex, bodyTransfer, ttHigh) and
  two tests were turned round; LastWords and ThumbDB, the original callers,
  were right all along.
- **Not ported (and why):** `radiolib` (FM radio chip over ISA ports,
  `FMOutportByte`), `CDAudio` (MSCDEX interrupts and 110 lines of asm),
  `X10DRVR`/`CDADOS` (asm only). Still open, the big ones: flllib,
  UrlDrv, Html4Par, NViewLib, Impex/RTF, sitelist, ImpGraph,
  (VCImpex and VConvert are done, 13ek; INetMsg 13dq; UrlDrv ext/ftp 13dr; TLounge 13dt).
- **WFWLib and WinWord8** (Library/Breadbox/Impex): `wfwlib.geo` reads a
  Word 97 document (OLE2 docfile through sstor) into a VisText;
  `winword8.geo` is its translator (Manager.asm is `winword8Main.goc`:
  format table, TransImport, TransGetFormat; no export). `long` became
  `sdword`/`dword`, the file structures (structs.h) are packed, `uint` stays
  16 bits, `ptr++` casts and the `_asm push ds` are gone. Test `app.wwtest`
  (Geode/wwtest.goc, fixture Geode/wwdata.h): format of the file, import
  into a transfer VM file, exact text (paragraphs, numbered list), a non-Word
  file is not recognised; all five configs. The fixture is a LibreOffice
  document whose character run table ended two bytes early (the library, like
  the 16-bit one, rejects that), so the table entry and its FKP are patched
  by hand to cover the last paragraph mark.
- **Html4Par** is prepared but not built (`html4par32.gp`, the `_asm rol`
  and `EC_PurgeES` fixes); it is not in the CMake lists.

## Third-party Breadbox applications (Appl/Breadbox, `geos_bb_app`)

Built by `Appl/Breadbox/BreadboxApps.cmake` as they are (the .goc files and
C files of the 16-bit tree, lower-case symlinks for the DOS upper-case
names, `-Wno-int-conversion` for `NULL` assigned to a char).  Smoke test
per app in `Port32/Tests/Appl` (`_apps_bb`), amd64 and djgpp.

| App | State |
| --- | --- |
| gpcbase | built, `app.gpcbase` passes (amd64, djgpp). Source fixes: FloatNum arithmetic through the Float* stack (SRT_MTDS, RPT_MTDS), TextStyle byte (`0xff`), `return @callsuper()`, `ChunkOf()` for GPDD_exitString |
| bbgrmt (Gourmet) | built, `app.bbgrmt` passes (amd64, djgpp) |
| frotz (GeoFrotz) | built (C files Highlev/Lowlev/Geos with `__GEOS__`, `far=`; opcode calls direct instead of ProcCallFixedOrMovable_cdecl), `app.frotz` passes (amd64, djgpp). No story file in the tree, so no interpreter run |
| gpcbnkr | NOT built: library bnkrdraw (Library/TDraw, GIF art) is not in the tree, and about 55 FloatNum operator uses (Act/Fnctns/Imp/Mlt/Rcn/Rpt/Trn) need the Float* routines (Bnkr30 is the same code). Notes in GPCBnkr/CMakeLists.txt |
| dose | built (geos_c_game, test app.dose on amd64+djgpp): library gadgets exists now; 32-bit fixes in process.goc/graph.goc |
| gadgets (Library/Gadgets) | UPDATE: TimeInput, DateInput, DateSelector and Timer are ported with their .ui files and tested in app.gadgtest (amd64); Stopwatch is dead code in the original; BatteryIndicator ported too (13dk+). Earlier: stages 1-3 of the C port: mainVisMonikerUtil, uiRepeatTrigger (RepeatTriggerClass), uiCommon (child block, dates and times, strings, GCN, output action) and uiStrings.ui (uic), uiTimeInputParse (the time parser), uiTimeInputText (TimeInputTextClass: keys, empty text, paste size, the filter; the date input's key maps and KeyToMsg) and only the class record of uiTimeInput built as gadgets.geo; the date/time/string helpers are exported for the test, `app.gadgtest` passes (amd64, djgpp); the rest (uiTimeInput's methods, DateSelector, DateInput, Stopwatch, Timer, BatteryIndicator, the .ui files, about 14,000 asm lines) still to do; gadgets.goh got `word repeats` for MSG_REPEAT_TRIGGER_GET_REPEAT_RATE. Library/CGadget is the Breadbox C morph (cgadget.goh) of the same classes |
| bnkrdraw (Library/TDraw) | source not in the tree or its git history (only CInclude/bnkrdraw.h): not portable, so gpcbnkr/Bnkr30 cannot load |
| arabicwp | built from GeoWrite's C with ARABIC_WP and the fork's own UI (ABI 13do), test app.arabicwp; earlier note: a fork of the asm GeoWrite (about 20 files differ: right-to-left on the master page, ini category "arabicwp", no spell/thesaurus controls, font 0x1FCC, .ui changes); a port needs the C GeoWrite with these deltas as defines or copies |

Tool changes for this: gpres/gpscan find `@include` files case-insensitively
on Unix; "@start x, data" makes a plain LMem resource even if the .gp says
`data object`.  `CInclude/BNKRDRAW.H` renamed to lower case.

## Calc (Appl/Calc), CDRom/CDPlayer, Album — state at the I5 checkpoint

- Calc: ported in C beside the asm (calcMath.c, calcEngine.goc,
  calcDisplay.goc, calcProcess.goc, calcTrigger.goc, calcManager.goc,
  calc32.gp, CMakeLists.txt); builds on amd64 and djgpp without warnings.
  `calcMath.c` (the 32.32 arithmetic, quirks kept: negative product that
  rounds to 0 is an overflow, "-0" and "-" are no numbers, ten decimals)
  is tested alone by `app.calcmath` (amd64 and djgpp pass).
  (Out of date: enabled, `app.calc` passes, `app.calcui` added, ABI.md 13ij.) Was: `add_subdirectory(Calc)` in Appl/CMakeLists.txt is commented
  out because `app.calc` (smoke test, entry `calc:calc:` for the `_apps`
  list) still fails: the application attaches but its primary is never
  realized.  To do: find why, then enable both and add a UI driver test.
  The asm uses the old 2.0 API (GenTextEdit, MSG_KBD_CHAR ...), so it was
  never in the 16-bit build; the ported .ui files use the modern classes.
  `Calculator/mkrCalculator.ui` (the moniker art) is not in the tree nor in
  git history: CALC_NO_ART takes the text moniker "Calculator".  The GCM
  variant (calcgcm.gp) is not ported.  uic -g: kbdAccelerator fields of
  classes other than Gen now output as the KeyboardShortcut word.
- CDRom, CDPlayer: ported (ABI.md 13cz); the earlier "cdaudio built" was wrong, Library/Breadbox/CDAudio is not in CMake.  Album: the `options` library source was
  not found in the tree or git history (only Include/options.def/.uih);
  skipped.
- PPP password dialog, IDialup, UserConfirmFieldChange, MessageComposerClass and ArabicSearchReplaceControl tests, snake, DirList (dirls11), FFind: done (ABI.md 13dy). PAD/ECI (Penelope only, libraries not in tree) and NViewLib (foam, viewer, rtflib missing) not portable.
- NViewLib analysed 2026-12-20 (not portable, nothing built). `nview.goh` is in the tree (the old note "missing" was wrong), but the library imports `foam`, `viewer` and `rtflib` (nviewlib.gp) and its sources include `<foam.goh>`, `<rtflib.h>`, `<Foam/faxOpts.h>` (via `viewer.goh`). Only the headers `CInclude/foam.goh`, `foamdb.h`, `viewer.goh` and `Include/foam.def, viewer.def` exist. The library sources (`Library/Foam`, `Library/Viewer`, Breadbox `rtflib`) and the headers `rtflib.h` and `Foam/faxOpts.h` are in no branch or commit of origin, dbp or geosone (git log --all finds nothing). They are Geoworks Zoomer/Responder and Nokia 9000 libraries (platform n9000c), never released as source. Dependencies cannot be ported without sources; no stand-ins. `Appl/Breadbox/NView` and `Appl/Breadbox/palmview` depend on the same chain. Retry if the sources appear.
- Breadbox apps built with smoke tests (ABI.md 13dy addendum): snake, DirList (dirls11), FFind, GeoZip, HomeBase (hmbase), Home Inventory (hinv10), Startbar (sbarp). GeoCon3 passes everywhere (the arm failure was a test-side race, fixed in apptest.goc). Also built with smoke tests (13dy addendum 2): flllib, sitelist, ftpc, BbxChat, Webbox. idialc ported with `app.idialctest`; NewsRead, mailhub (`app.mhtest`) and BbxBrow/WebMagick have smoke tests (13dz). VConvert and VCImpex are ported (`app.vconvert`, `library.vcimpex`, 13ek; Meta and MacroR 13ej). Blocked: GPCBnkr/Bnkr30 (bnkrdraw), radio (radiolib). ftpc has a server-driven test (`app.ftpc.server`) and the Word Matcher is ported with `app.wordmat` (13eb). NewsRead has an NNTP test (`app.newsread.nntp`, 13eg). Graphvwr and webplib ported with `app.graphvwr.pictures` and `library.webplib` (13ec). PPP manual login with GeoComm as the login server: `app.term.login` (13ed); PAD/ECI (Penelope only) stay open.

Breadbox CD Player (bbxcd) with the CD audio library and the CDADOS driver ported on a file-backed mock drive: `library.cdaudio`, `app.bbxcd` (13eh). The CDPlayer (Appl/Calendar) is still compared with nothing: no 16-bit original of it runs in the ensemble build.

### Networking: what is left (analysis of 2026-12-24)

Built: socket, loopback, tcpip (+ DHCP lease), hsttcpip, accpnt, net,
netutils, resolver, ppp, modem, mailhub, mailpop3, mailsmtp.

Done after this analysis (13fl): `Library/Gopher` (goc, about 5.1k
lines) and `Appl/GServer`; `Library/Navigate` (13fm), `Appl/GClient` (13fn) and `Library/DHCP` (13fo) followed. (`Library/DHCP` was small, written
for the dos32 context; check what a Linux host needs of it).

Needs a larger design or hardware first: `Library/Mailbox` (83k asm, then
`Driver/Mailbox/*`), `Library/Irlmp` (24k asm, infrared hardware; the state
machine could be tested in software),
`Library/PCCom` (22k asm).

### Mailbox library: the plan (2026-12-25)

`Library/Net` and `Driver/Net/Standalone` are ported (13fx). `Library/Mailbox`
(83k asm, one geode that links only when all parts are done; `mailbox.gp`
uses geos, ui, spool) is split by directory so that several forks can work
in parallel, each with its own test against the neighbouring parts:

| part | asm lines | what it is |
|---|---:|---|
| `Utils` | 2.8k | helpers every other part calls: first |
| `Admin`, `DBQ`, `DMap` | 1.7k, 1.4k, 2.3k | administration, the message queues in the VM store, the destination map |
| `VMStore` | 1.2k | the VM file of the message tables |
| `Message` | 9.8k | the message objects, addresses, the body and its `MailboxApplication` interface |
| `Main` | 1.5k | the library's entry, the public routines |
| `Media` | 4.9k | media (transports) and their drivers |
| `Inbox` | 6.8k | the inbox folder and its list |
| `Outbox` | 21.1k | the outbox, the send thread, the transmission |
| `UI` | 20.5k | the Outbox/Inbox panels, controllers, dialogs (goc) |

Order: Utils, VMStore, DBQ, Admin, DMap, Message, Media, Main, then Inbox and
Outbox, UI last. After it: `Driver/Mailbox/Data/FileDD` (3.0k),
`Data/VMTree` (3.5k), `Transport/SpoolTD` (1.6k), then `Appl/dil/bbxmail`
(26.8k) and `Appl/GPCMail` (38.6k); GeoDex and GeoWrite use `library
mailbox` in 16-bit (Send/Receive menus).
