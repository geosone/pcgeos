# GAPI: GEOS Host API

**Status:** the first parts are implemented (2026-11-12): setting the clock (`gapi_time_set_local`, through systemd-timedated on Linux), our own D-Bus client and the journal (section 6). The decisions of 2026-11-12 are in section 5.

**Goal:** on Linux, GEOS can be a desktop of its own, as KDE or GNOME are: the user's session, which manages the machine through the host's services. GHAL is the abstraction of the hardware; GAPI is the way back into the system.

**Scope:** pcgeos only, next to the GHAL (`Port32/GHAL-Concept.md`).

## 1. Why a second layer

GEOS is an operating system of its own. It has drivers for everything and its own system management: the Preferences set the date and time, the printers and their ports, the modem, the network, the keyboard layout, the video mode, the sound and the power. Under DOS, GEOS does all of this itself with DOS and BIOS calls and its own drivers. DOS has nothing else to offer.

On a hosted system (Linux, later Windows and GonWare) these things belong to the host. If GEOS kept its own world there, it would show a clock the host does not have and printers the host does not know. To be detached from DOS and packaged for Linux, GEOS must manage the host's settings through the host's own interfaces.

The GHAL does not cover this:

| | GHAL (`ghal_*`, `CInclude/ghal.h`, `Ghal/`) | GAPI (`gapi_*`, `CInclude/gapi.h`, `Gapi/`) |
|---|---|---|
| Question | What does GEOS need to **run** on the host? | What does GEOS **manage** for its user, as an operating system? |
| Examples | read the clock, ticks, memory, contexts, interrupts, display surface, input events, files | set the clock and time zone, configure printers, switch the machine off, configure the network, set the keyboard layout and language, mount drives |
| Required | every host implements the GHAL core completely | every function is optional; a host may refuse |
| Under DOS | DPMI, PIT, VESA, PS/2 … | GEOS itself: DOS/BIOS calls and its own drivers, as the asm kernel did |
| Under Linux | POSIX, X11, ELF … | the host's services: system clock, systemd (timedated, logind, localed), CUPS, NetworkManager, udisks |

```
┌───────────────────────────────────────────────────────────────────┐
│ Applications, Preferences modules (Appl/Preferences, Library/Config)
├───────────────────────────────────────────────────────────────────┤
│ GEOS kernel and system libraries (Timer, Sys, Spool, Socket, ...) │
├──────────────────────────────┬────────────────────────────────────┤
│ GHAL: run on the host        │ GAPI: manage the host              │
├──────────────────────────────┴────────────────────────────────────┤
│ Host: DOS │ Linux │ Windows │ GonWare                             │
└───────────────────────────────────────────────────────────────────┘
```

## 2. Rules

