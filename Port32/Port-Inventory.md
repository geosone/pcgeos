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
| IFS/DOS: ms4, mslf, msnet, dri, os2, ntfat, cdrom | Driver/IFS/DOS/* (Common 57130) | 99541 total | dos32. Port32 uses HostFS on `ghal_fs` today. GHAL-Concept §5 names IFS/DOS (+MS7/LFN) for dos32: decision needed (CD-ROM, network drives, DOS file sharing) |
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
| Library/Kernel/Format/format.c | `DiskFormat` (floppies, partitions); dos32 |
| Library/Kernel/Diskcopy/diskcopyHigh.c | `DiskCopy`; dos32 |
| Library/Kernel/Dosappl/dosapplMain.c | `DosExec` (run a DOS program, restart GEOS); dos32; linux later: host programs (PLAN P8a) |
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
2. **The last savers (Swarm, Worms) and the keyboard layouts:** about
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
   - `DiskFormat`, `DiskCopy`, `DosExec` and `launcher`;
   - bus mice and `t1000`;
   - the IFS/DOS decision (HostFS on `ghal_fs`, or the DOS IFS drivers
     for CD-ROM and network drives).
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

## How the lists were made

```sh
cd Local/gbuild/localpc/ensemble && find . -iname '*.geo'      # shipped
grep -r -m1 '^GEODE' Installed --include=Makefile              # name -> source dir
find build-amd64 build-djgpp -name '*.geo' -not -path '*/Tests/*'  # built
grep -r 'Port32: no' --include=*.c --include=*.goc Library Driver Appl
```
