# Port32: Work Plan

**As of:** 2026-11-10.

**Belongs to:** `Port32/GHAL-Concept.md` (architecture). The pilot is `Library/Math/Float/floatFloatToAscii.c` (test in `Port32/Tests/`). `Port32/GonDesk-GEOS-on-GonWare.md` describes a later host.

**Goal:** Free GEOS from hard-wired 16-bit assembler and rebuild it in C, on top of a GEOS Hardware Abstraction Layer (GHAL). Hosts, in this order:

1. `dos32` (DOS must keep working the whole time)
2. `linux` (first extension)
3. `win32` / `win64`
4. later `gonware`

Architectures: amd64, i386, arm64, armhf.

**Language rule:** everything in the repository (documents, comments, commit messages, generated reports) is written in English.

**Layout rule (2026-11-10):** a C port of an asm file goes **next to the asm it replaces** (e.g. `Library/Math/Float/floatFloatToAscii.c` beside `floatFloatToAscii.asm`, with a `CMakeLists.txt` in that directory). `Port32/` holds **only new material**: documents, tools, tests, and new code without an asm original (GHAL core, generic host drivers). The CMake entry point is the repository root (`CMakeLists.txt`, toolchain files in `cmake/`).

---

## 1. Upstream situation (bluewaysw/pcgeos, issues and PRs reviewed 2026-11-10)

Upstream has 450 issues (199 open) and 811 PRs (723 merged, 19 open). The most active contributors since 2025 are bluewaysw, HubertHuckevoll, nschulux, jirkakunze, mgroeber9110 and rabe-soft.

### 1.1 What matters directly for the port

| Topic | Issue/PR | State | Meaning for us |
|---|---|---|---|
| **Protected mode** | #665, branch **`665-protected-mode-2026`** | open, active (last commit 2026-11-08 `56e18c03`), 32 commits ahead of `master`; **356 files, +58,121 / −35,718 lines**, of which kernel + `Loader32` 81 files (+29,137 / −14,409) | "GEOS32": GEOS runs in **16-bit protected mode** under **HDPMI16** (selectors instead of segments), with a new **`Loader32`** and **GPMI** (GEOS Protected Mode Interface, a vector table over DPMI: blocks, aliases, descriptors, interrupt and exception handlers, DMA buffers …). Plus a `swat` `Stub32` and changes in kernel, User, SpecUI, Text, Spool and video drivers. Preemptive multitasking works again since 2026-11-05. Target: "6.1 release in the long run". |
| Loader32 error reporting | #1210 | open | The maintainer wants to **keep `swat` as the central debugging tool**. Relevant for our tooling plan. |
| Host interface (Basebox) | #829 (done), #149 / PR #176, #1050, PR #1246 (open, on the PM branch) | active | `Library/HostIf` + `Driver/Socket/HstTCPIP` + SSL via the host. The PM branch adds **`Driver/IFS/HostFS`**, a host file system via Basebox. **This already is the "host services + generic drivers" pattern of the GHAL concept.** |
| 16-bit variant stays | #672, #960 | open | 8086/8088/V20/286 are to stay as a separate build variant. #960 says it "requires some concept how the configuration should happen". **A build-variant concept is missing there; the GHAL build configuration can provide it.** |
| Host-side tests | #1239 | open | Wanted: tests with a standard location, invocation, reporting, a "documented API for … substituting GEOS services". **Matches our `linux` test host and the Math pilot exactly.** |
| Toolchain | #983 (newer Open Watcom), #117/#120/#55 (tools on 64-bit Linux), #72 (ia16-gcc), #28/#162/#393/#1147 (Watcom/glue) | partly open | The toolchain is an old 2020 OW snapshot and fragile. The C port needs GCC/Clang **in parallel**, without disturbing the existing OW chain. Upstream branch `983-fix-watcom-latest-incompatibilitites` makes the tools build with current OW (merged into `ghal`, see P0). |
| XMS swap overflow | #1209 | open | An example of 16-bit limits in the swap driver. The whole class disappears with 32-bit DPMI. |
| Keep CGA | #456 | open | Belongs to the 16-bit variant, not to the port. |

### 1.2 Conclusions

1. **Upstream has already decided on protected mode**, but on 16-bit PM first. Our plan must **build on that branch**, not next to it. GPMI is already a small abstraction for memory, descriptors and interrupts. It becomes the DOS side of `ghal_mem` / `ghal_irq`; we do not reinvent it.
2. **Upstream has three variants**, and the GHAL build configuration must carry all of them:
   - **real16**: today's GEOS, 8086 to 286, #672
   - **pm16**: GEOS32 from #665, HDPMI16
   - **c32/c64**: our port, `dos32` / `linux` / `win` / `gonware`