1. **Only the kernel and system libraries call GAPI.** Applications and Preferences modules keep using the GEOS API they always had (`TimerSetDateAndTime`, `SysShutdown`, the spooler, the init file). The kernel or library then decides whether the host is asked.
2. **Every function may be refused.** `GHAL_ERR_UNSUPPORTED` means the host has no such function. `GHAL_ERR_ACCESS` means the host refuses it, for example because of missing privileges. GEOS then falls back to its own way, as `TimerSetDateAndTime` keeps an offset to the host's clock. A Preferences module may show "managed by the host". Nothing fails silently: the kernel logs a refusal once.
3. **GEOS does not run as root.** On Linux, privileged changes go through the host's privileged services, which ask the user themselves: D-Bus to systemd with polkit, CUPS. A direct system call (`clock_settime`) is only the first step, for root or for a GEOS that is the session.
4. **Same types and status codes as the GHAL.** `gapi.h` includes `ghal.h` and uses `ghal_status` and `ghal_datetime`.
5. **Two roles** (`[system] hostRole`):
   - `guest` (the default, today's case): GEOS runs inside another desktop and leaves the host alone. The clock is kept as an offset, and printing still goes to the host's printers.
   - `session`: GEOS is the user's only UI, as KDE or GNOME. It manages the host through GAPI. Where the user has the right, the host does it. Otherwise the host's service asks for the password (polkit over D-Bus). Its logs go to the journal.

   On DOS, GEOS always is the system.
6. **Tests never change the host.** The kernel uses GAPI only after a boot as a `session`. Unit tests without a boot never move the host's clock, and `gapi.time` sets the clock to the time it already has.

## 3. Groups

| Group | Content | `dos32` | `linux` | GEOS side |
|---|---|---|---|---|
| `gapi_time` | set the date and time; later the time zone and whether NTP runs | int 21h/2Bh, 2Dh (as `RestoreMSDOSTime`) | `org.freedesktop.timedate1.SetTime` through our D-Bus client (polkit); without timedated `clock_settime` | `TimerSetDateAndTime`, Preferences Date & Time. **Implemented:** `gapi_time_set_local` |
| `gapi_power` | switch off, reboot, suspend the machine; the mains and the batteries | APM off and status, the reset through the keyboard controller | `org.freedesktop.login1` `Can*` and `PowerOff`/`Reboot`/`Suspend`/`Hibernate`; `/sys/class/power_supply` | `EndGeos` after `SysShutdown` (`SST_POWER_OFF`, `SST_REBOOT`, `EF_RESET`); the host power driver `hostpwr.geo`. **Implemented** |
| `gapi_print` | list printers and queues, default printer, add or change one, its options; submit a job | GEOS printer drivers to LPT/COM/file, as today | CUPS (IPP): queues and options; jobs as PostScript or PDF | Spool library, printer control panel. GEOS renders PostScript/PDF, CUPS prints. **Listing and jobs implemented** (`gapi_ipp.c`) |
| `gapi_locale` | keyboard layout, language, country formats, time zone | `COUNTRY`, code page, `geos.ini` | `org.freedesktop.locale1`, `timedate1` | `Local*`, keyboard driver, Preferences International |
| `gapi_net` | interfaces, addresses, DNS, dial-up, Wi-Fi | GEOS's own TCP/IP and its configuration | NetworkManager over D-Bus (read first, change later) | Socket library, Preferences Network/Modem |
| `gapi_storage` | drives and media, mount, eject, format | kernel `Disk`, `Format`, `Diskcopy` | udisks2 | Disk API, the file manager |
| `gapi_display` | resolution and modes, several screens | VESA modes | X11/RandR, the window size | Preferences Video |
| `gapi_audio` | volume, output device | SoundBlaster mixer | PulseAudio/PipeWire, ALSA | Preferences Sound |
| `gapi_spell` | spelling dictionaries: check, suggest, words added for the session | Hunspell built with DJGPP from its sources (`GEOS_HUNSPELL_SOURCE`) | Hunspell with the host's dictionaries | none since 2026-12-02 (the spell library has upstream's OpenSpellGEOS). **Check, suggest, add implemented** |
| `gapi_hyphen` | hyphenation patterns: the places a word may be broken | libhyphen built with DJGPP from its sources (`GEOS_HYPHEN_SOURCE`) | libhyphen with the host's patterns | none since 2026-12-02 (OpenSpellGEOS). **Implemented** |
| `gapi_thes` | thesauri: the meanings of a word, their part of speech and synonyms | MyThes built with DJGPP from its sources (`GEOS_MYTHES_SOURCE`) | MyThes with the host's thesauri | none since 2026-12-02 (OpenSpellGEOS). **Implemented** |

The order follows what the Preferences need first and what can be tested:

1. time (done)
2. power (done)
3. printing (the IPP client, the `Cups` port driver, the export side of the PostScript translation library `eps.geo` (without text and bitmaps) and the PostScript printer driver `pscript.geo` in C done; the spooler `spool.geo` in C with PDL printing to the file, custom and nothing ports done (ABI.md §13w); a spooler job through the `Cups` port to the stand-in in ctest `library.spool`; the host's printers join the spooler's printer list at its start (`Library/Spool/Lib/libHost.c`); the default paper of the host's default printer (`media-default`) becomes the default page size; next the PrintControl UI with the host's options)
4. locale and time zone
5. network
6. storage
7. display and audio

## 4. Build and layout

- `CInclude/gapi.h`: the interface, prefix `gapi_`.
- `Gapi/CMakeLists.txt`: the static library `gapi`, which links `ghal`. The kernel links both.
- One backend per host: `Gapi/Dos32/gapi_dos32.c` and `Gapi/Linux/gapi_linux.c`. The Linux backend is not POSIX: it uses Linux services (D-Bus, systemd, CUPS). Later `Gapi/Win32` and `Gapi/GonWare`.
- Code that is the same on every host goes to `Gapi/Common/` (`gapi_spell.c`, `gapi_hyphen.c`, `gapi_thes.c` with MyThes behind `gapi_mythes.cpp`, and `gapi_dict.c` with what their dictionaries share).
- Tests: `Port32/Tests/Gapi/test_gapi.c` (ctest `gapi.time`), `test_gapi_spell.c` (ctest `gapi.spell`), `test_gapi_hyphen.c` (ctest `gapi.hyphen`), `test_gapi_thes.c` (ctest `gapi.thes`).

