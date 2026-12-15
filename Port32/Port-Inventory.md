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

| Class | Shipped | Built in C | Missing |
|---|---|---|---|
| Applications (`Appl`) | 91 | 33 + 17 saver options modules | 58 |
| Libraries (`Library`) | 128 | 48 (+ the C kernel) | 80 |
| Drivers (`Driver`) | 73 | 46 | 27 |
| Keyboard layouts | 28 | 2 (`kbd`, `kbde_gr`) | 26 |

These are not all ported in Port32's sense. 22 C files still have
"Port32: no …" stubs (list below). Missing also includes geodes that
are obsolete for Port32 by design (marked *obsolete*).

## Libraries (80 missing)

### Networking (dependency of Term, the Breadbox internet apps and mail)

| Geode | Source | Size | Host |
|---|---|---|---|
| socket | Library/Socket | 21086 | both |
| tcpip | Driver/Socket/TCPIP | 17496 / 9526 C | dos32 (packet driver); linux uses the host sockets |
| hsttcpip | Driver/Socket/HstTCPIP | 7035 | linux model for host sockets (GHAL-Concept §5) |
| resolver | Library/Resolver | 11620 | both |
| accpnt | Library/AccPnt | 8297 | both |
| net | Library/Net | 6027 | both |
| netutils | Library/NetUtils | 4832 | both |
| ppp | Driver/Socket/PPP | 12658 / 21997 C | dos32 |
| modem | Driver/Modem | 5320 | dos32 (serial) |
| modemc | Library/ModemC | 1046 | both |
| dhcp | Library/DHCP | 1432 | dos32 |
| etherpkt | Driver/Socket/EtherPKT | 2160 | dos32 |
| etherodi | Driver/Socket/EtherODI | 3266 | dos32 |
| comm | Driver/Net/Comm | 4591 | dos32 |
| idialc | Library/IDialC | 1443 | both |
| streamc | Library/StreamC | 4386 | both |
| ssl | Library/SSL | 0 / 54299 C | both |
| cookies | Library/Cookies | 0 / 1834 C | both |
| mailhub, mailpop3, mailsmtp | Library/Mail/* | 0 / 9377 C | both |
| inetmsg | Library/Breadbox/INetMsg | 0 / 3900 C | both |
| ftplib, sitelist, flllib | Library/Breadbox/* | 0 / 9635 C | both |
| wmg3http, wmg3ftp, wmg3ext | Library/Breadbox/UrlDrv/* | 22 / 7118 C | both |
| html4par | Library/Breadbox/Html4Par | 284 / 30622 C | both (WebMagick, the dos32 browser) |
| ibms | Library/Breadbox/Ibms | 0 / 1211 C | both |
| bbxmlib | Library/dil/bbxmail | 0 / 8261 C | both |

### Games and sound

| Geode | Source | Size |
|---|---|---|
| cards | Library/Cards | 11905 |
| game | Library/Game | 4837 |
| wav | Library/Wav | 3094 |

### Import/export (Impex translation libraries)

| Geode | Source | Size |
|---|---|---|
| lot123ss | Library/Trans/SSheet/Lotus123 | 12720 |
| dbase3, dbase4, csv | Library/Trans/Database/* | 10831 |
| dib | Library/Trans/Graphics/Bitmap/Dib | 2968 |
| bmp, pcx, clp, ico, tif, webp | Library/Trans/Graphics/Bitmap/* | 4440 / 31907 C |
| svg, htmlimpx | Library/Trans/* | 333 / 272 C |
| impgraph, impdoc | Library/Breadbox/* | 4300 / 5406 C |
| gif, jpeg, png, rtf, winword8, wfwlib | Library/Breadbox/Impex/* | 1333 / 15136 C |

### Other libraries

| Geode | Source | Size | Note |
|---|---|---|---|
| conview | Library/ConView | 22488 | content viewer (Reader, help books) |
| ffile | Library/FlatFile | 154 / 47933 C | GeoFile |
| isui | Library/SpecUI/ISUI | 3329 | second specific UI (ISDesk) |
| hostif | Library/HostIf | 1027 | basebox host interface; check what Port32 needs |
| mapheap | Library/MapHeap | 987 | |
| borlandc, watcomc | Library/Math/Compiler/* | 3972 | compiler runtime helpers; maybe obsolete |
| int8087, intx87 | Library/CoProcessor/* | 416 | *obsolete* (math is GEOS-80 software float) |
| swap | Library/Swap | 2064 | *obsolete* (no swapping, GHAL-Concept §5) |
| cdaudio, cdados | Library/Breadbox/CD* | 708 / 960 C | dos32 |
| zlib, minizip | Library/Breadbox/* | 0 / 9299 C | |
| svglib, pnglib, webplib, thumbdb, fjpeg | Library/* | 402 / 24051 C | Graphvwr |
| bmptools, rsftool, icmtool | Library/RabeSoft, IcmTool | 0 / 19611 C | |
| basicdb, treplib, extui, gsol, sstor, n2txt, wmlib, ps2pdf | Library/Breadbox/* | 176 / 13728 C | dependencies of the apps below |

## Drivers (27 missing, plus 26 keyboard layouts)

| Geode | Source | Size | Host / note |
|---|---|---|---|
| IFS/DOS: ms4, mslf, msnet, dri, os2, ntfat, cdrom | Driver/IFS/DOS/* (Common 57130) | 99541 total | dos32. **Decided 2026-12-15: keep HostFS on `ghal_fs` on dos32, do not port IFS/DOS now.** DOS already gives HostFS what IFS/DOS served (8.3 and LFN names, drives, the DOS file functions through DJGPP); floppies and their formatting have their own path (`[hostfs] drives = A=A:\`, DOS IOCTL). Reasons to port it later, one by one and each a driver of its own on DOS primitives: a CD-ROM drive as a GEOS drive with its media (cdrom), DOS network drives and file sharing (msnet), direct sector access to fixed disks (partition formatting). Until one of these is wanted, 100k asm lines buy nothing |
| logibus, msbus | Driver/Mouse/* | 1141 | dos32 bus mice |
| absgen, kbmouse, gdipoint | Driver/Mouse/* | 3714 | absgen: digitizers; kbmouse: keyboard mouse; gdipoint: GDI pointer (check) |
| t1000 | Driver/Keyboard/Tandy1000 | 1130 | dos32, Tandy 1000 keyboard |
| 26 keyboard layouts | `kmap*.def` | – | `Tools/kmapgen` makes all 28 maps; only US and German are built |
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
| amateur | Appl/Games/Amateur | 9266 | game, sound |
| gwpoker | Appl/Games/GWPoker | 8410 | game, cards, wav |
| soli | Appl/Games/Solitaire | 7730 | cards, wav |
| bjack | Appl/Games/BJack | 7073 | game, cards, wav |
| uki | Appl/Games/Uki | 6496 | sound |
| pyramid | Appl/Games/Pyramid | 3469 | cards |
| msweep | Appl/Games/Mine | 2442 | game |
| geoladde | Appl/Games/GeoLadder | 0 / 9596 C | sound |
| launcher | Appl/Launcher | 2332 | the DOS program launcher (GeoManager "no DOS launchers yet"); dos32 |
| sclock, trayapps | Appl/SysTray/* | 972 / 1852 C | |
| reader | Appl/Reader | 440 | conview |
| swarm, worms (+ options) | Appl/Saver/* | 3111 | saver |
| maze | Appl/Breadbox/FunPak/Maze | 0 / 6904 C | game, sound |
| idialup | Appl/IDialup | 605 / 6094 C | socket, accpnt |
| geofile | Appl/GeoFile | 554 / 21948 C | ffile, parse, cell, spline, ssheet |
| pdfvu | Appl/PDFViewer | 91 / 33956 C | zlib, ijgjpeg |
| grafcalc | Appl/GrafCalc | 0 / 7811 C | parse |
| geopoint | Appl/GeoPoint | 0 / 6433 C | |
| wordmat | Appl/WordMat | 0 / 4536 C | wmlib |
| instc, instf | Appl/Install/* | 0 / 16282 C | |
| isdesk | Appl/FileMgrs2/ISDesk | (CommonDesktop) | isui |
| Breadbox internet: bbxbrow, newsread, bbxchat, ftpc, webbox, bbxmail | Appl/Breadbox/*, Appl/dil | ≈ 2000 / 122000 C | the networking libraries above |
| Breadbox other: bnkr30, bbxcd, hmbase, geozip, hinv10, graphvwr, bbgrmt, row4, vacman, munch, snake, battle, column, frcell, ffind, dirlist, macror | Appl/Breadbox/* | ≈ 500 / 125000 C | game, sound, cards, extui, minizip, svglib … |
| EduApps: fontmgck, laserl, oliner, xwm | Appl/EduApps/* | 31 / 24418 C | gsol, basicdb, treplib, compress |

## Partial ports ("Port32: no …" markers)

| Place | Missing piece |
|---|---|
| Library/Kernel/Format/format.c | `DiskFormat`: done for dos32 floppy drives (DOS IOCTL, ctest `kernel.format`); missing: fixed disks and partitions, the BIOS-only paths for DOS before 3.2 (not needed), floppies on GonWare |
| Library/Kernel/Diskcopy/diskcopyHigh.c | `DiskCopy`: done for dos32 floppy drives (whole disk in memory; ctest `kernel.diskcopy.*`, two drives; the one-drive swap is written but has no test) |
| Library/Kernel/Dosappl/dosapplMain.c | `DosExec` (run a DOS program, restart GEOS); dos32; decided not to port now: the asm shut GEOS down and had the 16-bit loader restart it after the program, which Loader32 does not do (it needs the video mode, keyboard, timer and mouse given back and taken again, ghal_cleanup in reverse, and the DJGPP image kept in memory); linux later: host programs (PLAN P8a) |
| Appl/FileMgrs2/CommonDesktop/CMain/cmainLauncher.goc | DOS launchers (needs `launcher`) |
| Appl/FileMgrs2/CommonDesktop/CMain/cmainZoomer.goc | RFSD (remote file system, Zoomer link) |
| Library/Bitmap/tool.goc | `ToolCallBitmap` |
| Library/User/Help/helpHelp.goc | `ThreadBorrowStackSpace` (not needed) |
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

## Proposed order (dependencies first)

1. **Games base:** `game`, `cards`, `wav` (≈ 20k asm), then the asm
   games:
   - Solitaire, Pyramid, Hearts, BJack, GWPoker, Mine, Sokoban,
     Amateur, Uki, CWord (≈ 115k asm with CWord);
   - the C games (GeoLadder, Breadbox arcade and FunPak, Maze).
2. **(done: Swarm, Worms, 29 layouts)** about
   3k asm for the savers. The 26 layouts only need their build entries,
   since `kmapgen` already makes the maps.
3. **Impex translators:**
   - asm: `lot123ss`, `dbase3`, `dbase4`, `csv`, `dib`;
   - C already there: `bmp`, `pcx`, `clp`, `ico`, `tif`, `gif`, `jpeg`,
     `png`, `rtf`, `winword8` and the rest.

   GeoWrite, GeoCalc and GeoDraw import and export through them.
4. **`conview` and Reader** (22k asm). After that, GeoFile with `ffile`
   (C).
5. **dos32 system gaps:**
   - `DosExec` and `launcher` (`DiskFormat` and `DiskCopy` are done for floppies);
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
  - `Appl/Calc` (4.8k asm, 1.6k UI; an older Calculator beside BigCalc);
  - `Appl/Calendar/CDPlayer` (needs `cdaudio`, which is built);
  - `Appl/Test/KernelErrorTest`, `TestTextDir` (tests of the kernel);
  - Pref modules with a C or small asm body: `Prefsndn` (1.1k C; the
    `.goh` is missing), `Prefbrow`, `Prefpag`, `Prefint`;
  - the `Appl/Saver` leftovers `Album` and `Template` (about 1.7k asm
    each; `Template` is a sample, `Album` needs the PicAlbum format).
- **B, needs a dependency first:**
  - `Appl/GClient`, `Appl/GServer`, `Library/Gopher` (7k C): need the
    socket stack;
  - `Library/Navigate` (3.7k asm) and `Appl/Startup/{IStartup,JStartup,
    RStartup}`: need the ISDesk/Startup design decision;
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
- **E, samples:** `Appl/SDK_C` (97 not built), `Appl/SDK_Asm` (44, asm
  samples with no C counterpart) and `Library/SDK_C`. 41 SDK_C samples
  are built already (`Port32/Tests/Geode/goc_sdk.txt`). `goc -cg`
  translates 102 of the 137 other `.goc` files in the directories above;
  the rest fail only on a missing header (`small.goh`, `oliner.goh`,
  `clientir.goh`, `ttpc.goh`, ...), so they were never compilable.
  The translated ones are worth adding to `goc_sdk.txt` in groups
  (`UICtrl`, `View/*`, `Vis/*`, `Tutorial/*`, `MultThrd/*`,
  `Mailbox/SongList`, `IACP`, `PCCom`). The asm samples are teaching
  material for the 16-bit assembler; they only matter as test input for
  `esp`-free conversion, and are not ported.

### In the 16-bit build, not shipped, not ported (201 directories)

These are the "old programs and libraries that are not in the Port32
build". Per group (asm and C lines, from the table above):

| Group | Dirs | Size | Rating and remark |
|---|---|---|---|
| `Appl/Breadbox` | 44 | 52k asm, 189k C | Mostly C: build + 32-bit fixes. `ArabicWP` (52k asm) last. Games and tools first (`Arcade/noid, paddle`, `FunPak/{Follow,Mine,Treas}`, `EntPak/*`, `Cards/spider`, `frotz`, `DirList`, `radio`, `GeoCon3`, `Dose`, `Webbox`). Banking apps `GPCBase`, `GPCBnkr`, `BBGrmt`, `BIM` and `babase` are data apps with C only. Needs `cards` for `Cards/*`. |
| `Appl/EduApps` | 13 | 70k C | All C; `Flash`, `mflash`, `hangman`, `numbers`, `Thinker`, `wsm`, `WSPlay`, `XWPlay`, `pvault` first (small); `TAide` (20k) later |
| `Appl/Installers` | 26 | 325k C | They are installers of the Breadbox products (`fntinst` 56k, `gpinst` 44k, `gpoldm` 47k, `ttoolins` 38k). Only useful with their product; port each when the product is ported. |
| `Appl/Saver` | 13 | 11k asm | mostly the `*Pref` directories (counted as ported by name elsewhere) and `Album`, `Letter` |
| `Library/Pref` | 10 | 13k asm | `Prefbrow`, `Prefpag`, `Prefint`, `PrefPM`, `HPrefCN`, fax; need their libraries first |
| `Library/Breadbox` | 9 | 2k asm, 7k C | `Impex/Xjpeg`, `NViewLib`, `X10DRVR`, HTML/JPEG pieces |
| `Driver/Keyboard` | 6 | 9.6k asm | `kmapgen` layouts: the 5 Toshiba DBCS maps and 1 more |
| `Appl/Tools` | 5 | 55k asm | not yet looked at one by one |
| `Driver/Video` | 4 | 7.7k asm | `Cyber16` (D), `Simp2Bit`, `Simp4Bit`, `Simp2or4` (small, but no device uses them) |
| `Driver/IFS` | 4 | 35k asm | IFS/DOS family: decided not to port |
| `Appl/Test` | 4 | 3k | small test apps, port with `Port32/Tests` in mind |
| `Appl/Games` | 4 | 14k asm, 10k C | Solitaire, Mine, Taipei, GeoLadder (needs `game`, `cards` which are built now) |
| `Driver/Sound` | 3 | 18k asm | not yet looked at one by one (Tandy is D) |
| `Driver/Socket` | 3 | 36k asm | `socket`, `tcpip`, `ppp`: see networking below |
| `Driver/Printer` | 3 | 14k asm | not yet looked at one by one |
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
- under 10k: `Appl/Safari2`, `SafBuild`, `Library/Safari`, `Library/HotSpot`,
  `PhotoPC`, `CGadget`, `BckRst`, `BkRt`, `CWrite`, `CTEdit`, `FFinder`,
  `FirstRun`, `WavPlay`, `TicTac`, `Bounce`, `Slides`, `coop`, `Hyperlink`,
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
9. `Library/Pref/Prefsndn`, `Prefbrow`, `Prefpag`, `Prefint` (small).
10. `Appl/Saver` remainder and the 6 keyboard layouts.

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
```