3. **HostIf/HostFS** show that host services with generic drivers are accepted upstream. The GHAL host services continue this, without being tied to Basebox.
4. **`swat` stays** for the DOS variants (maintainer's wish). gdb is added for `linux` / `win`. Longer term, evaluate a `swat` stub on top of the GHAL.
5. **Host-side tests (#1239)** are the natural first piece of work.
6. The old mirror `gitea.disconnected-by-peer.at/bluewaysw/pcgeos` lacks the PM branch. **The new full mirror `gitea.disconnected-by-peer.at/dbp/pcgeos` has it** (including `665-protected-mode` and PR refs); it is the remote `dbp` in the clone.

---

## 2. Phases

Every phase ends with a verifiable result. **After every phase GEOS still runs under DOS.** The related upstream topic is noted for each phase.

**Way of working (decided 2026-11-10):**
- Work happens **only in the fork `github.com/geosone/pcgeos`**, branch `ghal` (on top of `665-protected-mode-2026`).
- **No pull requests to upstream.** **One issue** upstream is created only **once something runs** (at the earliest after P5, e.g. the GEOS kernel in C under DOS/Linux). It points to the fork so upstream can take a look. No issues before that.
- Upstream is only **watched and pulled in**: new commits on `master` and the PM branch are merged into `ghal` regularly.
- "Related upstream topic" below only says which upstream topic a phase connects to.

### P0: Foundations

- ~~Make the PM branch available, set up the fork~~ **done 2026-11-10**: remote `geosone` (SSH, because the global git `insteadOf` rule redirects `https://github.com` to Gitea), PM branch pushed to the fork, work branch `ghal`.
- ~~Build the GEOS toolchain~~ **done 2026-11-10**: Open Watcom 2.0 (May 2026) in `/opt/watcom`; the Linux tool builds failed on "`_WCI86FAR` is reserved" (#983), fixed by merging upstream branch `983-fix-watcom-latest-incompatibilitites` into `ghal`. `pmake`, `esp`, `glue`, `goc`, `uic`, `loc`, `swat` build for Linux. All built tools were smoke- and function-tested; fixed: pmake segfault on every error exit (`DieHorribly` lacked `_LINUX`), geodump (DOS upper-casing, `/` options), grev endless loop at EOF, sym2dis crash without argument. The full target build (`Installed/`, 810 geodes incl. the real16 kernel/`Loader` and the pm16 `Kernel/GEOS32`/`Loader32`) needed two more fixes: `<ansi/...>` includes (case) and a pointer-keyed hash in `Tools/utils/localize.c` that made `.rsc`/`.vm` order random.
- **Reproducible builds (2026-11-10):** run the build through `Port32/tools/geosbuild.sh` (sets the environment, runs pmake under `setarch -R`). Open Watcom's `wcc` leaks heap addresses into `.obj` files, so with ASLR two clean builds differ. Compare builds with `Port32/tools/geocmp.py` (`snapshot` / `compare`), which masks the link timestamps (file header create date/time, `GH_geodeSerial`, the serial in the `.sym`/`.ldf` info field). This is the byte-identical check for P2.
- Define how upstream is pulled in: how often, merge vs. rebase, who resolves conflicts with the PM branch.
- Decide the open questions of the GHAL concept (section 9) ourselves: relation to GPMI/HostIf/HostFS, build variants (#960), tests (#1239), `swat`.
- Conventions: C standard (C11), formatting, prefixes (`ghal_`), Apache 2.0 license header, English everywhere in the repo.
- **One C file per asm file (2026-11-26):** each ported asm file gets a C (or goc) file of the same name beside it (`xyz.asm` -> `xyz.c`), holding what was ported from that asm file and nothing from others, so upstream sees what came from where. Helpers two such files share go into the directory's internal header, named with the module's prefix; Port32-only code without an asm original may have a file of its own, which says so in its header.
- **Build system: CMake (decided 2026-11-10).** Everything new (GHAL, C port, tests, tools) is built with CMake + CTest, out-of-tree build directories, architecture/host selected via toolchain files in `cmake/` and the cache variables `GEOS_HOST`, `GEOS_LINUX_DISPLAY`, `GEOS_ERROR_CHECK`. The existing 16-bit / PM builds (pmake, esp, glue, Open Watcom) keep running unchanged for now; bringing them under CMake as well is a separate work item in P3. **Status:** the root `CMakeLists.txt` exists; the Math pilot builds and tests through it (x86-64 and i686).

**Result:** fork and branch in place; pulling in upstream is defined; the open questions of the GHAL concept are answered.

### P1: Host-side tests (related upstream: #1239)

- Define location, invocation and reporting for host-side tests (CTest).
- Minimal `linux` GHAL core **without graphics**: `ghal_mem`, `ghal_time`, `ghal_log`, stub services.
- Bring in the **Math pilot** (`Library/Math/Float/*.c`, test `Port32/Tests/Math/test_ffa.c`) as the first test case; switch `floatStack.c` to `double` for that. **Done 2026-11-11:** the float stack holds `double` (`FpValue`); GEOS-80 `FloatNum` is converted arithmetically (no byte copy of `long double`), NaN/infinity are tested by bit pattern (Open Watcom gets `x != x` wrong for NaN), and only C89 `<math.h>` is used. `math.floatFloatToAscii` passes 41/41 on x86-64, i686, ASan/UBSan, arm64 (cross build `cmake/toolchain-linux-aarch64.cmake`, run under qemu-user) and dos32 (DOSBox-X and MS-DOS 7.1 in QEMU). Precision is now that of `double` (15-17 digits); the expected strings were unaffected. **Replaced 2026-12-05:** the stack holds GEOS-80 again and all arithmetic is integer software float after the asm, quirks included (no host `double`, no libm); ctest `math.mathref` compares 12552 results bit for bit with the 16-bit library (software float, `[math] coprocessor` pointing to no library).
- **Reference from the original (done 2026-11-11):** the expected strings come from the original GEOS math library, not from the documentation. `Port32/Tests/Math/GeosRef/ffaref.goc` runs the same vectors under GEOS32 on MS-DOS 7.1 in QEMU (`Port32/tools/geosrun.sh`, a few seconds per run), and ctest `math.floatFloatToAscii.geosref` compares them; all 40 strings match. Getting GEOS32 (Loader32 + HDPMI16) to run on real DOS outside DOSBox took fixes in the kernel (FSD probe, relocations through a data alias, `ObjInstantiate` with a null DS), in TrueType (EC), `vga16`, Math and the coprocessor libraries. These are intended code changes in the PM geodes, so those geodes are no longer byte-identical to `pm-baseline.json`. One upstream bug was independent of protected mode: the C entry `FLOATFLOATTOASCII` was not redirected to the coprocessor library (see `GeosRef/README.md`).
- CI on linux-amd64, i386, arm64 and armhf (ARM via QEMU user mode).

**Result:** test infrastructure in the fork; the pilot runs on four architectures.

### P2: Pull the GHAL into the existing assembler (step S0)

Work is based on the PM branch.

- **Inventory by script** (repeatable, in CI): all `int 21h/10h/15h/16h/2Fh/67h`, port I/O, `SysCatch*Interrupt`, `SysLockBIOS`, `INT_OFF`/`cli` in kernel and Loader/Loader32. **Done 2026-11-10:** `Port32/tools/ghal_inventory.py`, report `Port32/GHAL-Inventory.md`, baseline `Port32/tools/ghal_baseline.json`; CMake targets `ghal-inventory` and `ghal-inventory-check` (fails if upstream brings new host contacts). Result on `ghal`: 3,531 sites in total; about 1,200 in the GHAL core area (kernel + Loader + Loader32), a good 900 of them excluding `INT_OFF`/`INT_ON`, and more than 500 of those are in `Loader`/`Loader32` and the GPMI use in the kernel heap.
- GHAL entry points and macros in asm (`GHAL_CRIT_ENTER`, `GHALDosCall`, `GHALCatchIrq` …). **real16** and **pm16** map them to the previous behaviour or to GPMI respectively. Starting point: `INT_OFF`/`INT_ON` are already macros (`Include/Internal/interrup.def`, `equ <cli>` / `<sti>`); the kernel also has an old, barely used `NO_DOS` switch (`DOS`/`NODOS` macros in `kernelMacro.def`, Geoworks 1993).
- Route the kernel (`Sys`, `Timer`, `FSD`, `File`, `Boot`, `Thread`) and `Loader32` through them.
- **Acceptance:** the real16 variant builds **byte-identical** to before, or with documented differences. pm16 boots to Desk as before.
- Deliver a build-variant concept for #960 (V20/186/286 optimizations) on the same mechanisms.

**Result:** all host contacts of kernel and loader are in one place and have names. Commits in small packages per kernel module, so pulling in upstream stays manageable.

### P3: C toolchain next to Open Watcom

- `goc` backend for GCC/Clang (next to `COM_WATCOM` etc. in `Tools/goc`).
  **Started 2026-11-11:** `goc -cg` (`COM_GCC`) emits object resources as tables with compile-time chunk handles, unrelocated optrs in resource data and resource numbers from the `.gp` file (`Tools/gpres`). `ClassStruct` points to its method tables (`Port32/ABI.md` §4). The 16-bit backends are byte-identical. ctest `goc.resources` checks the tables on linux amd64/i686/arm64 and dos32; the target `goc_sdk` compiles 44 of 55 SDK_C samples (`cmake/GeosGoc.cmake`). Messages are sent through parameter structures (C99 compound literals) and per-method thunks (ABI.md §5), so dos32 moves to DJGPP gcc for the port. **Done 2026-11-11:** dos32 builds with DJGPP gcc 16 from crossdev (`cmake/toolchain-dos32-djgpp.cmake`; Gentoo packages `dev-embedded/djcrx` (DJGPP CVS libc) and `dev-embedded/cwsdpmi` (Gentoo overlay), plus a two-hunk gcc patch for `float.h`/`.bss`; the libc gets `struct timespec` for the libstdc++ of gcc 16, so C++ works too: iostream, exceptions and chrono tested on DOS in QEMU). The GHAL dos32 backend serves both compilers (DJGPP: `_go32` IRQ wrapper with the BIOS handler called through a simulated interrupt, CPU exceptions through libc signals, memory locked via `_crt0_startup_flags`). Every executable carries CWSDPMI (`Port32/tools/djgpp-bind.sh`). All 6 tests pass on real DOS in QEMU, `goc.resources` included. **Done 2026-11-11:** optrs in static data in code (GenControl feature lists, usability tables) are unrelocated constants resolved where used (`GOCR_RESOLVE`, `GeodeResolveOptrAt`; ABI.md §6); goc recognises static initializers by following the C structure of its output. **Done 2026-11-11:** objects of other files of the geode (`@extern`) in resource and static data: `goc -cg -x` exports chunk constants as macros, collected per geode in `<geode>_objs.h` (ABI.md §6.1). **Done 2026-11-11:** `ghal_module` loads geodes in the module format of the host: DXE3 (DJGPP's own, `dxe3gen`) on dos32, ELF shared objects on linux (amd64, i386, arm64, armhf) and later gonware (GHAL-Concept.md §4.4, `cmake/GeosGeode.cmake`); ctest `ghal.module` on all hosts, armhf build added (`cmake/toolchain-linux-armhf.cmake`). **Done 2026-11-11:** the `.gp` data is part of the module (`__geos_module`, `CInclude/geosmod.h`, written by `Tools/gpres/gpgeode.c`; ABI.md §7); the 45 `goc_sdk` samples build as geodes on every host (ELF, DXE3 on dos32), and ctest `geode.hello` loads Hello and checks its data against `hello.gp`. Geodes use GEOS's C library headers (`CInclude/Ansi`).
- `uic` → C data instead of `.rdef`.
  **Started 2026-11-24:** `uic -g` writes goc source (`Tools/uic/outgoc.c`, `cmake/GeosUic.cmake`, ABI.md section 6.2); uic and uicpp are built by the CMake build. First user: Motif's `cmainManager.ui` (the document control's menu, tool box, strings and icons), which replaces the copy written by hand. The dialogs of the document control (`cmainUIDocOperations.goc`, eight more resources of the same `.ui`) followed the same day. Then `OLDocumentGroupClass` (`cmainAppDocumentControl.goc`) with `IACPGetDocumentID`, and IACP itself (`Library/User/IACP/iacpMain.goc`, `iacpConnect.goc`: servers, documents, connections, messages, launching a server), which the document needs; then `GenApplicationClass` as the IACP server of its token (`genAppCommonIACP.asm`, with Lazarus); then `OLDocumentClass` itself, first part (`cmainDocumentCommon.goc`, `cmainDocDialog.goc`, `cmainDocPhysical.goc`, `cmainDocumentNew.goc`, `cmainDocumentMisc.goc`): new, open, save, close, state; then save as, revert and import/export (`cmainDocumentMisc.goc`), and what is done to a document now and then (`cmainDocObscure.goc`: notes, rename, type, password, quick backup, empty and default document, copy to, move to). Done 2026-11-25: the dialog of a full disk (`cmainDocLowDisk.goc`), on the kernel's file change notification (`File/fileNotify.c`, ABI.md section 13a); `uic -g` writes hand-made moniker lists. The sound in order (dependencies first): the stream driver (done 2026-11-25: `Driver/Stream/stream.c`, ABI.md section 7.8, ctest `driver.stream`), the sound library `Library/Sound` in C (done 2026-11-25: ABI.md section 13aa, ctest `library.sound` with a test driver; timers started from interrupt code, section 11), GHAL audio with a PipeWire backend on Linux (done 2026-11-25: `ghal_audio`, `GHAL_IRQ_AUDIO`, GHAL-Concept.md section 4.8, ctests `ghal.audio`, `ghal.audio.pipewire`, silent) and the host sound driver (done 2026-11-25: `hostsnd.geo`, `Driver/Sound/Host`, 16 FM voices with the Sound Blaster's instruments by `Tools/sbigen` and 2 DACs, ABI.md section 7.9, ctest `driver.hostsnd`; later perhaps a PipeWire driver of its own with PipeWire's links), then the UI's sounds (done 2026-11-25: `User/userUtils.goc`, the standard sounds, `sound.geo` loaded at the UI's attach, the asm's beeps back in the UI and Motif, ABI.md section 13x, ctest `library.ui.boot`; `test_hostsnd play` plays a demo on the speakers by hand). Compared with the 16-bit build (`uiref-cmp.sh` 12, 13): "save changes?" the same; the dialog of a full disk has the help trigger now (dialogs with a help context), its triggers are as wide as their text (the original's width is the 16-bit uic's misreading, ABI.md); the first trigger has the focus ring as in the original (done 2026-11-25: modal window priorities and layers, `MAEF_MODAL`, the system told of system modal windows, `UIApplicationClass` with the system as the UI's parent object); open: the help a help trigger brings up (help library). Done 2026-11-26: `cspecCUAS.ui` (window menus, standard monikers, the pictures of window buttons, pin, user levels, help and standard dialogs, with `cspecFile.ui`'s `StandardDialogUI`, `FileSelectorUI` and `StringsUI`) by `uic -g`: labels in gstrings, Esp conditions, `-N` for vardata the code adds (ctest `uic.goc.gstring`); no picture or template of Motif is written by hand any more, `uimkr2goc.py` is gone. Open: chunks of structures, data monikers, the other `.ui` files as their classes get to C (`uiMain.ui` with the help library: its `HelpControl` objects).
- Build tools are C programs under `Tools/` (they are to run on DOS as well, where there is no Python). Done 2026-11-24: the generators of the CMake build (gpres, gpgeode, kexports, localgen, kmapgen, papergen, symtabgen, dmdevinfo2c, psdevinfo2c, asmchars2c, epsfonts2c) are C89 programs with nothing but the C library, each with the output of the Python script it replaced; the build runs no Python. Python remains for tests and checks (vmcheck, geostree, check_ref, ghal_inventory).
- `geosport.h`: types, `_far` / `_pascal` empty, 64-bit clean `CInclude/`. First as a check: CInclude compiles with `-m64 -Wall`.
  **Started 2026-11-11:** decisions in `Port32/ABI.md`: no binary compatibility with 16-bit GEOS, 32-bit handles and 64-bit optr on every host, dos32 stays **data-compatible** with DOS16 files. `CInclude/geosport.h` behind `GEOS_PORT32` in `geos.h` (16-bit build unchanged per `geocmp.py`). ctest `cinclude.geosport` checks the type widths on linux amd64/i686/arm64 and dos32; the target `cinclude_port32` compiles 81 of 114 `CInclude/*.h` warning-free on their own.
- **Geode format:** ELF shared object plus a load format derived from `.gp` (exports, protocol numbers). Specification + prototype loader as a host-side test.
- Build system: CMake (see P0). The asm variants use pmake for now; work item: move them under CMake as well (esp/glue/goc/uic as custom commands or a CMake language of their own), so that there is **one** build system in the end.

**Result:** a GOC sample app (`Appl/SDK_C/*`) compiles for `linux` (without running); geodes in the host's module format (ELF, DXE3 on dos32) load in the test.

### P4: Runtime kernel in C

Ordered by dependency, each with host-side tests under `linux`:

1. Heap (32-bit handles, blocks do not move), LMem (chunks still move within a block), Initfile, Local
   **Started 2026-11-11:** handle table and memory block API (`Library/Kernel/Heap/heapHandle.c`, `heapHigh.c`, `Sys/sysError.c`; ABI.md §8), ctest `kernel.heap` on all hosts. Threads, scheduler, semaphores and thread locks on the new `ghal_ctx` (`Thread/threadThread.c`, `threadSem.c`; ABI.md §9), ctest `kernel.thread` on all hosts. LMem heaps (`LMem/lmemCode.c`, resource blocks from `GocResource`; ABI.md §10), ctest `kernel.lmem`. Chunk, element and name arrays (ABI.md §10), ctest `kernel.carray`; `goc -cg` counts `@chunkArray` elements. Timer (`Timer/timerList.c`, `timerInt.c`; ABI.md §11): timers, `TimerSleep`, the 60 Hz interrupt, time slices and CPU usage aging with soft preemption; ctest `kernel.timer`. Events, queues and messages (`Geodes/geodesEvent.c`, `Object/objectClass.c`; ABI.md §12): routing like `ObjMessage`, remote calls, message flags, master parts and variant superclasses; `goc -cg` packs object base structures; ctest `kernel.msg` with goc-made classes. The object system (`Object/objectMeta.c`, `objectProcess.c`, `objectUtils.c`, `objectVarData.c`, `objectReloc.c`; ABI.md §13): `MetaClass` and `ProcessClass` in C, `ObjInstantiate`, variable data, relocation, freeing objects and blocks; master parts and variable data aligned to 8 (`goc -cg` too); ctest `kernel.obj`. Composites (`objectComposite.c`, `objectLinkable.c`): add, remove, move, find, process children, `CObjSendToChildren`, `ObjLinkFindParent`. GCN lists (`LMem/lmemGCNList.c`): system lists, lists in blocks, status events, relocation, `MSG_META_GCN_LIST_*`. Detach and quit (`objectShutdown.c`): `ObjInitDetach`/`IncDetach`/`EnableDetach`, acks, quit over the active list, process detach. The geode loader (`Geodes/geodesLoad.c`, `geodesLibrary.c`, `geodesAccess.c`; ABI.md §7.1): `GeodeLoad` on `ghal_module`, imports by name from the kernel's export table (`Tools/kexports`) and the libraries, protocol checks, core block, resources, library entries, the process thread with `MSG_META_ATTACH`, freeing on the last thread's exit; ctest `kernel.geode` with a library and a process geode. optrs in chunks that are not objects: `goc -cg` writes a shadow of such a chunk, and the loader relocates where the two differ (ABI.md §4). Duplicating resources (`Object/objectDup.c`): `ObjDuplicateResource` from the module data, references within the template to the copy (`OLMBH_resource`), the saved-block list, `ObjSaveBlock`, `ObjFreeDuplicate`. `ghal_fs` (POSIX, DOS via the C library), ctest `ghal.fs` on all hosts. The file API on it (`File/filePath.c`, `fileOpenClose.c`, `fileIO.c`, `fileFile.c`; ABI.md §13a): standard paths with the DOS16 layout, current paths per thread, open/create/read/write/seek/truncate/close, duplicated handles, date and time, attributes, rename, directories, `ThreadGetError`; ctest `kernel.file`. VM files (`VMem/vmemBlkManip.c`, `vmemHeader.c`, `vmemHigh.c`, `vmemChain.c`; ABI.md §13b) in the DOS16 format on every host, checked by `Port32/tools/vmcheck.py` (sound for all 823 `.sym` files of the tools) and against a tools-written file; ctests `kernel.vm`, `kernel.vm.format`. GEOS files (`Driver/IFS/HostFS`, `File/fileFile.c`, `fileIO.c`; ABI.md §13c): the DOS16 `GeosFileHeader` in the file on every host, extended attributes, VM files of type `GFT_VM`, DOS 8.3 names with `@DIRNAME.000` on dos32 and long names elsewhere, either layout readable on every host, `Port32/tools/geostree.py` to convert trees; ctests `kernel.file.geos`, `tools.geostree`. LMem blocks in VM files in the DOS16 LMem layout, converted on read and write (ABI.md §13b), `VMSetReloc`, `VMSetExecThread`, `VMAllocLMem`; huge arrays in the DOS16 structure (`VMem/vmemHugeArray.c`, ABI.md §13b), chains of them copied and compared; object blocks in VM files unrelocated completely, classes as exported entries (ABI.md §13d); `vmcheck.py` checks LMem blocks too; ctests `kernel.vm`, `kernel.geode`. The state file (`Object/objectFile.c`; ABI.md §13e): `ObjAssocVMFile`, `ObjDisassocVMFile`, `ObjCloseVMFile`, extra block, protocol check, `CompactObjBlock` and `MergeObjBlock`; restored at once instead of on the first lock; kernel export numbers from `geos.gp`; ctest `kernel.geode` saves and restores `kgapp`. The FSD layer (`FSD/fsdDrive.c`, `Drive/driveHigh.c`, `Disk/diskHigh.c`; ABI.md §13f): file system drivers as tables of C functions after `DR_FS_*` (`CInclude/Internal/fsDriver.h`), drives, disks, paths with drive names; the file API resolves a path to a disk and calls its driver; HostFS (`Driver/IFS/HostFS/hostfsDriver.c`) is that driver on `ghal_fs` for the top directory (drive `C`); `ghal_fs_space`; ctest `kernel.file` checks drives and disks. `FileEnum` (`File/fileEnum.c`; ABI.md §13g) over `DR_FS_FILE_ENUM`: standard return types, match attributes, search flags, wildcard and caller callbacks, skip and real skip counts, the standard subdirectories of a standard path; ctest `kernel.fileenum` with long and DOS names. `FileCopy`/`FileMove` (ABI.md §13a) through the drivers, between disks too; ctest `kernel.file` with a second HostFS drive. The init file (`Initfile/initfileLow.c`, `initfileConstruct.c`, `initfileHigh.c`; ABI.md §13h): geos.ini and its `[paths] ini` chain, read on first use, all reading, writing and deleting routines, sections, data, commit, save/revert, grab/release; ctest `kernel.initfile`. The HostFS name layout from `[system] primaryFSD` (`FSD/fsdInit.c`; ABI.md §13c), as DOS16 chose MSLF. Standard paths spread over several directories by `[paths]` (`File/filePath.c`; ABI.md §13a): the places of a path, `FileLocate`, `FileOpOnPath`, `FileEnum` over all places; ctest `kernel.stdpath` with a second drive. Geode files: `GeodeLoad` reads the file, libraries come from `SP_SYSTEM` (ABI.md §7.1). The boot in C (`Boot/bootInit.c`, the program `Loader/main.c`; ABI.md §13i): the top, the primary FSD with drives from `[hostfs] drives`, `[paths]`, the UI from `[ui] generic`, the process of the command tail, `KernelRun`; ctest `kernel.boot`. Drivers (`Geodes/geodesDriver.c`, `CInclude/geosdriver.h`; ABI.md §7.2): C strategy routines with the registers in a structure, `DriverTable` in `__geos_module`, `DR_INIT`/`DR_EXIT`, system drivers, `GeodeUseDriver`(`PermName`) and `GeodeUseLibrary`(`PermName`) by file name and by permanent name; ctest `kernel.geode` with the driver `kgdrv`. The shutdown (`Sys/sysMisc.c`, `Boot/bootBoot.c`; ABI.md §13i): `SysShutdown` with the confirmation over `GCNSLT_SHUTDOWN_CONTROL`, `EndGeos` (drivers, files, system drivers), exit flags and reason out of `KernelRun`, `GEOS_ACT.IVE` and `SCF_CRASHED`, `SysGetConfig`; ctest `kernel.shutdown`. `ghal_display` (GHAL-Concept.md 4.7): X11 window or full screen, a null surface elsewhere, `Port32/tools/geos-xserver.sh` for a screen of its own (Xvfb, Xvnc); ctest `ghal.display`. `ghal_input` (GHAL-Concept.md 4.7): keyboard and pointer as HID usage events, a queue with the interrupt source `GHAL_IRQ_INPUT`, X11 input; ctest `ghal.input`. The keyboard driver (`Driver/Keyboard`, C beside the asm; ABI.md §7.3): HID events of `ghal_input` become set-1 scan codes to the output (`MSG_IM_KBD_SCAN`), `DR_KBD_XLATE_SCAN` ports the asm translation on the keyboard maps (C from `kmap*.def` by `Tools/kmapgen`, all 28 SBCS maps), the `[keyboard]` options; geodes `kbd.geo` and `kbde_gr.geo`; the boot loads `[keyboard] driver` (`LoadKeyboardDriver`); geodes may import `memcpy`/`memmove`/`memset`/`memcmp` from the kernel; ctest `driver.keyboard`. The input manager (`Library/Kernel/IM`, ABI.md §13j): the thread with `IMClass`, the monitor chain, pointer combination (moves, buttons, double press, drags, wheel), `ImConstrainMouse`, the screen limits, the output (`ImGrabInput`), the routines of `geos.gp`; the keyboard driver is its monitor at `ML_DRIVER`; ctests `kernel.im`, `driver.keyboard`. The mouse drivers (`Driver/Mouse`, ABI.md §7.4): `mouseCommon.c` beside `mouseCommon.asm`, the host pointer `Driver/Mouse/Host` (`hostmse.geo`) on `ghal_input`; ctest `driver.mouse`. The video drivers (`Driver/Video`, ABI.md §7.5): `VidCom/*.c` beside `vidcom*.asm` (strategy, exclusive, clipped rectangles, lines, polylines, dashes, polygons, regions, GETBITS/PUTBITS/PUTLINE/MOVBITS, PUTSTRING, the XOR region), the host display `Driver/Video/Host` (`hostvid.geo`) on `ghal_display` with its pointer; `CInclude/Internal/window.h`, `gstate.h`, `videoDr.h`; `WinValClipLine` in `Library/Kernel/Win`; ctest `driver.video`. The graphics system (`Library/Kernel/Graphics`, ABI.md §13k): region arithmetic (`graphicsRegion.c`, `CInclude/Internal/grWinInt.h`); ctest `kernel.region`. Graphics states (`graphicsState.c`, `graphicsGetState.c`, `graphicsColor.c`, `graphicsTables.c`): create, destroy, save and restore, colors with palette mapping, draw masks, line, area and text attributes; ctest `kernel.gstate`. Fixed point math and transformations (`graphicsMath.c`, `graphicsTransformUtils.c`, `graphicsTransform.c`, `graphicsUtils.c`): bit-exact products, quotients, square root, sine tables; translation, scale, rotation, set/apply/save/restore/default matrices, a window's composed matrix, transforming both ways, the pen position; ctest `kernel.transform`. The window system (`Library/Kernel/Win/*.c`, ABI.md §13l): opening and closing, the tree with layers and priorities, regions and validation, washing out and exposures, updates, the drawing mask, invalidation, moving, resizing, priority, information, window transformations; ctest `kernel.win`. Drawing (`Graphics/graphicsOutput.c`, `graphicsLine.c`, ABI.md §13m): `EnterGraphics` with the window, rectangles, points, frames, lines through the video driver; filled polygons (scan converted to a region), polylines, fat lines with ends and joins, dashes (`graphicsPolygon.c`, `graphicsPolyline.c`, `graphicsFatLine.c`, `graphicsLineStyles.c`); ellipses with the conic scan converter, arcs and rounded rectangles (`graphicsEllipse.c`, `graphicsArc.c`, `graphicsArcLow.c`, `graphicsCalcEllipse.c`, `graphicsCalcConic.c`, `graphicsRoundedRect.c`); regions and the window's bounds, mask tests and invalidation (`graphicsRegion.c`, `graphicsWin.c`); bitmaps unscaled, scaled and rotated, in slices, PackBits, palettes, converted for devices of fewer colors, LZG, huge bitmaps, images (`GrDrawImage`), bitmaps to draw into (`graphicsBitmapCreate.c`, the memory video driver `Driver/Video/Dumb/VidMem`), and `GrBitBlt` (`graphicsRaster.c`); `WinScroll` (`winWindows.c`); ctest `kernel.draw` on the host display. Fonts and text (`graphicsInit.c`, `graphicsChars.c`, `graphicsFont.c`, `graphicsTextMetrics.c`, `graphicsText.c`, `CInclude/Internal/fontDr.h`, `Driver/Video/VidCom/vidcomChars.c`; ABI.md §13n): the DOS16 font files read and converted at the boot, the default font, fonts in use per GState with substitution, widths, metrics, kerning, `GrDrawText` with underline and strike-through through `DR_VID_PUTSTRING`; ctest `kernel.draw` with Berkeley. Font drivers (`graphicsFontDriver.c`, `Driver/Font/TrueType/Main/mainManager.c`; ABI.md §13o): `[system] font` loaded at the boot, `DR_FONT_*` with `DriverRegs`, characters built when drawn; the TrueType driver `truetype.geo` with FreeType 1 and the adapter on 32-bit longs, the render pool aligned for 64-bit hosts, `-funsigned-char`; EC checks, `CFatalError`, Bezier curves in the kernel; ctest `kernel.draw` with Cooper Black. Graphics strings (`graphicsString.c`, `graphicsStringStore.c`, `graphicsStringMisc.c`; ABI.md §13p): the DOS16 elements stored by every `Gr*` routine with one, in chunks, huge arrays, files with the metafile header and (read only) memory, `GrLoadGStringPtr` for `GST_PTR`; playing, partial playing, parsing, copying, element access; ctest `kernel.draw`. Paths (`graphicsPath.c`; ABI.md §13q): defined through a `GST_PATH` graphics string, kept in the GState, combined by replace, union and intersection, filled as regions by the fill rule, stroked, bounds; clip rectangles and clip paths in the window mask; path and clip regions, point tests, `GrGetPath`; rounded rectangles, 3-point arcs and text (outlines from the font driver) in paths; ctest `kernel.draw`. Patterns (`graphicsPattern.c`; ABI.md §13r): system and custom hatches, tiled bitmaps, for figures, text and paths, through a clip path; ctest `kernel.draw`. Masked windows (`WCF_MASKED`, `WCF_DRAW_MASK`): the 50% checker in the C VidCom, the mask washed black; ctest `kernel.draw`. Bounds of graphics strings (`graphicsString.c`; ABI.md §13p): the elements' extent in page coordinates through the path walker, back through the starting transformation; ctest `kernel.draw`. Save under areas (`Driver/Video/VidCom/vidcomUnder.c`, `Library/Kernel/Win/winCreDest.c`, `winWindows.c`, `winIndividual.c`; ABI.md §7.5, §13l): pixels saved and restored by the C VidCom, collision checks, given up as the asm does, the restored part not exposed; ctests `driver.video`, `kernel.draw`. Bitmaps in paths as the rectangles they cover (`graphicsRaster.c`); ctest `kernel.draw`. Geode private data (`Geodes/geodesPriv.c`; ABI.md §7.1); ctest `kernel.geode`. The window under the pointer (`Win/winNotification.c`, `winGeode.c`, `IM/imPtr.c`; ABI.md §13j, §13l): `WinMovePtr` from the input manager, `MSG_META_WIN_CHANGE` and `WinChangeAck`, raw universe enters and leaves, implied window changes, pointer images per level (`ImSetPtrImage`, `WinSetPtrImage`, the geode's), `ImSetPtrWin`, the window variables of geodes; ctests `kernel.win`, `kernel.geode`, `kernel.obj`. Text fields (`GrDrawTextField` in `graphicsText.c`, a C style callback; `GR_DRAW_TEXT_FIELD` recorded, read, played, bounded and in paths; ABI.md §13n, §13p); ctest `kernel.draw`. The input queue flush (`MSG_META_OBJ_FLUSH_INPUT_QUEUE`, `ObjStartQueueFlush` in `Object/objectMeta.c`; ABI.md §13): freeing objects, blocks and windows waits for it; `WinClose` and `WinSetInfo` hold the window until `MSG_META_WIN_DEC_REF_COUNT`; ctests `kernel.win`, `kernel.obj`. `WinForEach`, `WinRealizePalette` (ABI.md §13l); the palette routines (`GrCreatePalette`, `GrSetPalette`, `GrSetPaletteEntry`, `GrGetPalette`, `GrDestroyPalette` in `graphicsColor.c`; ABI.md §13k), in graphics strings too; ctests `kernel.win`, `kernel.draw`. The `*_PTR` and `*_OPTR` graphics string elements, resolved when played (ABI.md §13p); ctest `kernel.draw`. `ImSetPtrFlags`/`ImGetPtrFlags` (`IM/imPtr.c`; ABI.md §13j); ctest `kernel.win`. The screen saver, `SysEnableAPO`/`SysDisableAPO` (`IM/imScreenSaver.c`; ABI.md §13j); `ImBumpMouse`, the move/resize xor (`ImStartMoveResize`, `ImStopMoveResize`); ctest `kernel.im`. Paths defined while writing a graphics string go into it (`GrEndPath`, ABI.md §13q); ctest `kernel.draw`. Bitmap slices in graphics strings (`GSE_BITMAP_SLICE`, ABI.md §13p); ctest `kernel.draw`. The memory video driver's palette functions on the bitmap's palette (ABI.md §7.5); ctest `kernel.draw`. Localization (`Library/Kernel/Local`, ABI.md §13s): character classes, case, lengths, dictionary order, DOS code pages, quotes, number and currency formats, measurement system, numbers and distances as text, dates and times (formatting, parsing, time zone, normalizing), `LocalInit` with `[localization]` of geos.ini; the tables and strings made of the asm by `Tools/localgen`; ctest `kernel.local`. The database manager (`Library/Kernel/DBase`, ABI.md §13t): groups, items, item blocks and the ungrouped groups in the DOS16 format of the file, DB items in VM chains, `vmcheck.py` checks databases (all 2217 files of the repository sound); ctests `kernel.db`, `kernel.db.format`, `kernel.db.format16` with DOS16 files. Date and time, set on the host through the new GAPI layer (`Port32/GAPI-Concept.md`, `Gapi/`; on Linux systemd-timedated over GEOS's own D-Bus client, logs to the journal in the `session` role; reboot and power off at the end of a shutdown through logind or, on DOS, the keyboard controller and APM; the host's printers and print jobs through our own IPP client to CUPS, and the CUPS port driver `Driver/Stream/Cups` for the spooler; ctests `gapi.time`, `gapi.dbus`, `gapi.print`, `driver.cups`; the export side of the PostScript translation library `eps.geo` in C beside the asm, for the PostScript printer driver, with text (the printer's fonts by the asm's font maps, made by `epsfonts2c`), with bitmaps (monochrome, grey, color, slices, PackBits) and the outlines of fonts the printer lacks as Type 3 fonts from the font driver, without huge bitmaps yet, ABI.md §13v, ctest `library.eps` with Ghostscript where installed; the PostScript printer driver `pscript.geo` in C beside the asm with the common printer driver code of `PrintCom` (strategy, info, stream, job, page, the PDL escapes, 109 devices generated from the asm by `psdevinfo2c`), ABI.md §7.6, ctest `driver.pscript`; the print spooler `spool.geo` in C beside the asm (the queues and their threads, PDL printing with the document's place on the paper, the file, custom and nothing ports, the printers of the ini file, spool files, the state file of a detach and the restart from it, the host's CUPS printers in the printer list, the page sizes of `libPaper` (tables from `libTables.asm` by `papergen`) with the host's default paper, the text modes' font mapping and translation tables (`libDriver`, tables by `symtabgen`), printing in the graphics modes swath by swath through bitmaps of the memory video driver, which the boot loads, and in the text modes as style runs taken out of the page; the library is complete but for the UI, errors are logged) with the file stream driver `filestr.geo`, ABI.md §13w, ctest `library.spool` printing two-page jobs through `pscript.geo` to files and to the CUPS stand-in, and across a detach; the dot matrix code of `PrintCom` in C (buffers, swaths, the three resolutions with their interleaving, rotation, cursor, page, job, text, styles, color) and the Epson 9-pin driver `epson9.geo` with tables by `dmdevinfo2c`, ABI.md §7.6, printed by `library.spool` in all three resolutions and in draft text, its ESC/P decoded back into dots and text; the Epson 24-pin driver `epson24.geo` (60, 180 and 360 dpi), printed by `library.spool` in all three resolutions; the first PCL driver, HP DeskJet `deskjet.geo` (the PCL parts of `PrintCom`: 1/300" cursor, resident fonts, raster lines uncompressed or TIFF PackBits; symbol set lists and conditionals in `dmdevinfo2c`), ctest `driver.deskjet` decoding its PCL back into dots and text; the LaserJet driver `pcl4.geo` (copies, duplex, the devices' PJL and PPDS entry and exit codes, rasters whole or as runs by the printer's memory, the text in soft fonts the font driver draws and downloads, `GrCharMetrics` in the kernel), ctest `driver.pcl4` decoding the soft fonts too; the other Epson style drivers `epmx9`, `eplx9`, `eprx9`, `bchip9`, `diconix9`, `star9`, `grpr9` (9-pin), `nec24`, `epshi24` (24-pin, 360 dpi) and `epson48` (48-pin), the IBM style drivers `prop9`, `propx24`, `ppds24` and `canon48`, `oki9`, `citoh9` and `tosh24` with protocols of their own (control codes by `ctlcodes2c.py`), ctests `driver.<name>` decoding their ESC/P dialects and the Okidata, C.Itoh and Toshiba protocols; the color DeskJets `dj500c` (CMY, PaintJet XL300 with PJL) and `mercury` (KCMY), a PCL raster plane a color, on CMYK and CMY swaths the memory video driver now draws (each ink in its clustered pattern, undercolor removal), ctests `driver.dj500c`, `driver.mercury` checking the planes; the Canon BJC raster mode `canonbjc` (monochrome, CMY, CMYK; `canonrgb` needs Canon's `rgb2cmyk` library, not in the repository) and the HP QuietJet `quietjet`, ctests `driver.canonbjc`, `driver.quietjet`; the Canon CaPSL lasers `lbp` (copies, paper, absolute cursor, scalable fonts, bands as raster images of their live bytes), ctest `driver.lbp` decoding its control sequences; the text only `dumb` and `diablo` (ctests `driver.dumb`, `driver.diablo`); with them every printer driver that the 16-bit build makes is in C (not `canonrgb`, commented out there too; `escp2`, `iwriter9`, `gemini9`, `nike56`, `red64` and `psb` are not built upstream); the swaths dithered with the clustered patterns of the memory video driver) or kept as an offset, real-time timers (`Timer/timerMisc.c`; ABI.md §11); shared and exclusive memory locks, thread-private words; `SysGetInfo`, `SysStatistics`, `SysNotify`, exit flags, `UtilHex32ToAscii`/`UtilAsciiToHex32`, geode references (ABI.md §8, §9, §13u); ctests `kernel.timer`, `kernel.thread`, `kernel.sys`, `kernel.geode`. Full paths (`FileConstructFullPath`, `FileParseStandardPath`, `FileResolveStandardPath`), temporary files, record locks kept by the kernel, `FileOpenAndRead`, all extended attributes and copying them (ABI.md §13a); ctests `kernel.stdpath`, `kernel.file`, `kernel.file.geos`. `DiskSave`/`DiskRestore` in the DOS16 `FSSavedDisk` layout, made-up names for disks without one (ABI.md §13f). Links (`File/fileLink.c`, ABI.md §13a, §13c): HostFS keeps them as the DOS driver did, records in `@DIRNAME.000`; the kernel follows them on every path, `FileCreateLink`, `FileReadLink`, extra data, `FileConstructActualPath`; ctest `kernel.link` with long and DOS names. `FileComparePaths`, `FileAdd/DeleteStandardPathDirectory`, `FileGetCurrentPathIDs`; ctests `kernel.link`, `kernel.stdpath`. Text bounds (`GrGetTextBounds`), right to left text, the video exclusive, `GrGetInfo`, `GrSetVMFile` (ABI.md §13n); ctest `kernel.draw`. VM backup mode (`VMSave`, `VMRevert`, `VMSaveAs`, the DOS16 DUP/BACKUP/ZOMBIE entries), `VMDiscardDirtyBlocks`, `VMGrabExclusive`, the update counter (ABI.md §13b); ctests `kernel.vm`, `kernel.vm.format`. Subsystem notifications (`SysSendNotification`, `SysHookNotification`, ABI.md §13u); the host power driver `hostpwr.geo` on `gapi_power_status`, loaded from `[system] power` at boot, and the screen saver's `DR_POWER_LONG_TERM_IDLE` (ABI.md §7.7); ctest `driver.power`. The memory drivers have no place in Port32; the mouse and screen video driver are the UI's to load, as in DOS16. The UI library `ui.geo` (`Library/User`, ABI.md §13x): `VisClass`, `VisCompClass` and `VisEmptyClass` in C beside the asm (opening and closing branches, the update along the invalid and path bits, the win group's update now or queued, the update region, exposure and drawing of the children, geometry without the manager, the gadget exclusive, mouse events to the child under the point, input grabs, classed events up the tree, monikers), the Vis routines in C in `visC.goh`; the geometry manager (`Vis/visCompGeometry.goc`: `VisCompRecalcSize`, `VisCompPosition`, both sizing passes, wrapping, the justifications, centering, minimum sizes, spacing and margins); the Flow routines (`User/userFlowUtils.goc`: basic and hierarchical grabs, the target at a level, classed events, `FlowDestroyMessage`), with `ObjGetMessageParams` and `MetaClass`'s `MSG_META_GET_TARGET_AT_TARGET_LEVEL` in the kernel; `VisContentClass` (`Vis/visContentClass.goc`: the view's window, size, origin and scale, mouse events to implied, active and passive grabs in small or large coordinates, the keyboard grab, focus and target below the content, input held up in a queue), with `QueuePeekLastMessage` and `ObjSetMessageParams` in the kernel; `FlowTranslatePassiveButton` and `FlowCheckKbdShortcut` (`User/userFlowMisc.goc`) on the keyboard driver's `DR_KBD_CHECK_SHORTCUT` (`KbdCheckShortcut`, `IsCharOnKey` in C); ctests `library.ui.vis`, `driver.keyboard`. `FlowClass` (`User/userFlowInput.goc`: the input manager's events as the UI's mouse functions to the implied or active geode, the window system's pointer messages, the keyboard grab with the thread's priority, the system modal geode, input held up) and the input map of `userMain.asm` (`User/userMain.goc`, set up by the library entry); the wheel's parameters as goc has them (`ImWheelParams`); ctest `library.ui.flow`. `GenClass` (`Gen/genClassBuild.goc`, `genClassCommon.goc`, `genClassMisc.goc`, `genUtils.goc`; the tree, usable and enabled, monikers, the accelerator, hints, queries and classed events) with the specific part of `VisClass` (`Vis/visSpec.goc`: building and unbuilding branches, a win group shown by `MSG_META_UPDATE_WINDOW`) and the specific UI library loaded by `[ui] specific` through its `SPIR_*` build routines (`CInclude/Internal/specUI.h`), `GenApplicationClass` so far only resolving; ctest `library.ui.gen` with a specific UI of the test. `GenSystemClass`, `GenScreenClass` and `GenFieldClass` (`Gen/genSystem.goc`, `genScreen.goc`, `genField.goc`: the system object with `UserCallSystem` and `TO_SYS_*`, the screens and the display type, the fields' options, applications, processes and detach), ctest `library.ui.system`. `GenProcessClass` (`Proc/procClass.goc`) and the life of `GenApplicationClass` (startup on the field, attach, detach, close, shutdown, the quit levels, state files: a detach saves the application, a launch restores it; no IACP yet), the parent process told of a process's exit in the kernel; ctest `library.ui.app` with an application launched, quit, detached, saved to a state file and restored from it, and restarted by the field from its restart list; the field's default launcher; `MSG_GEN_BRANCH_REPLACE_PARAMS`; Motif's window list; `OLPopoutClass` (popouts and the menu bar's); the reply bar on tiny screens. The UI as a process (`UserClass` in `User/userMain.goc`, `userScreen.goc`, `userUtils.goc`, `UI/uiMain.goc`): the flow object, the specific UI, the system, the screens on the extended video driver of `[screen 0]`, its own application and field, the mouse driver, the system field, `[ui] execOnStartup`; `UserLoadApplication`; the exits of the applications' processes (the field makes the UI their parent: `HandleModifyOwner` on a geode); the detach from the system object down; the kernel's `BootLoadUI` tells the UI it is the system's (a UI loaded as a library has no process); ctest `library.ui.app` boots the UI. Next: the specific UI.
2. Thread/Sem/Timer on `ghal_ctx` / `ghal_time` (GEOS scheduler + kernel lock)
3. Object (message dispatch with C signatures, 32-bit message numbers), Geodes (`GeodeLoad` on `ghal_module`: DXE3 on dos32, ELF on linux/gonware)
4. VMem (new file format), File API, FSD + HostFS driver on `ghal_fs`

**Result:** a GEOS kernel without graphics runs under `linux` as a process, loads geodes, sends messages, reads and writes VM files. Everything is covered by tests.

### P5: Host `dos32`

- GHAL core `dos32` (HDPMI32/HX): memory, scheduler with context switch, IRQ stubs, DOS lock. Reuse the structure of GPMI/Loader32.
- Drivers to C/32-bit:
  - video: VESA LFB from `VGAlike` / `VidCom`
  - keyboard, mouse (PS/2, serial)
  - IFS/DOS with LFN
  - HostFS for Basebox
- Startup, `geos.ini`, system directory.

**Result:** the kernel from P4 runs under DOS (FreeDOS + HDPMI32, QEMU and real hardware) with a test display. **From here on DOS is the reference platform in the C branch as well.**

**Milestone "presentable":** from here on the upstream issue can be created (see way of working), at the latest after P6 with the first C desktop.

### P6: Graphics, windows, UI, text

- Kernel `Graphics` / `Win` / `IM` (~130 k lines of asm) → C, plus the generic FB video driver on `ghal_display` and the software renderer.
- `Library/User` (~169 k) → C.
- `SpecUI/CommonUI` + Motif (~295 k) → C. Other SpecUIs later.
  **Started 2026-11-18:** `motif.geo` in C (ABI.md §13y): initialization, color and display scheme, pointer images, `OLSystemClass`, `OLScreenClass`, `OLFieldClass`; ctest `library.ui.motif` shows a field in its background color on the host display. `OLApplicationClass` (`CUtils/copenApp*.goc`: input object, exclusives, busy and input states, keyboard accelerators, gadget timer), checked by `library.ui.motif`. The UI's `GenInteractionClass`, `GenDisplayClass`, `GenPrimaryClass` and size hints (`library.ui.gen`); `OLCtrlClass` (`CComp/copenCtrl*.goc`: hints, spacing, margins, sizes, frame and moniker), checked by `library.ui.motif`. `OLWinClass` (`CWin/cwinClassCommon*.goc`, `cwinExcl.goc`, `cwinGeometry.goc`, Motif `Win/winDraw.goc`: position and size, build, window, header, drawing, exclusives, close), checked by `library.ui.motif`. `OLMenuedWinClass`, `OLBaseWinClass`, `OLGadgetAreaClass`, `OLTitleGroupClass` and `OLBuildPrimary` (a GenPrimary's window: gadget area, title bar groups, maximized, minimized), checked by `library.ui.motif`. `OLPopupWinClass`, `OLDialogWinClass`, `OLReplyBarClass` and `OLBuildInteraction` (dialogs: initiate, dismiss, reply bar), checked by `library.ui.motif`. The UI's `GenTriggerClass`, `OLButtonClass` and `OLBuildTrigger` (buttons: drawing, size, mouse, activation, the moniker code), checked by `library.ui.motif`. The standard triggers of dialogs (`StandardMonikers` in goc) and the button that brings a dialog up. `OLMenuBarClass`, `OLMenuWinClass` and `OLMenuButtonClass` (menus: the menu bar, opening, stay up mode, closing). The menu marks; the mouse in a window (`cwinPtr`: its grab, moving and resizing). Keyboard navigation (`VisNavigateCommon`, `MSG_SPEC_NAVIGATE`) and the keyboard in windows and menus (`cwinClassMisc`: Alt to the menu bar, arrows, Tab, Escape; sub menus by right and left); mnemonics (`VisCheckMnemonic`, the menu bar's). Moniker lists (`VisFindMoniker`, `MSG_GEN_FIND_MONIKER`, `MSG_GEN_APPLICATION_FIND_MONIKER`; goc -cg lays out gstring monikers as C does). The window icon (`OLWinIconClass`, `OLWinGlyphDisplayClass`: minimized, restored). The UI boots with `[ui] specific = motif` (`library.ui.boot`). The document windows (`GenDisplayGroupClass`, `OLDisplayGroupClass`, `OLDisplayWinClass`: full sized, overlapping, tiled, selected, Ctrl+F6, the menus of the display with the target). Menu separators (`OLMenuItemGroupClass`) and the File menu's Exit. The system menu (`cwinClassCUAS.goc`: the copied menu, its button and icons in the title bar; pictures generated by `Port32/tools/uimkr2goc.py`), moniker lists reduced when built. The pushpin (pinned menus with their system menu), the menu scrollers (Motif has no cascading sub menus: `_CASCADING_MENUS` is FALSE). The UI's item groups (`GenItemGroupClass`, `GenItemClass`, `GenBooleanGroupClass`, `GenBooleanClass`). Their specific side (`OLItemGroupClass`, `OLItemClass`, `OLCheckedItemClass`: radio groups and check boxes; selection by mouse and keyboard, intermediate mode, extended selection); popup lists (`HINT_ITEM_GROUP_MINIMIZE_SIZE`: the list in a popup, its button showing the selection). The UI's views (`GenViewClass`: generic data, linked views; `GenContentClass`) and the value (`GenValueClass`), checked by `library.ui.gen`. Motif's scrollbar (`OLScrollbarClass`, `OLBuildValue`: arrows, page areas, the thumb dragged; Motif's drawing tables), checked by `library.ui.boot`. The view's specific side (`OLPaneClass`, `OLBuildPane`: areas and scrollbars round the window, its geometry, scrolling, the window, the mouse to the content) and the generic content (`OLContentClass`, `OLBuildContent`), checked by `library.ui.boot`. Scrolling lists (`OLScrollListClass`, `OLScrollableItemClass`: the list in a view of its own, scrolling by items, paging), checked by `library.ui.boot`. The dynamic list (`GenDynamicListClass`: items made by the list, monikers from the application, moved when scrolling), checked by `library.ui.boot`. The boot test boots from a GEOS top with Berkeley (`KernelBoot`): the monikers have their text. The glyph (`GenGlyphClass`, `OLGlyphDisplayClass`: labels and separators), checked by `library.ui.boot`. The text library has begun (`Library/Text`, `text.geo`, ABI 13z): `VisTextClass` with the small text storage, text references, the replacement, the selection as offsets, the single character attribute, (ctest `library.text`); the kernel measures fields (`GrTextObjCalc`, `GrTextPosition`), the object has its paragraph attribute, lines (word wrap, tabs, justification) and draws them: a text object is on the screen in `library.ui.boot`, with its cursor and selection, the focus, the keyboard (Motif's key bindings) and the mouse; it answers the sizes the geometry asks for. `GenTextClass` and Motif's `OLTextClass` on it (ABI.md §13y): a text field with its moniker, in a frame, edited, applied by Enter; a text to show, wrapped, growing with its text. The character filters (`Text/textFilter.goc`); a one line text scrolls sideways (`Text/textScrollOneLine.goc`). `GenGadget` (`OLGadgetClass`, `OLGadgetCompClass`), the default focus of a window (`HINT_DEFAULT_FOCUS`), `UserDoDialog`, `UserCreateDialog` and `UserDestroyDialog`. Order (2026-11-24): the port itself first, GeoBird later. The standard dialogs (`UserStandardDialog`, `MSG_GEN_APPLICATION_DO_STANDARD_DIALOG`; Motif's `CUtils/copenAppMisc.goc`). The spin gadget (`OLSpinGadgetClass`, `OLValueClass`: a `GenValue` with its value as text and two arrows). The screens are compared with the original 16-bit build (`Port32/tools/uiref-cmp.sh`, ABI.md §13y): menu centers and keyboard accelerators in menus, groups in menus, the system font of text objects, the gadget area beside a display group. The second round of the comparison (menus moved off their buttons, `[uiFeatures]`, the single border of system icons, the scrollbar's xor elevator): the windows of all variants are the same pixel for pixel but for a trigger in a gadget composite, kept different on purpose. The slider (`OLSliderClass`; `HINT_VALUE_ANALOG_DISPLAY`: sliders, gauges, minimum and maximum, hash marks), the same pixels as the original. The paths of a generic object (`genPathUtils.goc`: `MSG_GEN_PATH_SET`, saved disks) and the file selector's generic side (`GenFileSelectorClass`). The file selector's specific side (`OLFileSelectorClass`: the path and drive popups, the document button, the list with icons), the same pixels as the original. The base of the controllers (`GenControlClass`: generated UI and tools, features, GCN lists), checked by `library.ui.boot`. The tool group (`GenToolGroupClass`) and the generic side of the document control (`GenDocumentControlClass`, `GenDocumentGroupClass`, `GenDocumentClass`). Motif's document control, part 1 (`CMain/cmainUIDocumentControl.goc`: `OLDocumentControlClass` with the File menu's entries and the tools, enabled by the target document's state; `library.ui.boot` steps 80-81, comparison variant 11 equal to the original). `goc -cg` passes a structure at `ss:bp` in the event (ABI.md §5). Next: the document control's dialogs (`cmainUIDocOperations.asm`), the document group, the document; a view for long text; the drive names per host (ABI.md §13f) when needed.
- `Library/Text` (~149 k) → C.
  **Started 2026-11-18** (ABI.md §13z): small objects: storage, the
  replacement, selection, lines, drawing, single attributes, filters.
  2026-11-26: character attribute runs (`TextAttr/taRunLow.goc` and beside): runs and
  elements in the object's block, changes of a range, the insertion
  token, the runs moved by a replacement; paragraph attribute runs and
  the messages that change paragraph attributes; the selection shown
  (`textOutput.goc`: a one line object scrolls, the others ask their
  view, `MSG_VIS_TEXT_SHOW_SELECTION`); the notifications for the
  controllers (`taNotify.goc`: select state, attributes, selection,
  counts, search, spell, cursor position, the null status of a lost
  target); overstrike mode and smart quotes; scrolling a view by lines
  and pages; paragraph borders and backgrounds; tab lines and
  leaders; ctest
  `library.text`. 2026-11-27: the UI's clipboard (`User/userTransfer.goc`,
  ABI.md §13ab), `library.text` step 21; the text of large objects
  (`VisLargeTextClass`, huge arrays) and all kinds of text references,
  step 22; cut, copy and paste of text (`TextTrans/`, `pasteable`),
  step 23; the attribute runs of large objects and of a transfer
  (huge arrays, elements in VM blocks, `taRunTrans.goc`), step 24;
  the lines of large objects in a huge array and their regions
  (display modes, lines flowing from region to region, regions added
  and given up, drawing per region), step 25; style sheets on the
  styles library (`Library/Styles`, ABI.md §13ac; `taStyle*.goc`,
  `UI/uiTextStyleSheet.goc`: define, redefine, apply, return to base,
  delete, describe, save and recall, the style and style sheet
  notifications), step 26; undo (`TextUndo/`, the `GenProcessClass`
  undo chains of `procUndo.goc`: replacements, typing, attribute
  changes undone and redone; suspension, one chain; ignored actions),
  steps 27 to 36.
  The style sheet controllers (`StyleSheetControlClass` of the styles
  library, `TextStyleSheetControlClass`): ctest `library.ui.boot`
  steps 329 to 332 (notified by the target text, a style defined and
  applied by the controller).
  The paragraph and character controllers (2026-11-28: text style,
  font attributes, justification, paragraph spacing, line spacing,
  default tabs, margins, paragraph attributes, drop cap, hyphenation;
  `UI/ui*.goc`, their UI by uic -g; the missing char attribute
  messages of `taAttr.goc`, the notifications of an attribute change):
  ctest `library.ui.boot` steps 333 to 336 (the lists show the
  selection, bold, centered and a margin by the controllers, the lists
  after the notification, plain).
  The font, point size, border, tab and text count controllers
  (2026-11-28; the UI's `UserCreateItem`, `UserAddItemToGroup`,
  `UserGetInitFileCategory` for the font lists): ctest
  `library.ui.boot` steps 337 to 356 (numbered size entries, a size
  from the list and larger; the font lists with Cooper Black, a font
  shown in the lists and the sample; a simple border and a shadow;
  the counts and a recount; a right tab applied, all cleared).
  The ruler library (2026-11-29; `Library/Ruler`: VisRulerClass with
  its drawing, grid, guides and constraints, RulerContentClass,
  RulerViewClass, the type, grid, guide, guide create and ruler show
  controllers): ctest `library.ruler` (rulers drawn into bitmaps: the
  ticks of inches and centimeters at two scales, the origin, a
  vertical ruler; the grid drawn and snapped to; guides added,
  selected, drawn, snapped to, deleted; constraints and a mouse
  position ruled) and `library.ui.boot` steps 357 to 360 (the
  controllers show a ruler's state and change it).
  The text ruler (2026-11-29; `Library/Text/Ruler`: TextRulerClass,
  the text ruler controller): ctest `library.ruler` steps 9 to 11 (the
  margins, tabs, default tabs and the selected tab's arrow drawn; tabs
  set, moved, cleared, copied and the margins moved with the mouse;
  the rounding to ruler marks) and `library.ui.boot` steps 361 to 364.
  Quick transfer, first the UI (2026-11-29; `User/userQuick.goc`,
  VisContent's and VisClass's end of a move or copy, ABI.md section
  13ab): ctest `library.ui.vis` steps 15 and 16; the views'
  wandering grab: `library.ui.boot` steps 365 and 366; the text's
  full mouse (`tslMethodMouse.goc`: the large messages, selection
  types) and its quick transfer (`ttQuick.goc`): steps 367 to 369.
  Widows, orphans, lines kept together, column and section breaks
  over a large object's regions (`Text/textCalcObject.goc`): ctest
  `library.text` step 37. The color library (2026-11-29;
  `Library/Color`, ColorSelectorClass and the other color dialog,
  ABI.md section 13ae): `library.ui.boot` steps 370 to 373; the
  text's color controllers (character, character background,
  paragraph background, border): steps 374 to 376. Graphics in the
  text (`Library/Text/TextGraphic`, the graphic runs, a field split at
  its graphics, their undo and transfer, a gstring pasted,
  VisTextFormatNumber, ABI.md section 13af): ctest `library.text`
  steps 38 to 45. Types (`TextAttr/taType.goc`, `taName.goc`: the
  name array, type runs, hyperlinks and contexts set, got, followed,
  cleared, the type notification, types copied and pasted with their
  names, names defined, renamed, deleted, the name lists; ABI.md
  section 13ag): steps 46 to 49. The text help controller
  (`Library/Text/UI/uiHelp.goc`, TextHelpControlClass: contexts and
  files defined, contexts and hyperlinks set; ABI.md section 13ah):
  `library.ui.boot` steps 377 to 380. Search and replace
  (`Library/Text/TextSearchSp`: TextSearchInString,
  TextSearchInHugeArray, the text object's search and replace
  messages; ABI.md section 13ai): ctest `library.text` steps 50 to 52.
  The search and replace controller (`Library/Text/UI/uiSearchReplace.goc`,
  SearchReplaceControlClass with its special characters, and
  NoGraphicsTextClass; ABI.md section 13aj): `library.ui.boot` steps
  381 to 385. Extended styles drawn (background color, boxed and button
  text) and column and section breaks
  (`Library/Text/TextLine/tlCommonDrawExtendedStyles.goc`; ABI.md
  section 13ak): ctest `library.text` step 53. Control characters
  drawn (TM_DRAW_CONTROL_CHARS: the video driver's signs, the line's
  end and a field's tab; ABI.md section 13al): ctest `library.text`
  step 54.
- **Spell library.** The engine is upstream's OpenSpellGEOS (decided
  with the user 2026-12-02: on every build, as in the 16-bit one; from
  2026-11-30 to then it was Hunspell, libhyphen and MyThes through GAPI;
  those services are gone).
  Upstream's 16-bit library had no engine until 2026-11 (#1247, #1249,
  #1306): its calls into the licensed H-M engine were commented out.
  - The engine is plain C (`Library/Spell/Open/spellopen.c` with its
    `.inc` files), built as it is; Port32 guards only the packed asm
    structures (`icgeos.inc`: the ICBuff; `openht.inc`: the IHBuff and
    EtCtrl, whose C forms are `IH/ihbuff.h` and `ET/etctrl.h`) and the
    size of SpellResult and SpellTask in its ICBuff (C enums here).
  - Its data are the product's OLX2 files in USERDATA\DICTS
    (`Tools/build/product/bbxensem/Userdata/dicts`: EN_US, EN_GB, DE_DE;
    `.DCT` dictionary, `.HYP` hyphenation, `.THS` thesaurus; the file of
    `[text] dictionary`, EN_US.DCT by default, the others of its stem).
    The user dictionary is USERDATA\DICTS\OPENUSER.USR.
  - The callers are ported after upstream's asm: ICS (`icsThread.goc`,
    `spell.goc`, `geos_asmcalls.goc`: OpenUserNotify's SP-11 to SP-14
    notices), IH (`ihCalls.goc`: IHhyp, SLcnv, the bit map of the
    points), ET (`thes.goc`: et_load, et, et_close, the parsers of et's
    strings), the user dictionary editor (no second box after SP-11).
  - Tests: `library.spell` and `library.ui.boot.spell`/`.thes` on the
    product's EN_US and DE_DE data (copied beside the tests);
    `library.spell.engine` runs upstream's own test of the engine
    (`Open/test_icgeos.test`).
- **Interim stubs** (started 2026-11-25): every "Port32: not yet" whose
  dependency is ported since gets filled in after the asm, with its own
  ctest check. Done: the load error of the startup applications, the
  beep of an unwanted press, classed events TO_SYS_*, the click that
  raises a geode, the default field, the next window, the menus in
  stay up mode released, the system menu's accelerators, a dialog's
  command through its standard trigger, a slider's delayed drag hint,
  a pane's margins on CGA, the primaries restored when the application
  is chosen as a task, the display of a document, a focused button as
  the default action, the menu bar in the header of a maximized window
  (with uiref variant 14), the primaries' icons after a new
  application moniker, a click into a modal dialog (the mouse was not
  let in), a sub menu's separators, a text's lines after a new
  character attribute, default monikers (user levels, help), moniker
  lists given to built objects, a primary's help trigger and File
  menu, moving and resizing a window by the keyboard (the system
  menu's Move and Size; VisClass passes the mouse queries up as the
  asm did; ctest `library.ui.boot` steps 393 to 396). Waiting
  (dependency not in C): the task bar, the
  express menu (and its tool area in a header), discarding a popup's
  block (the kernel does not load a discarded resource again).
  The other pictures of `CommonUI/CArt` (file selector, document
  dialogs, keyboard and character tables, help navigation, ISUI and
  color variants) come in with the parts that use them, by uic -g of
  their `.ui` files like those of `cspecCUAS.ui`.
- The pictures of the libraries' `Art` directories are made at build
  time by cvtpcx of their PCX files (`geos_cvtpcx`, `geos_art`,
  `cmake/GeosCvtpcx.cmake`; ctest `library.art.*` against the files
  checked in). Not made yet, so the CMake build uses the files checked
  in (each directory's CMakeLists.txt names them): those written or
  edited by hand, those whose PCX file is missing (`Navigate`,
  `Bitmap` tools, `Preffax`, `Preffax2`, `Prefint`, `PrefPM`,
  `Prefsock`, `Prefuic`; `Prefpag/prefmgr.pcx` was spoilt by an RCS
  `$Id$`), and a few cvtpcx does not give the same (`ConView`
  turn page, `CvtTool`, `GrObj` line attributes, `Bitmap` rectangle).
- Hook up the FreeType driver (already C).

**Result:** **first GEOS desktop in C, under `dos32` and `linux` (SDL3).** `Appl/SDK_C` samples run.

### P7: Host `linux` complete

- Display: SDL3 → fbdev → X11.
- Input → HID usages, HostFS with xattrs, sockets (host socket driver modelled on `HstTCPIP`), audio, printing via CUPS.

**Result:** GEOS as a normal Linux program on amd64, i386, arm64 and armhf.

### P8: Components and applications

- Components: GrObj, Spreadsheet, Chart, Math (rest), Parse, Spline, Impex.
- Rebuild the GOC apps (~0.83 M lines, including Breadbox).
- Translate or replace the asm apps: FileMgr, GeoWrite, Calendar …
- The web browser, GeoBird (direction, 2026-11-20): Ladybird's engine
  with a GEOS front end. A native GEOS app (GOC/C) is the shell: the address
  bar, back and forward, bookmarks, tabs and menus as Gen objects, the
  page in a GenView/VisContent drawn from the bitmap WebContent shares,
  input, scrolling and the view's size passed to it. The Ladybird
  processes (WebContent, RequestServer, ImageDecoder) are host
  processes, not geodes, started through GAPI and spoken to over
  Ladybird's own IPC; TLS is theirs. Ladybird is an external dependency
  (BSD-2), built beside the tree, not copied into it. Hosts: `linux`
  first, then `gonware` (it needs processes, threads, shared memory,
  sockets, a C++ runtime and Skia there); not `dos32`, where Breadbox's
  WebMagick (HTML 4, `Library/Breadbox/Html4Par`, `UrlDrv`) remains the
  browser. The shell needs the text objects, GenView/VisContent and
  dialogs first. Also the browser of the minimal server GEOS on
  GonWare.

### P8a: GEOS as a Linux desktop environment (after the port)

Direction (2026-12-12). This comes only once the port is finished.
Until then the rule "a difference from the 16-bit original is a port
bug" holds. This step is the one **intended** deviation from the
original:

- **Host settings in the Preferences and the Setup.** Make the GHAL
  backends choosable:
  - the display: X11, SDL3, fbdev; the screen and the mode;
  - the pointer and the keyboard: which device, through evdev or X11;
  - the sound device.

  The GHAL properties and the UI tools (Prefvid, Prefmous, Prefsnd,
  Setup …) are extended so that this is configured where GEOS's own
  video, mouse and sound drivers are configured on DOS. The settings
  are written to the ini file and read by GHAL.
- **Running Linux programs.** GEOS starts host programs (from GeoManager
  and the Express menu), through GAPI, and shows them as tasks.
- **Desktop integration.** This covers the rest of what a session needs:
  - sessions and login;
  - the host's files, devices and network;
  - the clipboard with the host.
- **A matching look for Linux programs.** GTK and KDE (Qt) themes close
  to GEOS's Motif look, so that host programs fit beside GEOS ones.
- **The Linux standards, nothing of our own.**
  - Sound through PipeWire.
  - Privileged actions through polkit, or whatever is the standard by
    then.
  - The systemd services (timedated, logind, localed) through D-Bus, as
    GAPI already does for the time and the power.

  This is a larger extension, planned only once the port is done.

**Result:** GEOS can be the desktop of a Linux system. On DOS nothing
changes.

### P9: Host `win32` / `win64`

- GHAL core for Windows: Win32 threads, `VirtualAlloc`, Winsock, display via DIB or SDL3, HostFS with NTFS streams.
- Mind LLP64 (GHAL concept, build rules).

### P10: Host `gonware`

- See `GonDesk-GEOS-on-GonWare.md`. Requires Ring 3 in GonWare (its phase 6).

---

## 3. Order of magnitude

| Phase | Scope |
|---|---|
| P0–P3 | Infrastructure and toolchain. Months, not years. Most of it is already useful for the 16-bit code. |
| P4–P6 | ~0.75 M lines of asm up to the desktop. Several person-years. |
| P7–P10 | Hosts and apps. Hosts are small once the GHAL stands. The asm apps are the big remainder (10+ person-years in total for the full build-out). |

The pilot gave a ratio of about 1.9 : 1 for asm code to C. Most of the time goes into clarifying semantics, not typing.

---

## 4. Risks

| Risk | Mitigation |
|---|---|
| **Drifting apart from upstream** (the PM branch moves fast) | work on the PM branch, pull in upstream regularly, small commits, keep changes to upstream files minimal (new code in separate directories) |
| Upstream changes things we build on (e.g. GPMI, Loader32) | inventory script (P2) in the fork's CI, so new host contacts from upstream show up immediately |
| Toolchain (old OW, 64-bit Linux bugs) | C port with GCC/Clang in parallel; the OW chain stays untouched apart from upstream fixes |
| `swat` vs. gdb | keep `swat` for the DOS variants; gdb for hosted systems; align symbol formats later |
| Size (3.7 M lines of asm) | order by value (kernel → UI → text → GOC apps); asm apps last or replaced |
| Semantic errors while translating | every ported part with host-side tests, compared against the 16-bit original where it makes sense (as in the Math pilot) |
| License | everything Apache 2.0; no GPL parts in GEOS code (relevant e.g. for HX parts and helper libraries) |

---

## 5. Next concrete steps

1. ~~Confirm that two clean builds via `geosbuild.sh` are identical under `geocmp.py`.~~ Done 2026-11-10: two clean builds, 2356 files, 0 changed. The manifest is kept as `Port32/reference/pm-baseline.json`; every P2 step must pass `geocmp.py compare --code Port32/reference/pm-baseline.json Installed` (strict mode without `--code` when no source lines move) (refresh it only on intended output changes).
2. Review the PM branch (GPMI, `Loader32`, kernel changes, HostFS) and record the result here.
3. Start S0 with `INT_OFF`/`INT_ON`: new `Include/Internal/ghal.def`, route kernel `Timer` and `Sys` through it, verify byte-identical output. **Started 2026-11-10:** `Include/Internal/ghal.def` (dos backend) has `GHAL_IntOff`/`GHAL_IntOn` (now behind `INT_OFF`/`INT_ON`), `GHAL_PicEoi`, `GHAL_TimerRead`, `GHAL_TimerWrite` and `GHAL_TimerReset`; all 8253/8259 accesses of the PC kernel `Timer` go through them. A clean build has identical `.geo`/`.exe`/`.com`/`.vm` (`geocmp.py compare --code`); only `.sym`/`.ldf` of geodes that include `interrup.def` differ (debug info: new include file, moved source lines). The inventory does not count `ghal.def`. Second step (same day): `GHAL_DosCall` replaces every `int 21h` in the kernel (51), `Loader` (57) and `Loader32` (47); `Loader`/`Loader32` include `ghal.def` from `main.asm`. Code again identical. The remaining kernel `dos_int21` hits are calls of `FileInt21`/`SysCallDOS`, which issue `GHAL_DosCall` themselves. Note: pmake does not track the includes of `Loader/*/loader.asm`; delete the objects in `Installed/Loader*/*` before checking a loader change. Third step (same day): one macro per host service (`GHAL_VideoBios`, `GHAL_DiskBios`, `GHAL_SysBios`, `GHAL_KbdBios`, `GHAL_BootstrapBios`, `GHAL_ClockBios`, `GHAL_DosAbsRead`/`Write`, `GHAL_MultiplexCall`, `GHAL_EmsCall`), applied by `Port32/tools/ghal_route_int.py` (code lines only) to 85 sites in kernel and loaders. Code identical again; the loader video files are all part of the built VGA loader, so every changed file is covered. The kernel and loaders now have no direct BIOS, EMS, multiplex or other DOS interrupts left. Open: port I/O (`Loader` 94, mostly video detection; `Sys` 38; kernel 17; `Thread` 6), RTC accesses in `timerMisc.asm` (GULLIVER only), `SysLockBIOS`, IRQ vectors, and GPMI/DPMI in `Loader32` and the kernel heap. These need GHAL interfaces with real semantics (memory, selectors, IRQs, video probe) rather than a one-to-one macro. **Fixed 2026-11-10 in GHAL-Concept.md 4.6:** GPMI is the pm16 backend of `ghal_mem`/`ghal_irq`/`ghal_fault` (mapping table per GPMI call); port I/O of the handheld/XIP variants is not ported; the active PC accesses (PIC in-service register, NMI status) now go through `GHAL_PicReadIsr` and `GHAL_NmiStatusAT/XT`, code identical. **Done 2026-11-10:** `CInclude/ghal.h` (API 1: `ghal_mem`, `ghal_time`, `ghal_crit`, `ghal_hostlock`, `ghal_irq`, `ghal_fault`, `ghal_log`, `ghal_exit`, `ghal_caps`) and the POSIX backend `Ghal/Posix/ghal_posix.c` (everything except `ghal_irq`/`ghal_fault`, which return `GHAL_ERR_UNSUPPORTED`); test `ghal.core` passes on x86-64, i686 and under ASan/UBSan. **Done 2026-11-10:** POSIX `ghal_irq` (`GHAL_IRQ_TICK` from a host thread with absolute deadlines; handlers run inside `ghal_crit`) and `ghal_fault` (signals on an alternate stack; kind, address and pc on x86-64/i386/arm64/armhf); tests stable in 40 repeated runs and produce no core dumps. **Done 2026-11-10:** dos32 backend `Ghal/Dos32/ghal_dos32.c` (Open Watcom 386, DOS/32A, toolchain `cmake/toolchain-dos32-watcom.cmake`): `ghal_mem` on the extender's C heap (protection accepted, not enforced: DPMI 0.9), `ghal_time` from BIOS ticks plus the 8253 counter in mode 2 (sub-tick resolution), `ghal_crit` as nested `cli`/`sti`, `GHAL_IRQ_TICK` on IRQ0 with the PIT reprogrammed and the BIOS chained at 18.2 Hz. The tests are split: `test_ghal_core.c` runs on every host (ctest `ghal.core`; under dos32 headless in DOSBox-X via `Port32/tools/dosrun.sh`, 20 of 20 runs pass), `test_ghal_posix.c` keeps the POSIX-only parts. Since then also on real MS-DOS 7.1 in QEMU (`dosrun.sh` engines `qemu` and `qemu-hd`; the base image with HIMEM, EMM386 and mouse driver is built unattended by `Port32/tools/mkdosbase.sh` into `Local/`): 15 of 15 runs pass with KVM and with TCG. **2026-11-11:** dos32 `ghal_fault` through DPMI exception handlers (0203h; the stub sends the faulting context on to a trampoline, so the C handler may `longjmp`; no fault address under DPMI 0.9); test `ghal.dos32` (divide, invalid selector, invalid opcode, `int 3`) passes in DOSBox-X, QEMU with bare DOS and QEMU with the full DOS image, 10 of 10 runs each. **2026-11-11:** the float pilot runs on `double` (see P1); it builds and passes under dos32 as well. Open for dos32: a run on real hardware.
4. Define how upstream is pulled in (P0).
5. Align the Math pilot with #1239 (location, invocation). Done for the number format: GEOS-80 software float, not `double` (2026-12-05).
6. GEOS32 on real DOS: **2026-11-11** `vga16` sets VESA modes without the host interface again (desktop at 1024×768 in QEMU, reference run in DOSBox-X too). Open: a run on real hardware, and a check of the kernel fixes in pcgeos-basebox (host interface). Candidates for the showcase issue upstream (draft first, confirm before posting).
7. **What is left (2026-12-12):** `Port32/Port-Inventory.md` compares the 16-bit reference tree with what Port32 builds: 58 applications, 80 libraries, 27 drivers and 26 keyboard layouts are still missing, some of them obsolete by design (swap, task switchers, coprocessor libraries). It also lists the partial ports (`Port32: no …`) and the proposed order: games base, Impex translators, conview, the dos32 system gaps, networking, Term, the internet apps.

---

## Appendix: Reviewed issues/PRs related to the port

**Open:**

- #665 (protected mode)
- #1210 (Loader32 diagnostics)
- #672, #960 (16-bit variant)
- #1239 (host-side tests)
- #983 (newer OW)
- #117, #55, #85, #16 (building on Linux)
- #72 (ia16-gcc)
- #149 / PR #176, #1050, PR #1246 (host TCP / HostIf)
- #1209 (XMS swap)
- #456 (CGA)
- #28, #162, #393, #168, #169, #177, #453, #1089 (glue/esp/Watcom)
- #224 (OW debug info)
- #421, #573, #306, #1074 (swat)

**Closed, as background:**

- #829 (Basebox interface)
- #89 / #90 (swat on Windows/Linux)
- #91 / #104 / #126 (swat via TCP/IPX/serial)
- PR #51 (toolchain on Linux)
- PR #686 / #688 (HostIf library)
- PR #1226 (handle leak, PM branch)
- PR #1140 (DOSBox detection in the kernel)