## 5. Decisions (2026-11-12)

1. **D-Bus: a small client of our own** that fits the GEOS system. It talks the D-Bus wire protocol over the Unix socket, so there is no libdbus or sd-bus and no target library in the cross builds. It goes under `Gapi/Linux`. It is the path to systemd (`timedate1`, `login1`, `locale1`), polkit, NetworkManager and udisks, and the way logs reach the journal in the `session` role.
2. **Printing: GEOS gives CUPS PostScript or PDF** of its own. It does not send raw data of the old printer drivers. The printer's own driver is then CUPS's business. GEOS's driver model already splits printing in two, and the CUPS path uses both halves:
   - **Rendering:** the PostScript printer driver (`Driver/Printer/PScript`), which already has the "Host Integration Printer" (`hostPrinterInfo.asm`, PS to PDF, 2015). It gets ported to C. A PDF output can come later.
   - **Transport:** a port driver of its own, `Driver/Stream/Cups`, beside `Parallel`, `Serial`, `Filestr` and `Netstr`. The spooler opens it as a custom port (`PPT_CUSTOM`, `processCustom.asm`), and it hands the job to the CUPS queue over IPP (`gapi_print`). It runs on the CUPS socket, the same way as the D-Bus client.
   - **Printer list and options:** queues, default printer, paper sizes and duplex come from CUPS through `gapi_print`. The spooler and the printer control panel show the host's printers.

   This keeps DOS unchanged (PScript to LPT or a file) and needs no special printer driver for Linux. A driver that renders and sends at once would duplicate PScript.
3. **Guest by default; session when GEOS is the only UI** (section 2, rule 5). Journal logging and the password prompts come with the D-Bus client, when GEOS is that far.

Still open: command-line tools (`timedatectl`, `lpstat`) as a stopgap before the D-Bus client, or not at all.

## 6. Implemented

**The session functions** (`gapi.h`):
- `gapi_set_interactive` decides whether the host may ask the user (the D-Bus flag `ALLOW_INTERACTIVE_AUTHORIZATION`, so polkit shows its password prompt).
- `gapi_log_to_system` sends `ghal_log` to the host's system log. That is the journal on Linux; there is nothing on DOS. It uses the GHAL hook `ghal_log_set_sink`.
- `gapi_last_error` gives the host's own words for the last refusal (D-Bus error name and message), for the log.
- In the `session` role the boot switches on both: the prompts and the journal.

**The D-Bus client** (`Gapi/Linux/gapi_dbus.c`, `gapi_dbus.h`), about 700 lines of C:
- `gapi_unix.c` connects to the bus by its address (`unix:path=`, `unix:abstract=`).
- It authenticates with `AUTH EXTERNAL` (our uid) and calls `Hello`.
- Calls are built with the signature given up front: all basic types, variants, arrays, structs and dict entries. A body overflow is caught.
- `gapi_dbus_call` waits for the reply to its serial and drops signals in between. The iterator reads the reply in either byte order, checks every value against the signature, and can enter and skip containers.
- `gapi_dbus_status` maps error names: access denied, not authorized or interactive authorization required become `GHAL_ERR_ACCESS`; an unknown service, object, interface, method or property becomes `GHAL_ERR_UNSUPPORTED`.
- `gapi_linux.c` keeps one connection to the system bus and opens it again after an error.
- A call blocks the calling GEOS thread. A password prompt (up to 5 minutes) would therefore stop GEOS while it is open. Long calls will have to run on a host thread and wake GEOS through `ghal_irq` before the session role is used for real. GEOS must then also bring its own polkit agent.

**The journal** (`Gapi/Linux/gapi_journal.c`): the native protocol, one datagram of `PRIORITY=`, `SYSLOG_IDENTIFIER=geos` and `MESSAGE=` to `/run/systemd/journal/socket`. Without the journal the log stays on stderr.

**Power** (`gapi_power_can`, `gapi_power_do`):
- `gapi_power_can` asks logind's `CanPowerOff`, `CanReboot`, `CanSuspend` and `CanHibernate`. `yes` means `GHAL_OK`; `challenge` means `GHAL_OK` when interactive, else `GHAL_ERR_ACCESS`; `na` means unsupported. On DOS a reboot is always possible, and switching off is possible when APM is there.
- `gapi_power_do` calls the action (with the interactive flag). On DOS, the reboot works as in `bootBoot.asm` in protected mode: the warm start flag at 40:72, then the reset line of the keyboard controller. Switching off uses APM 1.2 (int 15h/5301h, 530Eh, 5307h).
- `EndGeos` calls it at the end of a shutdown with `KEF_RESET` or `KEF_POWER_OFF`, in the `session` role. That role is now the default where GEOS is the system (`gapi_host_is_geos`: dos32 yes, linux no).
- `gapi_power_status` gives the mains, the batteries, the charge and the time left. On DOS that is APM's power status (int 15h/530Ah), on Linux `/sys/class/power_supply` (not the batteries of devices, scope `Device`). The host power driver `hostpwr.geo` answers `DR_POWER_GET_STATUS` from it (ABI.md §7.7).
- The tests only call `gapi_power_can`; ctest `driver.power` reads `gapi_power_status` from a stand-in directory (`$GAPI_POWER_SUPPLY`).

**Printing** (`gapi_print_*`, `Gapi/Linux/gapi_ipp.c`):
- An IPP client of our own (RFC 8010/8011), as HTTP/1.1 on the CUPS socket (`$CUPS_SERVER` if it is a path, else `/run/cups/cups.sock`). No libcups.
- `gapi_print_list` uses CUPS-Get-Printers: name, info, location, make and model, state, accepting jobs, color, duplex (`sides-supported`), default. `gapi_print_default` uses `LPDEST`/`PRINTER`, else CUPS-Get-Default.
- A job is Print-Job with the document in HTTP chunks, written as GEOS makes it. Closing it sends the last chunk and returns the job id. Cancelling closes the connection without the last chunk, and CUPS drops the job. The options are format (PostScript, PDF), copies and duplex.
- Statuses: HTTP 401/403 and IPP 0x0401-0x0403 are refusals (`GHAL_ERR_ACCESS`); not-found is `GHAL_ERR_NOTFOUND`; no CUPS is `GHAL_ERR_UNSUPPORTED`.
- dos32 has none: GEOS's printer drivers write to LPT, COM or a file themselves.
- ctest `gapi.print` runs against a stand-in IPP server in a child process (`Port32/Tests/Common/fakecups.c`), which checks the job's attributes and document. Against the real CUPS it only lists printers; it never prints.

**The CUPS port driver** (`Driver/Stream/Cups`, `cups.geo`, `cupsDr.h`):
- A stream driver that the spooler opens as a custom port (`PPT_CUSTOM`, `processCustom.asm`). It is new in Port32; there is no asm original.
- `STREAM_ESC_LOAD_OPTIONS` gets the printer's name, which is its ini category: `hostQueue` (the CUPS queue) and `hostDuplex`. In `DR_STREAM_OPEN`, a queue name in `CPP_info` wins over `hostQueue`; without either, it uses the host's default printer, and without that it fails with `STREAM_NO_DEVICE`.
- The printer driver's writes go into a buffer of 4 KB per unit. A full buffer goes to CUPS, and the job is opened with its first data, so a port without output prints nothing. `DR_STREAM_CLOSE` with `STREAM_LINGER` prints the job; with `STREAM_DISCARD` it drops it.
- It has no Stream driver buffer and no thread of its own. An error stays with the unit (`DR_STREAM_GET_ERROR`: `CUPS_ERR_*`), and later writes fail.
- ctest `driver.cups` loads it in a booted kernel and drives it as the spooler does, against the stand-in. It checks a job across buffer boundaries (with duplex from the ini), a cancelled job, a port without a job, the `CPP_info` queue, two units, a refused job, no CUPS, and no default printer.

**The clock on Linux:** `timedate1.SetTime(usec, relative=false, interactive)`. Without timedated it uses `clock_settime`. While NTP is on, timedated refuses with `AutomaticTimeSyncEnabled`, which counts as `GHAL_ERR_ACCESS`: the host keeps the clock.

**Tests:**
- ctest `gapi.time`: the clock is set to its own time, and bad values are refused; what the machine could do with its power (without doing it).
- ctest `gapi.dbus`: marshalling of every type, containers, skipping, type errors and overflow; on the system bus `Hello`, `GetId`, `ListNames`, `NameHasOwner`, `Peer.Ping` (the bus policy may deny it), errors for unknown services and methods, and timedate1's `Timezone`; one debug line to the journal.
- It runs on all Linux builds, the cross builds through qemu-user against the host's bus.

**Spelling** (`gapi_spell_*`, `Gapi/Common/gapi_spell.c`):
- Since 2026-12-02 the spell library no longer uses these services: it
  has upstream's own engine, OpenSpellGEOS, on every build (PLAN.md,
  Spell library). They stay, with their tests, for what may want the
  host's dictionaries. What follows is how they came about.
- The spell library had no engine upstream: its calls into the
  licensed engine are commented out in the asm. The engine is now
  Hunspell (decided with the user, 2026-11-30), through its C interface.
  The code is the same on every host. Only where the dictionaries are
  differs: on Linux `$DICPATH`, then `/usr/share/hunspell` and
  `/usr/share/myspell(/dicts)`; `gapi_spell_set_path` sets it (`;` on
  dos32).
- A dictionary is `<lang>.aff` with `<lang>.dic`. `gapi_spell_list`
  lists the languages, and the first directory that has one wins.
- Words are UTF-8. The backend converts them for dictionaries in UTF-8,
  ISO8859-1 and ISO8859-15. Other encodings give `GHAL_ERR_FORMAT` on
  opening. A word with a character the dictionary's encoding lacks is
  not in it. The spell library will convert from the GEOS character
  set (through the kernel's Latin-1 code page).
- `gapi_spell_add` and `gapi_spell_remove` last until the speller is
  closed. GEOS keeps the user's dictionary itself and adds its words
  after opening.
- Build: CMake option `GEOS_HUNSPELL` (on). It is used only if a
  program for the target links with the host's library. That is true
  today for amd64. Where it is not (the i386 build with `-m32`, the arm
  cross builds, dos32), GAPI builds it from its sources (below).
  Without it, every call is `GHAL_ERR_UNSUPPORTED`.
- dos32: no Hunspell of the target exists, so GAPI builds it from its
  sources with DJGPP's g++ and libstdc++ (`Gapi/CMakeLists.txt`):
  `GEOS_HUNSPELL_SOURCE` names the unpacked release (hunspell-1.7.2 of
  github.com/hunspell; not in the repository, e.g. in
  `Local/thirdparty`). libhyphen and MyThes the same way
  (`GEOS_HYPHEN_SOURCE`, `GEOS_MYTHES_SOURCE`). Any target with a GNU
  compiler takes that way where it lacks a library: the i386 build
  (its toolchain file gives C++ `-m32` too) and the arm cross builds as
  well, whose tests find the cross compiler's `libstdc++.so` through
  qemu-user (`-E LD_LIBRARY_PATH`, in the toolchain files).
- DOS without long file names has 8.3 names and no case. A name longer
  than eight characters is never looked for there (DOS would cut it
  short and mix up `hyph_de_DE` with `hyph_de_AT`;
  `gapi_dict_name_fits`), and the languages listed get the usual case
  back (`de_DE` for `DE_DE.AFF`). The dictionaries' names (`de_DE.aff`)
  fit; the patterns and thesauri have 8.3 names of their own
  (`hy_de_DE.dic`, `th_de_DE.idx`). The dos32 tests get copies of their
  dictionaries with such names (`Port32/Tests/CMakeLists.txt`), which
  `Port32/tools/dosrun.sh` puts on the DOS disk with the program.
- ctest `gapi.spell` uses its own dictionaries
  (`Port32/Tests/Gapi/spell`: `gx_UT` in UTF-8, `gx_LA` the same in
  ISO8859-1). It checks:
  - the list and a list that does not fit;
  - a missing language and a bad name;
  - words with and without the suffix, umlauts and ß, and a character
    outside Latin-1;
  - a suggestion;
  - a word added and removed.

  Without Hunspell it checks that every call is `GHAL_ERR_UNSUPPORTED`.

**Hyphenation** (`gapi_hyphen_*`, `Gapi/Common/gapi_hyphen.c`):
- The spell library's hyphenator (`IH/ihCalls.asm`) is hollow upstream
  too: `HyphenOpen` always fails. Its engine is now libhyphen (the
  hyphenator of LibreOffice), through its C interface, the same on every
  host. The patterns are `hyph_<lang>.dic`: on Linux `$DICPATH`, then
  `/usr/share/hyphen` and `/usr/share/myspell(/dicts)`;
  `gapi_hyphen_set_path` sets it. A language without its own patterns
  takes those of the language alone (`hyph_nl.dic` for `nl_NL`).
- `gapi_hyphen_points` gives the places a word may be broken as the
  number of characters before each. Words are UTF-8 and lowered here
  (libhyphen's patterns are lower case); the patterns' encodings are
  those of `gapi_spell`. libhyphen counts in characters for patterns it
  takes as UTF-8, in bytes for the others, also for UTF-8 patterns
  whose first line has a byte order mark (`hyph_en_US.dic` on Gentoo):
  those are counted back to characters.
- Non-standard hyphenation (Schiff-fahrt from Schiffahrt) is left out:
  GEOS only breaks a word, it does not change it.
- Build: CMake option `GEOS_HYPHEN` (on), used as Hunspell is (libhyphen
  has no pkg-config file: `find_library`). dos32 builds it from its
  sources (`GEOS_HYPHEN_SOURCE`, hyphen-2.8.8; plain C). The 8.3 name of
  `hyph_<lang>.dic` is `hy_<lang>.dic`.
- ctest `gapi.hyphen` uses its own patterns (`Port32/Tests/Gapi/hyphen`:
  `hyph_gx_UT` in UTF-8, `hyph_gx_LA` in ISO8859-1, `hyph_gx` in UTF-8
  with a byte order mark), which break l-b, n-t, n-n and ü-n: the
  places of words in upper and lower case and with umlauts, the end of
  a word, places that do not all fit, the language alone, a missing
  language and a bad name.

**Thesaurus** (`gapi_thes_*`, `Gapi/Common/gapi_thes.c`):
- The spell library's thesaurus (`ET/thes.asm`, H-M's `et`) is hollow
  upstream too: `ThesaurusOpen` always fails. Its engine is now MyThes
  (the thesaurus of LibreOffice). MyThes is C++: `gapi_mythes.cpp`
  puts it behind a few C calls, the rest is C. The thesauri are
  `th_<lang>_v2.idx/.dat` (also `th_<lang>`, `thes_<lang>`): on Linux
  `$DICPATH`, then `/usr/share/mythes` and `/usr/share/myspell(/dicts)`;
  `gapi_thes_set_path` sets it. A language without its own thesaurus
  takes that of the language alone (`th_nl_v2` for `nl_NL`).
- `gapi_thes_lookup` looks a word up as it is, else in lower case (the
  index has most words in lower case, nouns too); the meanings and
  synonyms of the last lookup are kept. `gapi_thes_meaning` gives the
  part of speech (`(adj)`, `(noun)`, `(adv)`, `(verb)`, else other: the
  German thesauri have none) and the number of synonyms,
  `gapi_thes_synonym` a synonym without the notes in parentheses after
  it (`(similar term)`, `(ugs.)`); a note before it stays. The
  encodings are those of `gapi_spell`.
- MyThes has no definitions. The spell library makes the text of a
  meaning of its synonyms, as the asm's `DEFINITIONLESS_THESAURUS` did
  of H-M's lists.
- Build: CMake option `GEOS_MYTHES` (on), found by pkg-config and tried
  as Hunspell is. It needs a C++ compiler for the target: a cross
  build's is its toolchain's (`CMAKE_CXX_COMPILER` in the toolchain
  files), never the host's. dos32 builds MyThes from its sources
  (`GEOS_MYTHES_SOURCE`, mythes-1.2.5) with DJGPP's g++. The 8.3 name
  of `th_<lang>_v2` is `th_<lang>`.
- ctest `gapi.thes` uses its own thesauri (`Port32/Tests/Gapi/thes`:
  `th_gx_UT_v2` in UTF-8, `th_gx` in ISO8859-1): meanings and parts of
  speech, notes taken off, upper case, a word only in upper case, words
  not there, a character the encoding lacks, a buffer too small, the
  language alone, a missing language and a bad name.
