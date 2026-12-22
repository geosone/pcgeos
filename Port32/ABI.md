# Port32 ABI: GEOS in C on 32/64-bit hosts

Decisions for the C port (plan phases P3/P4). They apply to every Port32
host: `linux`, `win32`/`win64`, `gonware` and `dos32`. The 16-bit build
(pmake, Esp, Open Watcom 16-bit, GEOS32/Loader32) is not affected: shared
headers switch on `GEOS_PORT32`, and that build stays byte-identical
(checked with `Port32/tools/geocmp.py`).

## 1. Compatibility (decided 2026-11-11)

- **No binary compatibility with 16-bit GEOS.** 16-bit geodes do not run on
  the C port; they are rebuilt from source. In memory, the port has its own
  ABI (below).
- **dos32 stays data-compatible with DOS16 GEOS.** On DOS, the port reads and
  writes the same files as 16-bit GEOS: documents and VM files, `geos.ini`,
  fonts, the directory layout of a GEOS installation, and DOS 8.3 names.
  Data is converted at the file boundary (load/store), never by sharing
  in-memory layouts with the file.
- **Other hosts may change formats** (e.g. long names, wider VM block
  handles), as long as dos32 keeps the DOS16 formats.
- **The DOS16 build stays intact.**
  - The C ports lie beside their asm files. The 16-bit build must not
    take them in.
  - `Tools/nmkmf` makes the 16-bit Makefiles and would take every `.c`
    file of a directory. A directory with C ports therefore has a file
    `mkmf.lst` that lists, one name a line, the files the DOS16 build
    takes; mkmf then reads only those.
  - A new asm file in such a directory must be added to its
    `mkmf.lst`.

## 2. Base types (`CInclude/geosport.h`)

`geos.h` includes `geosport.h` when `GEOS_PORT32` is defined.

| Type | Width | Note |
|---|---|---|
| `byte`/`sbyte`, `word`/`sword`, `dword`/`sdword` | 8/16/32 | fixed on every host (`dword` was `unsigned long`: 64 bit on LP64) |
| `wchar`, DBCS `TCHAR` | 16 | `wchar_t` is 32 bit on Linux, 16 on Windows: never used |
| `Boolean` | 16 | unchanged |
| `Handle` and all `*Handle` types | **32** | decided 2026-11-11 |
| `ChunkHandle` | 16 | offset in an LMem block |
| `optr` | **64** | `handle << 32 \| chunk` (`ConstructOptr`, `OptrToHandle`, `OptrToChunk`) |
| `Message` | 32 | |
| `NULL` | host's | `geos.h` no longer redefines it to `0` (a variadic `0` is no pointer on 64 bit) |

- There are no segments. `_far`, `_near`, `_pascal`, `_cdecl` and `_export`
  are empty. `PtrToSegment`, `SegmentOf` and `PtrToOffset` do not exist, so
  every use fails to compile and has to be rewritten.
- In memory, structures use the host's natural alignment. Packed on-disk
  structures are read only through accessors (`le16`/`le32`, `memcpy`); see
  `GHAL-Concept.md` §7.
- Error checking: the build defines `DO_ERROR_CHECKING` (the GEOS
  convention); `geos.h` derives `ERROR_CHECK` from it.

## 3. Checks

- `test_geosport` (ctest `cinclude.geosport`) checks the widths and the optr
  macros on every host, dos32 included.
- `cinclude_port32` (GCC/Clang hosts) compiles every header listed in
  `Port32/Tests/CInclude/cinclude_port32.txt` in its own translation unit, after
  `geos.h`, with `-Wall -Wextra -Werror`. At the start, 81 of the 114 `.h`
  files are listed. Most of the others are not self-contained: they need
  other headers included first. A few clash with the host C library: GEOS
  `math.h` against `<math.h>`, and `Ansi/ctype.h` against the built-ins.

## 4. Object resources: `goc -cg`

`goc -cg` is the backend of `goc` for flat hosts (GCC and Clang, C99;
see section 5). The 16-bit backends are unchanged: for every SDK sample, the
`-cw` output is byte-identical to before.

With segments, glue built each LMem resource from three segments: data,
handle table and header. A chunk handle was the address of the chunk's
entry in the handle segment, and `(optr)&Obj` was a far pointer relocated
to the resource handle. Without segments, `goc` does that work itself:

- **Chunk handles are compile-time constants.** Where a chunk is defined,
  `goc` emits `enum { __goc_ch_X = GOCR_CHUNK_HANDLE(<header>, <index>),
  __goc_rs_X = GOCR_RES_<RESOURCE> }`. The handle table follows the block
  header, rounded up to 4 bytes; in an object block, entry 0 is the flags
  chunk. Code (also in other files) gets `const ChunkHandle X` and
  `const word X_resid`.
- **Resource numbers come from the `.gp` file.** `Tools/gpres`
  numbers the resources the way glue does: first the `resource` lines in
  order, then any other resource the `.goc` files start. Numbering starts at 2:
  0 is the core block and 1 the fixed data.
- **optrs in resource data are unrelocated:** `GOCR_SOPTR(X)` puts the
  resource number with `GOCR_UNRELOCATED` set in the handle half. Object
  relocation replaces it with the resource handle when the block is loaded,
  as it already does for 16-bit object blocks. `process` as an output is
  `GOCR_PROCESS_OPTR`.
- **In code, `@X` is `GOCR_OPTR(X)`.** This combines the resource handle,
  which the geode loader writes to the geode's hidden
  `__goc_resource_handles[]`, with the chunk handle.
  `OptrToChunk(@X)` of an object in the same file becomes the constant
  `GOCR_SCHUNK(X)`, so static tables of chunk handles still work.
- **Each resource is described by tables:** `GocResource
  __goc_resource_<Name>` gives the number, the header and a `GocChunk` per
  chunk. A chunk can consist of two C objects: a chunk array or GCN list
  header and its elements, or a moniker and its text. Glue relied on the
  segment order to place them next to each other. Now the loader copies
  them one after the other into the LMem block.
- **optrs in chunks that are not objects** (moniker lists, GCN list
  elements, chunk data of any C type). Glue relocated these through the
  geode's relocation table. goc does not know the C layout of the data,
  but the compiler does. So goc writes such a chunk a second time, as
  its **shadow** (`__goc_sh_X`, `__goc_sh2_X` for the second object),
  with the same text but with `GOCR_SHADOW_MASK` defined as 0, so that
  the handle half of every unrelocated optr is 0 there.
  - `GocChunk` points to the shadows (`GC_shadow`, `GC_shadow2`).
  - Where data and shadow differ lies a handle to relocate: a run of
    differing bytes ends with the top byte of the handle, which holds
    `GOCR_UNRELOCATED`.
  - The loader relocates these after it has built the resources
    (`ObjRelocateResourceChunks`).
  - Only chunks whose data holds `GOCR_*SOPTR` get a shadow. goc
    captures the output of the chunk (`GccCaptureBegin`/`End`) and
    writes it again with the defined names renamed.
  - Checks: `goc.resources` checks the shadow of a moniker list and that
    chunks without optrs have none. `kernel.geode` checks the
    relocation (section 7.1).
- **A gstring moniker** is written as a byte array (its header, then the
  gstring). For goc -cg the header is `VisMonikerWithGString` as the C
  compiler lays it out: `VM_type`, a pad byte, `VM_width`, `VMWGS_height`
  (six bytes, `VMWGS_gString` = 6); the 16-bit output keeps its five.
- **A text moniker's hinted width** (`VM_width`, `CalcHintedWidth`)
  is 0 (measured when drawn) when the text has a control character
  (the `\1` a program replaces): goc read its width table out of
  bounds for one (for all outputs, the 16-bit one too).
- **`ClassStruct` points to its tables** (`Class_messages`,
  `Class_methods`, `Class_htypes`, `Class_relocMethod`). The tables no
  longer have to follow the structure in a class segment, and the reloc
  tables are pointers.
- An `@header` must come before the first chunk of its resource.

Checks: `goc.resources` (`Port32/Tests/Goc`) links a `.goc` file with
objects in two resources, monikers, a GCN list and a `process` destination.
It checks the tables on amd64, i686, arm64 and dos32 (DJGPP). The target `goc_sdk`
compiles 44 of the 55 SDK_C samples (`Port32/Tests/Geode/goc_sdk.txt`). In the
other samples, the application code needs porting: `NULL` used as a handle,
`PtrToSegment`, inline asm, and static optr tables in code.

A geode uses the C library of GEOS, not the host's: `geos_geode()` puts
`CInclude/Ansi` before the host headers, and the C functions are imports
like any other routine. `Ansi/ctype.h` declares the standard prototypes
under `GEOS_PORT32` (`int isalpha(int)`, ...), so it agrees with the
compiler's built-ins and with a host `<ctype.h>`; `string.h` takes the
host's `size_t`. The GEOS `stdio.h` works on GEOS files, so it stays GEOS
(open).

## 5. Sending messages

The 16-bit backends cast `CObjMessage` to a prototype with the message's
parameters, and the kernel takes them from the stack (Pascal convention,
MPD). In C on a flat host, that would be a call through the wrong
function type. Under `goc -cg`:

- **The sender passes the parameters as a structure that is built in
  place:** a C99 compound literal `&(struct {T1 _p0; T2 _p1;}){args}`. goc
  does not have to split the argument list, because the initialiser
  assigns the arguments in order and converts them like a prototype
  would. Array parameters become pointers.
- **The reply comes back through a buffer**, `&(R){0}`. Each kernel
  function returns that buffer, so `@call` stays an expression:
  `(*(R *) CObjMessageP(flags, dest, msg, params, size, reply, size))`.
  `@send` passes no buffer; `@record` gets an `EventHandle` as its reply.
- **Kernel entry points** (`object.h`): `CObjMessageP` for `@send`,
  `@call` and `@record` (and inside `CObjSendToChildren` for
  `@children`), `CObjCallSuperP` and `CMessageDispatchP`. The kernel
  copies `params` into the event when it queues a message, because it
  knows the size.
- **The receiver calls methods through thunks:** for every method of a
  class, goc emits `_goc_t_<Class>_<n>(pself, oself, message, params,
  reply)`. The thunk unpacks the structure and calls the method with its
  real prototype. `Class_methods` points to the thunks (`GocMethodThunk`).
  The method's prototype comes first, so `@extern method` works too.
- **A structure of the stack** (`MF_STACK`): a message whose only
  parameter is a pointer declared at `ss:bp` (`T *p = ss:bp`) has the
  structure itself as its parameter structure: the sender passes
  `(p), sizeof(T)`, the thunk hands the method `(T *) params`. A queued
  or recorded message so carries a copy, as in DOS16, and the sender's
  structure may go; a direct call works on the caller's structure, so
  the method can write results into it; a call to another thread works
  on the copy (nothing comes back). A null pointer queues zeroes. Code
  that passes such a message by hand (`CObjMessageP`, `GenCallParent`,
  ...) passes the structure and its size, not the pointer.
  - Not so with a second parameter (the return registers of
    `word *fileOrError = multipleax, DocumentCommonParams *params =
    ss:bp`): those pass the pointers, and are calls.
  - ctest `kernel.msg` sends, records and calls one of 84 bytes.
- `MM_BASED` methods get an ordinary `pself` because there are no
  segments.

Compound literals need C99. Open Watcom 386 lacks them, so **dos32 is
built with DJGPP gcc for the port** (decided 2026-11-11;
`cmake/toolchain-dos32-djgpp.cmake`). Open Watcom remains the compiler of
the 16-bit build. The older Watcom dos32 build
(`cmake/toolchain-dos32-watcom.cmake`) still builds GHAL, but it leaves
out `goc.resources`. It compiles with `-ei`: enums are ints as with gcc
(Watcom makes them as small as their values, which changes structures
such as `TimerDateAndTime`).

The DJGPP toolchain comes from crossdev (`i586-pc-msdosdjgpp`, gcc 16,
C and C++).
The C library is the DJGPP CVS state after 2.05, and gcc needs two DJGPP
fixes: `float.h` with `#include_next`, and `.bss` section flags. Every
executable gets CWSDPMI bound in (`cwsdstub.exe`,
`Port32/tools/djgpp-bind.sh`), so it runs on plain DOS without other
files.

Checks: `goc.resources` sends messages with scalar, structure and pointer
parameters. It covers `@call` with a reply, `@send`, `@record` +
`@dispatch` and `@callsuper`, through a minimal stand-in kernel in
`Goc/test_gocres.c`. It passes on linux amd64/i686/arm64 and on dos32
(DJGPP, real DOS in QEMU). The 44 SDK samples of `goc_sdk` compile with
the same scheme.

## 6. optrs in static data in code

Code has static tables of optrs, for example GenControl feature lists
(`{OptrToChunk(@X), @XName, 0}`) and `GenAppUsabilityTuple` lists. Glue
relocated them when the geode was loaded. Under `goc -cg`, an optr in
such a table must be a constant, so goc writes it **unrelocated**, the
same way as in resource data (§4): `GOCR_SOPTR(X)` holds the resource
number with `GOCR_UNRELOCATED` set, plus the chunk handle. The value is
resolved where it is used:

- **In the geode that holds the table**, `GOCR_RESOLVE(o)` uses the
  geode's own `__goc_resource_handles[]`. goc applies it to the
  destination of every `@send`/`@call` that is not already relocated, so
  `@send table[i]::MSG` works unchanged. For an optr that is already
  relocated, it changes nothing.
- **In another geode**, for example the UI library reading a controller's
  feature list, `GeodeResolveOptrAt(where, o)` is used (`geode.h`). The
  kernel finds the owning geode from the address `where` that the optr
  was read from.
- Entry 0 of `__goc_resource_handles` is the core block of the geode. For
  an application, this is also its process, which is how `process`
  (`GOCR_PROCESS_RES`) is resolved.

goc decides by context. It follows the C structure of its output: braces,
strings, comments and preprocessor lines. In the initializer of an object
with static storage (file scope or `static`), `@X` becomes
`GOCR_SOPTR(X)`. Everywhere else it remains `GOCR_OPTR(X)`, which is
relocated at once. Automatic variables therefore get relocated optrs.
Objects and chunks of other files of the geode (`@extern`) can be used
as well (§6.1). Anything else (`@X` that is not an object or chunk of
the geode) is a goc error in static data. In the SDK samples, 26 table
entries change form, and no other code does.

Checks: `goc.resources` covers a static optr, an optr table at file
scope, a feature-list structure that is `static` in a function, an
automatic optr, `GOCR_RESOLVE` including `process`, `GeodeResolveOptrAt`,
and `@send` to a table entry. The UICtrl and Levels samples no longer
fail on their tables, and Levels now compiles (`goc_sdk`: 45 samples).

### 6.1 Objects of other files (`@extern`)

A geode's objects are spread over several `.goc` files, and one file
refers to another's objects with `@extern object X;` (`chunk`,
`visMoniker`). In code that is `GOCR_OPTR(X)` with the `const` variables
`X` and `X_resid` of the defining file, which works across files at run
time. In resource data and static data in code the value must be a
constant, and C has no constants across translation units. Therefore:

- `goc -cg -x <file>` writes the chunk constants of every chunk the file
  defines as **macros**:
  `#define __goc_xch_X GOCR_CHUNK_HANDLE(<header type>, <n>)` and
  `#define __goc_xrs_X GOCR_RES_<RESOURCE>`. Macros are expanded only
  where they are used, so the header type need not be known when the
  file is read.
- goc is built from `Tools/goc` for the build host by the CMake build
  itself (`Tools/CMakeLists.txt`, a project of its own that
  `cmake/GeosHostTools.cmake` configures with the host's compiler, also
  when the port is cross compiled); `bin/goc` of the pmake build is only
  the 16-bit build's. `goc -y <file>` writes the files a `.goc` file
  reads with `@include` as a make dependency file, so a changed header
  runs goc again.
- `cmake/GeosGoc.cmake` collects these per geode in `<geode>_objs.h`
  (`cmake/GeosGocObjs.cmake`, rewritten only when it changes). Every C
  file of the geode includes it after `<geode>_res.h`.
- For a name declared with `@extern`, goc writes `GOCR_XSOPTR(X)` /
  `GOCR_XSCHUNK(X)` instead of `GOCR_SOPTR` / `GOCR_SCHUNK`, in instance
  data (links, composite, optr fields), GCN lists, chunk data, resource
  output and static initializers in code.

No load-time relocation by name is needed: resource numbers are fixed per
geode by `gpres`, chunk handles by the order of the chunks. The SDK
output does not change (none of its samples uses `@extern` in data). Of
the real multi-file geodes in `Appl` that goc can translate on Linux,
BbxBrow and Webbox use it (12 references), and all resolve. `goc.resources`
is now a geode of two files: `gocres2.goc` uses objects of `gocres.goc` in
an object tree, instance data, chunk data, a static table, `OptrToChunk`
in static data, code and `@send`.

### 6.2 `.ui` files: `uic -g`

uic's own output (`.rdef`, Esp) is of no use to the C port. `uic -g`
(`Tools/uic/outgoc.c`) writes what a `.ui` file defines as goc source
instead, resource by resource (`@start` ... `@end`), so goc -cg stays the
only program that lays out resources. CMake: `geos_uic()`
(`cmake/GeosUic.cmake`) makes `<name>.goc`, a file of the geode like its
own `.goc` files, and `<name>.goh` with an `@extern` line for everything
defined (`-x`); the files a `.ui` file includes are dependencies
(`uicpp -M`). uic and its preprocessor uicpp are host tools of the CMake
build (`Tools/uic`, `Tools/uicpp`). The geode gives a header that
`@include`s the classes (`-i`, for Motif `CMain/cmainManagerUI.goh`), as
the asm included the `.def` files before the `.rdef`. `-G <resource>`
(repeated) writes only these resources, while the classes of the others
are not in C yet.

- **Instance data by position.** uic knows a class's components from
  the `.uih` file, goc the instance variables from the `.goh` file, and
  the names differ (`moniker` / `GI_visMoniker`). The order is the same.
  uic writes a component as `__uic_<index>_<count>_<Class>Class = value;`
  and goc's scanner (`ScanUicField`) takes it as the index-th instance
  variable the class itself defines; `count` is the number uic knows, and
  goc gives an error if its class has another number (a `.uih` and a
  `.goh` that differ). An action is two variables (destination, message),
  the variant pointer of a variant class is component 0.
- **Classes whose C variables are not the components one by one**
  (`compMaps` in `outgoc.c`): Vis (`left top right bottom` are
  `VI_bounds`), GenView (`GVI_origin`, `GVI_docBounds`, `GVI_increment`,
  `GVI_scaleFactor`, `GVI_color` of two or four components each) and
  VisContent (the `.uih` has the grabs in pieces, C as structures; only
  the view, window, sizes, attributes and the passive grab lists can be
  set). For these uic names a C variable by its index in the map and
  writes the components of a structure as `{ a, b, ... }` with the
  defaults of those the object does not set; setting a component the
  map has no variable for is an error.
- **Values.** Bit fields and enumerated types are written as numbers
  (their names are Esp's). Expressions in strings (`"mask X or Y"`) are
  translated: `mask` dropped, `offset X` the chunk handle, `or`/`and`/
  `not`/`shl`/`shr`, `0ffh`, `<a, b>` as `{a, b}`.
- **Monikers.** A moniker written at the object is written at the object
  for goc (`= 'O', "Open";`, `= list { @A, @B }`), one with a name of its
  own as `@visMoniker`, before the objects of its resource.
- **Hints and vardata** with data: the Esp directives of the data
  (`word 1, 2`, `UN_OPTR X`, `lptr X`, `UN_DD XClass`) as a C
  initializer. `ATTR_GEN_TRIGGER_ACTION_DATA` of two or three words
  becomes `ATTR_GEN_TRIGGER_ACTION_TWO_WORDS` / `..._THREE_WORDS`.
- **gstrings and chunks of data** are arrays of bytes for goc:
  `word x` is `GOC_WORD(x)`, a `GS...` line the macro of `gstring.h`,
  `Bitmap <...>` the macro `Bitmap(...)`, another structure
  `GOC_<Type>(...)` (`GOC_CBitmap`, `GOC_RGBValue` in `gstring.h`).
  An `optr` to a chunk in there (the icons of the document control's
  dialogs draw a bitmap of another chunk, `GR_DRAW_BITMAP_OPTR`) is
  `GOC_SOPTR(chunk)`, the eight bytes of `GOCR_SOPTR(chunk)`; goc -cg
  writes the shadow of such a chunk as for any chunk with optrs
  (section 4), so the loader puts in the handle.
- **Chunk handles and sizes.** A component that is a chunk handle
  (`GTXI_text`) gets the bare name of its chunk (goc reads the
  `OptrToChunk(@X)` uic writes as `X`). The mnemonics `VMO_CANCEL`,
  `VMO_MNEMONIC_NOT_IN_MKR_TEXT` and `VMO_NO_MNEMONIC` are written as
  their numbers; `SpecWidth <a, b>`, `SpecHeight <>` and
  `SpecSizeSpec <>` in a hint as one word, and a size hint of two
  values gets its third (the count, 0).
- **Moniker lists made by hand** (`cmainLowDisk.ui`: a chunk of
  `VisMonikerListEntryType <...>` and `UN_OPTR Moniker` pairs) become a
  goc list, `@visMoniker Name = list { @A, ... }`, with an
  `@extern visMoniker` line for each moniker the file does not define;
  goc writes the type of an entry from its moniker, for one of another
  file of the geode the macro `__goc_xvt_<moniker>` that goc -cg -x
  writes beside `__goc_xch_`/`__goc_xrs_` (`<geode>_objs.h`).
- **Not yet** (uic stops with an error): chunks of a structure, data
  monikers, `hptr` values that are not null, localization instructions.

Checked on `cmainManager.ui`: the objects of the document control that
were written by hand before (`OLDocumentControlUI`, the tool box, the
strings, the tool icons) come out the same value for value, except what
the hand-written copy had left out (`SaveTrigger`'s `GI_attrs`, the
dialogs' icons), and the screen of `library.ui.boot` is the same pixel
for pixel.

## 7. Geodes as modules

A geode is a module in the host's format (`GHAL-Concept.md` §4.4: DXE3 on
dos32, ELF shared object on linux and gonware), loaded by `ghal_module`.
What glue put into the geode header from the `.gp` file is the exported
object `__geos_module` (`CInclude/geosmod.h`), written by
`Tools/gpres/gpgeode.c`:

- permanent name and extension (space padded), long name, token,
  attributes (`type`, computed as glue does: without `single` the geode
  is multi-launchable), protocol from the `.rev` file, `heapspace` (in
  paragraphs, `13k` = 832), `stack`, process class, `appobj` (an
  unrelocated optr, §4), `entry`;
- the release (`GM_release`, `GEOS_MODULE_VERSION` 3): the `.rev`
  file's first `R W.X.Y.Z` line with Z+1, as the 16-bit build's `grev
  neweng` gave glue (GeoDex: 6.0.0.1, as the DOS16 geode); 0.0.0.0
  without a `.rev` file;
- the libraries (`library x [noload [fixed]]`);
- the exported entries in `.gp` order with their names (`export x as y`,
  `publish`, `skip n`, `skip until n` as empty slots), so entry numbers
  stay those of the `.gp` file;
- the resource table indexed by resource number (`gpres`): the `RESF_*`
  flags of the `resource` lines exactly as glue computes them, and for
  LMem resources made by goc a pointer to their `GocResource`;
- `GM_resourceHandles`, the geode's `__goc_resource_handles[]`, which the
  kernel fills as it loads the resources.

`geos_geode(<name> GP <x.gp> GOC <files>)` (`cmake/GeosGeode.cmake`) builds
such a geode. All 45 samples of `goc_sdk` are built this way on every
host; their imports are GEOS routines and classes only (the C library
functions are GEOS's, see §4). ctest `geode.hello` loads the Hello sample
(no kernel yet: every import gets a dummy address) and checks its
`__geos_module` against `hello.gp`, down to the class pointer of the
application object, which must be the import `GenApplicationClass`.

### 7.0 Geodes in gdb

The host's loader does not know the geodes, so gdb does not either. The
ELF loader calls `ghal_module_debug_loaded(name, base)` after it has
relocated a geode and `ghal_module_debug_unloaded(base)` before it frees
one (empty functions; the name is the `DT_SONAME` that `geos_geode()`
gives the file, `<name>.geo`). `Port32/tools/geos-gdb.py` stops there
and gives gdb the geode's symbols at its address (`add-symbol-file
<name>.geo.debug -o <base>`); `geodes` lists what is loaded.

Linux builds are compiled with `-g` (`GEOS_DEBUG_INFO`, a build option;
off on dos32). A geode's debug information is split off into
`<name>.geo.debug` beside it, so the geode stays as small as it is
loaded. goc's `#line` directives make gdb show the `.goc` files.

    Port32/tools/geos-gdb.sh -batch -ex "break OLBuildUIDocumentControl" \
        -ex run -ex bt build/Port32/Tests/test_ui_boot

runs gdb on a screen of its own (`geos-xserver.sh`; `-vnc -view` to
watch it), breakpoints in geodes are pending until the geode is loaded.

### 7.1 GeodeLoad in the C kernel (`Library/Kernel/Geodes`, P4)

`geodesLoad.c`, `geodesLibrary.c` and `geodesAccess.c` load geodes
from their modules:

- **Geode files.** `GeodeLoad` reads the geode file of the given name
  from the current path, whole, and hands it to `ghal_module`; the file
  is closed again (DOS16 kept it open to load resources from it). A
  geode file is a native file (no GEOS header): what the header held is
  in `__geos_module`.
  For the file's attributes HostFS reads the module without loading it
  (`ghal_module_inspect`: laid out, no imports resolved, no
  initializers; addresses stay those of the module): `FEA_FILE_TYPE` is
  `GFT_EXECUTABLE`, `FEA_TOKEN`, `FEA_RELEASE`, `FEA_PROTOCOL` and
  `FEA_GEODE_ATTR` are those of `__geos_module`, `FEA_CREATOR` is
  `GEOS` (as glue set it).
- **Long name, notice, user notes (`GEOS_MODULE_VERSION` 4).** In DOS16
  glue wrote the `.gp` `longname` into the file header as the file's
  GEOS name, the `-N` text of `local.mk` (default "Copyright GeoWorks
  1991", 32 bytes at most) as its notice and `usernotes` as its user
  notes, and every file list showed and matched those. Saver options
  modules use the notice to name their saver (`LINKFLAGS += -N "Sand"`):
  `PrefTocList` gives its `PrefContainer` the file of the directory
  whose `FEA_NOTICE` is the selected saver's long name, and Preferences,
  GeoManager, the TOC device lists and the impex format list show long
  names. So gpgeode puts them into `__geos_module` (`GM_notice` from
  `--notice` or the last `-N` of `local.mk`, which `geos_geode` passes;
  `GM_userNotes`; `GM_self`, the record's own address, so the strings of
  an inspected copy are found at copy - `GM_self` + pointer), and HostFS
  returns them as `FEA_NAME`, `FEA_NOTICE` and `FEA_USER_NOTES` of a
  geode, `FEA_DOS_NAME` stays the host name. Looking a name up that is
  no host name (`HostFSLookup`) compares the long names of the geodes of
  the directory too (a hook of the driver, cached by path, size and
  modification time), so a geode opens by its long name as on DOS16
  (`GeodeUseLibrary("Sand Options")` of the container). Libraries are
  still found by their host names (below). Why not rename the files or
  add a header: the files stay plain modules of the host that `ld`,
  gdb and the host loader take as they are, their names stay those of
  the build on every host, and nothing is kept twice (the module record
  is what the kernel loads anyway).
- **Libraries.** A library not loaded yet is the file of its permanent
  name, up to the first blank, plus `.geo`, in `SP_SYSTEM` (and so at
  every place of `SP_SYSTEM`, §13a), as `TryOpenLib` did. There are no
  `ec.geo` files to try first.
- **Images.** A program may also register images by name
  (`GeodeRegisterImage`; tests embed their geodes this way). A
  registered image comes before the file; a library's image is looked
  up under its permanent name.
- **Libraries first.** A module describes itself only once it is
  loaded. So `GeodeLoad` loads it once with dummy imports, reads the
  library list from `__geos_module` and unloads it again. Then it uses
  the libraries (found among the loaded geodes, or loaded) and loads
  the module for good. Only the libraries' imports are dummies in that
  first load: kernel and host names resolve to the real routines,
  because loading runs the module's constructors, and a DXE3 with
  unwind tables (from libgcc's 64-bit division, say) calls
  `__register_frame_info` at once.
- **Imports by name.** An import comes from one of three places:
  - the kernel's export table: every symbol of the kernel's objects
    that `Library/Kernel/geos.gp` exports, case ignored
    (`Tools/kexports`, generated at build time from `nm`);
  - a few host names: `raise` for libgcc on ARM, and libgcc's frame
    registration for a DXE3;
  - a library's exports: an "export ... as" name, or a module symbol
    that is one of its exported entries.
- **Protocols.** A library's protocol is checked as
  `TestProtocolNumbers` did: the importer's major number must be equal,
  and its minor number must not be newer. 0.0 accepts any protocol,
  which is what gpgeode writes for now.
- **Core block.** The core block is a fixed block that owns itself; its
  handle is the geode handle. It holds the kernel's data on the geode
  (`GeodeCore` in `kernelC.h`): the name, the attributes, the
  reference and thread counts, and the libraries in use. The GEOS data
  stays in the module.
- **Resources.**
  - Each LMem resource made by goc becomes a block owned by the geode
    (`LMemCreateResourceBlock`), with heap flags from its `RESF_*`.
  - The handles go to `GM_resourceHandles`; entry 0 is the core block.
  - The optrs in chunks that are not objects are relocated through
    their shadows (section 4).
  - Object blocks are relocated once their exec thread is known.
  - Code and data resources are part of the module and have no handle.
- **Library entries.** `LCT_NEW_CLIENT` goes to each library of a new
  geode, and `LCT_ATTACH` to a new library's own entry (a TRUE return
  fails the load). `LCT_CLIENT_EXIT` and `LCT_DETACH` go out when the
  geode is freed. `GeodeUseLibrary` and `GeodeFreeLibrary` also call
  the entry for the running geode.
- **Client threads** (`GeodeNotifyLibraries`, `geodesLibrary.c`). A new
  thread (`ThreadCreate`, event threads too) tells the libraries of its
  geode `LCT_NEW_CLIENT_THREAD` before its start routine runs; an
  exiting thread tells them `LCT_CLIENT_THREAD_EXIT` after its queue is
  gone. "The libraries of its geode" are those it imports, those they
  import, and so on, each once, the farthest first (the asm's library
  and extra library tables; Port32 builds the list when it needs it).
  A thread that takes a library itself (`GeodeUseLibrary`) tells it and
  the libraries it uses that its geode does not know
  `LCT_NEW_CLIENT_THREAD`, and `LCT_CLIENT_THREAD_EXIT` when it frees it
  (`NotifyNewLibraries`). Port32 keeps no table of the libraries a
  geode took itself, so a thread started later is not told of them.
- **Processes.**
  1. The loader allocates the event queue (owned by the geode) and
     queues `MSG_META_ATTACH`, with the appInfo high and low words as
     `value1` and `value2`.
  2. It creates the process thread with the process class, attached to
     the queue but stopped (`KernelEventThreadCreate`).
  3. The core block and the object blocks get that thread as their
     exec thread, and only then does the thread start.
  4. When the last thread of a process exits, the process's reference
     to the geode goes and `GA_PROCESS` is cleared (`KillProcess`).
     Without other references the geode is freed: its blocks and
     queues go, the module is unloaded, and the references to its
     libraries are dropped. A library with a process (the spooler)
     that a client loaded with `GeodeUseLibrary` has two references,
     the client's and the process's, so it stays a library after its
     process is gone, as the asm's thread references kept it.
  5. A geode's parent process is the process that loaded it
     (`GH_parentProcess`). When a process is gone, its parent, if still
     a process, gets `MSG_PROCESS_NOTIFY_PROCESS_EXIT` (process, exit
     code), queued. `HandleModifyOwner` on a geode's handle changes its
     parent, as in the asm (a geode owns its own handle): a field makes
     the UI the parent of its applications' processes.
  6. A thread other than the first tells its process when it exits:
     `MSG_PROCESS_NOTIFY_THREAD_EXIT` (thread, exit code), queued, as
     long as the first thread is there.
- **Multiple launches.** A loaded library is shared. A process that is
  not multi-launchable fails a second time with
  `GLE_NOT_MULTI_LAUNCHABLE`.
- **A thread that ends inside a handler.** A handler that ends its own
  thread (`MSG_PROCESS_EXIT` calls `ThreadDestroy`) never returns, so
  the dispatcher cannot free the event or wake an `MF_CALL` caller.
  `CMessageDispatchP` keeps a chain of the events a thread is
  dispatching, and `ThreadDestroy` frees them. In the asm kernel the
  event had been freed already, because its parameters were in
  registers.
- **Other routines:** `GeodeGetInfo` (attributes, protocol, token,
  permanent name, reference count, release), `GeodeFind`,
  `GeodeGetProcessHandle`, `GeodeGetAppObject` and
  `ProcGetLibraryEntry` (entries in `.gp` order).

The Open Watcom build of dos32 has no module loader
(`ghal_module_none.c`), so it loads no geodes.

ctest `kernel.geode` loads two geodes built with `goc -cg` (sources in
`Port32/Tests/Geode`): the library `kglib` (protocol 2.3; a routine, a
class and an entry that counts its calls) and the process `kgapp`, which
uses `kglib` and holds an object of `kglib`'s class in its object
resource. The test checks:

- the load errors: no such geode, wrong attributes, the three protocol
  errors, no such library, and a second launch;
- the library entry calls, `GeodeGetInfo`, `GeodeFind` and
  `ProcGetLibraryEntry`;
- `MSG_META_ATTACH` on the process thread: it calls into the library
  and sends messages to the relocated object, and `GeodeGetAppObject`
  works;
- the optrs in an LMem data resource (an optr chunk, a structure with
  an optr behind a word, a chunk array of optrs) and in a static GCN
  list are relocated (and the test fails without the shadows);
- `ObjDuplicateResource` of a template, which holds references within
  itself, to another resource and in chunk data: with the owner and
  thread given, and taken from the source; also the saved-block list
  and `ObjFreeDuplicate` (the test fails without `OLMBH_resource`);
- geode private data: slots allocated, words written and read per
  geode, the process's slots freed with it, `GeodePrivFree`;
- `MSG_META_DETACH`: the process frees itself, then `GeodeFreeLibrary`
  frees the library;
- at the end, not a single handle is left.

It runs on amd64, i686, arm64, armhf and DJGPP dos32. At its end it
loads `kgapp.geo` from `WORLD` and `kglib.geo` from `SYSTEM` as files,
and checks that a missing library file is `GLE_LIBRARY_NOT_FOUND`.

**The UI thread** (as `ProcessStartupUIThread` in
`objectProcess.asm`). A process with resources marked `ui-object`
(`RESF_UI`, kept on the handle as `HAF_UI`) gets a second event thread
that runs them: `GenProcessClass` sends
`MSG_PROCESS_STARTUP_UI_THREAD` to itself at its attach (before a state
file is restored); `ProcessClass` sees whether there are such resources
and sends `MSG_PROCESS_CREATE_UI_THREAD` to itself (`GenProcessClass`
makes the stack `INTERFACE_THREAD_DEF_STACK_SIZE` unless the
application gave one; the GHAL's minimum is larger anyway). The
resources are then run by the new thread, which the core block keeps
(`GC_uiThread`, the asm's `PH_uiThread`; `GeodeGetUIThread`, a Port32
export, gives it to the UI library, which read the core block).
- The asm loader left -2 in the resources' `HM_otherInfo` until the
  thread was there; here the first thread runs them until then (and
  again after the UI thread has gone: `ThreadDestroy` hands them
  back), so a block never names a thread that does not exist
  (`GeodeSubstituteUIThread`, after `SubstituteRunningThread`).
- `ObjDuplicateResource` with the source's thread (-1): a block run by
  the source owner's UI thread is run by the new owner's UI thread (by
  its first thread if it has none, where the asm left -2).
- At its end the process sends `MSG_META_DETACH` to the UI thread from
  `MSG_GEN_PROCESS_FINAL_DETACH` and goes on when its ack comes in
  (`UI_UIFinalDetach`).
- Messages between the two threads go as the asm sends them: a call
  from one to an object of the other blocks until it is through. Where
  the C port called what the asm only sent, the two could wait on each
  other; these are sends now, as in the asm: the pane's
  `MSG_META_CONTENT_TRACK_SCROLLING` to its content (`ToAppCommon` with
  `MF_STACK`), `UserDoDialog`'s
  `MSG_GEN_INTERACTION_INITIATE_BLOCKING_THREAD_ON_RESPONSE`, the
  display's `MSG_GEN_DOCUMENT_CLOSE`, a new document's display added,
  set usable and given its output, the document change notification
  and `MSG_GEN_PROCESS_SEND_TO_APP_GCN_LIST` to the application's GCN
  lists, `MSG_GEN_APPLICATION_SET_ATTACHED_TO_STATE_FILE`, a content's
  target info to its view, the undo actions to their output and the
  user notes' selection.

**Geode private data** (`Geodes/geodesPriv.c`, after
`geodesPriv.asm`). A library allocates a range of words once for all
geodes (`GeodePrivAlloc`). It then reads and writes them per geode
(`GeodePrivRead`, `GeodePrivWrite`; geode 0 is the current process).
The window system keeps its `GeodeWinVars` there.
- The map has one entry per slot: the geode that allocated it, or 0.
  Slots allocated for geode 0 belong to the kernel.
- An offset is the byte offset of the range plus 2, never 0, as in the
  asm.
- Each geode's words are a kernel heap block that the core block
  points to (`GC_privData`). Words never written read as 0.
- Freeing a geode frees its words and the slots it allocated
  (`GeodePrivExit`).

The asm kept the map in the kernel's own private data block, and each
geode's words in a block the geode owned.

Not yet:

- `noload` libraries;
- resources loaded on demand (`RESF_DISCARDED`; a resource discarded
  later is built again on its next lock, section 8);
- freeing a geode's semaphores and timers;
- `GeodeResolveOptrAt`.

### 7.2 Drivers (`Geodes/geodesDriver.c`, P4)

**Strategy routine.** A DOS16 driver had a strategy routine. It was
called with the function number in `di` and the arguments in the
registers its `.def` file describes. The carry flag returned an error.
In Port32 the strategy routine is a C function
(`CInclude/geosdriver.h`):

```c
typedef struct {
    dword DR_ax, DR_bx, DR_cx, DR_dx, DR_si, DR_bp;
    void  *DR_dsSi, *DR_esDi;   /* segment:offset pairs as pointers */
    dword  DR_di;               /* di as a value */
    void  *DR_esSi;             /* es:si as a pointer */
} DriverRegs;
typedef Boolean DriverStrategy(word function, DriverRegs *regs); /* carry */
```

- The registers are dwords because handles are 32 bits wide (§2).
- A ported driver keeps the register use of its `.def` file.
- The file system drivers have their own table of C functions instead
  (§13f).

**Driver table.** A driver defines its `DriverInfoStruct` as the
variable `DriverTable`, as glue required. `gpgeode` puts its address
into `GM_driverTable` (since `GEOS_MODULE_VERSION` 2).
`DRIVER_STRATEGY(f)` stores a strategy function in it, and
`DriverCall(dis, fn, &regs)` calls it.

**Device tables.** A DOS16 extended driver (`DA_HAS_EXTENDED_INFO`)
named an lmem resource in `DEIS_resource`: a `DriverExtendedInfoTable`
with the device names and, optionally, an info word per device. The
Preferences modules, Setup and the TOC (`Library/Config/Toc`) read it.
In Port32 the driver defines the names as a C table
(`CInclude/geosdriver.h`):

```c
const DriverDeviceTable DriverDevices = {
    count, names, info /* or NULL */, stride /* 0: sizeof(char *) */
};
```

- The stride takes the names out of an array of structures, as
  `&vga16Devices[0].VDE_name` does.
- The `DriverTable` is writable and has `DEIS_resource` 0. Before
  `DR_INIT` the kernel makes the DOS16 block of `DriverDevices`, owned
  by the driver, and stores its handle there. So the consumers read it
  as in DOS16.
- `DriverFileDeviceTable(fh, &type)` makes the same block from a
  driver file without loading it (`ghal_module_inspect`), owned by the
  caller, for the TOC. It returns 0 for a file that is not an extended
  driver or has no table.
- vidcom's `DRE_SET_DEVICE` sets `VDI_device` (index * 2) from the
  table, as the asm's `EnumerateDevice`. An unknown name keeps the
  device that was set, or 0.
- Tables: vga16 (36, as the asm), hostvid (`Host Display: WxH`), the
  mice (ps2, imps2, msser, logiser, msys as the asm; hostmse
  `Host Pointer`), standard and sblaster as the asm, hostsnd (`Host
  Sound`, now extended with `DRE_TEST_DEVICE`/`DRE_SET_DEVICE`) and the
  keyboards (one name per map, `geos_keyboard`). The printer drivers:
  `Tools/dmdevinfo2c` and `psdevinfo2c` emit `DriverDevices` beside
  `printDevices` (PDF by hand). A device's info word is its
  `PrinterConnections`: the asm's word was its info resource, of which
  the TOC's `TocMapPrinterInfo` read `PI_connect`; it now takes the word
  as it is. The TOC's printer category (`PRDR`) and the printer lists
  of PrefMgr and Setup have the devices.

**Load and free.**
- Once loaded, a driver gets `DR_INIT` with its geode handle in `bx`
  and the appInfo words in `cx` and `dx`.
- A carry fails the load with `GLE_DRIVER_INIT_ERROR`, and the driver
  gets no `DR_EXIT`.
- It gets `DR_EXIT` before it is freed.
- A driver of type `system` joins the system driver list.
  `GeodeExitSystemDrivers` gives the drivers on it `DR_EXIT`, the last
  first (`ExitSystemDrivers`, for the shutdown).

**Using geodes.** As in `UseLibraryDriverCommon`:
- `GeodeUseDriver` and `GeodeUseLibrary` take a file name. They load
  the geode, or use it if it is loaded already. A missing file is
  `GLE_FILE_NOT_FOUND`.
- `GeodeUseDriverPermName` and `GeodeUseLibraryPermName` only use a
  loaded geode; otherwise the error is `GLE_LIBRARY_NOT_FOUND`.
- Up to now, `GeodeUseLibrary` had taken a permanent name.

**Other routines.** `GeodeFreeDriver`, `GeodeInfoDriver`,
`GeodeGetDefaultDriver` and `GeodeSetDefaultDriver`. The default video,
keyboard and task drivers do not yet get their strategy shortcuts.

ctest `kernel.geode` loads the test driver `kgdrv` from `SYSTEM`. It
checks:
- a refused `DR_INIT`;
- `DR_INIT` with the geode handle;
- a call of the strategy routine, and the carry for an unknown call;
- the reference counts of both use routines;
- the default driver;
- `DR_EXIT` on the last free and from `GeodeExitSystemDrivers`, and no
  second one.

**What a geode may import.** A geode has no host C library (§7). The
kernel exports, besides its routines:
- the GHAL host services that drivers need (`kexports`
  `GHAL_EXPORTS`): `ghal_crit_*`, `ghal_log`, `ghal_time_monotonic_ns`,
  `ghal_irq_*`, `ghal_input_*` and `ghal_display_*`, and the GAPI
  print job routines and `gapi_last_error` for the CUPS port driver;
- `memcpy`, `memmove`, `memset` and `memcmp` (`COMPILER_EXPORTS`). gcc
  and clang may call these on their own even in a freestanding geode,
  for structure copies and zeroing.

These entries have no asm counterpart. Their entry numbers are
`0x8000` plus their position in the list of extras.

**Protocol.** A driver's protocol is the protocol of its driver class.
glue took it from the `.ldf` file of that protocol (`kbd.ldf` gives
`KEYBOARD_PROTO`, 4.1), not from the `.rev` file. `geos_geode(...
PROTOCOL 4.1)` passes it to `gpgeode --protocol`.

### 7.3 The keyboard driver (`Driver/Keyboard`, P4)

The C keyboard driver keeps the design of the asm driver
(`keyboard.h`, `keyboardProcess.c`,
`keyboardInit.c`, beside the asm files).

**The interrupt.**
- The handler of `GHAL_IRQ_INPUT` takes over from the IRQ 1 handler.
- It reads the keyboard's HID events (`ghal_input_read(GHAL_INPUT_KEYBOARD)`).
- It turns them into the set-1 scan codes the 8042 gave. Keys of the
  extended keyboard get `0xe0`. `<Pause>` becomes
  `e1 1d 45 e1 9d c5` and sends nothing on release.
- It sends each scan code to the output as `MSG_IM_KBD_SCAN`, with
  `cx` = `extension << 8 | code` and `0x80` set on a release. The
  message is queued (`MF_FORCE_QUEUE`), as from the interrupt.
- `IM_FIRST_MESSAGE` is 8704 (`CInclude/Internal/im.h`): `IMClass` is a
  subclass of `ProcessClass`. ctest `kernel.obj` checks this number
  against goc.

**`DR_KBD_XLATE_SCAN`.** This is a port of `ProcessKeyElement`,
`ConvertExtCodes`, `ProcessScanCode`, `HandleExtendedDef`,
`HandleNormalDef`, `ProcessStateRelease` and `AccentTranslation`
(SBCS).
- It works on the tables of the keyboard map. `Tools/kmapgen`
  makes C of a `kmap*.def` file (`KeyboardMap`,
  `CInclude/Internal/kbdMap.h`). It handles all 28 SBCS maps.
- It returns `di` = `MSG_META_KBD_CHAR` (119) and `al` = 1 for a
  character.
- It returns `cx` = the character, `dl` = `CharFlags`,
  `dh` = `ShiftState`, `bp` = `ToggleState` with the scan code above.

**Options.** These `[keyboard]` keys are read: `keyboardTypematic`,
`keyboardDoesLEDs`, `keyboardAltGr`, `keyboardShiftRelease` and
`keyboardSwapCtrl`. The toggles start off.

**Not in the C driver:**
- the BIOS shift and toggle bytes;
- the LEDs and the typematic rate of the 8042 (the states are kept; the
  host repeats keys itself);
- hotkeys and `DR_KBD_MAP_KEY` (not yet);
- DBCS.

`DR_KBD_CHECK_SHORTCUT` (`KbdCheckShortcut`, `IsCharOnKey` of
`keyboardUtils.asm`): a key press as `MSG_META_KBD_CHAR` has it against
a table of `KeyboardShortcut` words at `DR_dsSi`, `DR_ax` entries; TRUE
and `DR_si` the entry's offset if one matches. An entry matches by
character and the modifiers not used up to make it, or with
`KS_PHYSICAL` by key (the character is on the key pressed; a keypad key
that means its digit under <NumLock> does not match).

**Output.** As in DOS16, `DR_INIT` adds the driver as a monitor of the
input manager at `ML_DRIVER` (`KbdMonRoutine`, §13j). `ImAddMonitor`
returns the input manager's thread, which becomes the output.
`KbdMonRoutine` translates the scan codes in the chain.
`DR_KBD_CHANGE_OUTPUT` and `DR_KBD_SET_KBD_STATE` can still change the
output; without one, the driver sends nothing. `DR_EXIT` removes the
monitor.

**Geodes.** There is one geode per map: `kbd.geo` (US, `kbd.gp`) and
`kbde_gr.geo` (German extended, `German/Extended/kbde_gr.gp`).
`Driver/Keyboard/mkmf.lst` keeps the C files out of the DOS16 build.

**Boot.** `KernelBoot` loads `[keyboard] driver` from
`SP_KEYBOARD_DRIVERS`; if that fails it falls back to `kbd.geo`, and if
that fails too it raises `CANNOT_LOAD_KEYBOARD_DRIVER`. The driver
becomes the default `GDDT_KEYBOARD` driver (`LoadKeyboardDriver`).
Without the key, no keyboard driver is loaded.

ctest `driver.keyboard` boots with `kbd.geo` and loads `kbde_gr.geo`.
It posts HID events and translates the scan codes it gets from a queue
output. It checks:
- letters, digits, `<Shift>`, `<Caps Lock>` and `<Ctrl>`;
- the cursor keys and `<Del>`;
- the keypad with and without `<Num Lock>`;
- the `<Pause>` sequence;
- `DR_KBD_GET_KBD_STATE`;
- no output;
- the way through the input manager to its output (`ImGrabInput`);
- the German map: y and z, the dead acute, and `<Alt Gr>`-q giving @.

### 7.4 The mouse drivers (`Driver/Mouse`, P4)

As in DOS16, a mouse driver is the common part plus a device part.
- `mouseCommon.c` is the C port of `mouseCommon.asm`, beside it. It has
  the strategy routine, init/exit, acceleration, the combine mode and
  `DR_MOUSE_CHANGE_OUTPUT`.
- `MouseSendEvents(buttons, x, y, absolute)` sends `MSG_IM_PTR_CHANGE`
  and `MSG_IM_BUTTON_CHANGE` to the input manager. `buttons` are
  `MouseButtonBits`, 1 meaning up.
  - Relative motion is accelerated as before (`[input]`
    `mouseAccelThreshold` and `mouseAccelMultiplier`).
  - Absolute positions go out with `PI_absX`/`PI_absY` and no
    acceleration. This was compile-time `MOUSE_USES_ABSOLUTE_DELTAS`;
    here it is decided per call, because a host has both kinds.
- `MouseSendWheel` sends `MSG_IM_MOUSE_WHEEL_VERTICAL`
  (`mouseNaturalScroll`).
- The driver table is the `MouseDriverInfo` of `mouseDr.def`, including
  `MDI_flags` (`CInclude/Internal/mouseDr.h`; the public `mouseDr.h`
  stays as it was). The function numbers follow `DRE_SET_DEVICE`:
  `DR_MOUSE_SET_RATE` is 12. The protocol is 3.2, as in DOS16.

**Combining.** DOS16 folded pointer changes into the last one in the
input manager's queue (`MouseCombineEvent`, `MF_CUSTOM`). The C kernel
has no custom combining, so the changes go out as they come. The
combine mode is only stored; the input manager combines what it sends
on (§13j).

**Not yet:** calibration, the coordinate buffer
escapes, wheel keys, and rates (`MOUSE_CANT_SET_RATE`).

**The host pointer** is `Driver/Mouse/Host` (`hostmse.geo`). It has no
asm original: DOS16 had one driver per kind of hardware, and on a host
the pointer of the window system or console comes from `ghal_input`.
- The handler of `GHAL_IRQ_INPUT` reads the pointer's events.
- X and Y are a position (`GHAL_INPUT_ABSOLUTE`) or a change.
- HID buttons 1, 2, 3 and 4 become GEOS buttons 0, 2, 1 and 3 (primary,
  right, middle, fourth).
- The wheel turned away from the user is up (< 0).
- Motion goes out before a button change that follows it in the same
  batch, so a press lands where the pointer was. Pan is dropped.

The mouse driver is loaded by the UI, not the kernel (as in DOS16).

ctest `driver.mouse` loads `hostmse.geo` from `SP_MOUSE_DRIVERS` and
reads the input manager's output. It checks:
- position and motion;
- the three buttons, and a press after motion in one batch;
- the wheel and acceleration;
- the combine mode and the rate;
- `DRE_TEST_DEVICE` and the driver table;
- `DR_MOUSE_CHANGE_OUTPUT` (the raw `MSG_IM_*`);
- no events after `DR_EXIT`.

### 7.5 The video drivers (`Driver/Video`, P4)

As in DOS16, a video driver is the common part plus a device part.

**The common part** is `VidCom/*.c`, the C port beside `vidcom*.asm`:
- `vidcomEntry.c`: the strategy routine, init/exit, the device, the
  exclusive and the escapes;
- `vidcomOutput.c`: `DR_VID_RECT`;
- `vidcomPalette.c`: the palette.

**The device part** draws into its frame buffer and owns the pointer.

**Registers.** `CInclude/Internal/videoDr.h` is the C form of
`videoDr.def`:
- The function numbers follow `DRE_SET_DEVICE` (`DR_VID_INFO` is 12),
  and the escapes start at `0x8100`.
- `VideoDriverInfo` is the driver table. The protocol is 5.3, as in
  DOS16.
- The `DriverRegs` registers carry what the `.def` passes. Segments
  become pointers:
  - `ds` (the GState) is `DR_dsSi` and `si` is `DR_si`, the offset of
    the `CommonAttr` in it;
  - `es` (the Window) is `DR_esDi`;
  - a far pointer in `dx:si` (`DR_VID_INFO`, the palette, a
    `PointerDef`, a device name) is `DR_dsSi`.
  - `ss:bp` (the `PutBitsArgs` of `DR_VID_PUTBITS` and
    `DR_VID_PUTLINE`, the parameters of `DR_VID_REGION`) and the
    `ds:bp` of `DR_VID_GETBITS` are `DR_bpPtr`.
  - The far pointer in two other registers is `DR_farPtr`: `bx:dx` of
    `POLYGON` and the dash functions, `bx:si` of `POLYLINE`, `dx:cx` of
    `REGION`.
  - `geosdriver.h` gained both fields at the end of `DriverRegs`.

**Window and GState.** The driver reads the Window and the GState as
the graphics system will keep them:
- `CInclude/Internal/window.h`, `gstate.h` and `tmatrix.h` are the C
  forms of `window.def`, `gstate.def` and `tmatrix.def`, with 32-bit
  handles.
- The `GOpt` fields of the GState were opcodes the asm patched into its
  code; here they are flags.
- A window's regions are chunks of its block (`WinRegionOf`). A region
  is lines of words: the bottom y of a band, its on/off pairs, then
  `EOREGREC`; one more `EOREGREC` ends it. The mask region has no
  bounds words; `W_maskRect` holds its bounds.

**As in DOS16:**
- Functions up to `DR_VID_END_EXCLUSIVE` run without the driver's
  semaphore; the rest run with it.
- While another GState holds the exclusive, a drawing function is not
  done. Its bounds, clipped to the mask, are collected and returned by
  `DR_VID_END_EXCLUSIVE`; the caller invalidates them.
- The video functions fail until `DRE_SET_DEVICE`.
- `DR_VID_RECT` clips to `W_maskRect`. A rectangular mask
  (`WGF_MASK_SIMPLE`) is filled at once. Any other mask is filled line
  by line through the clip line: the band that holds the line, from the
  kernel's `WinValClipLine` (`Library/Kernel/Win/winIndividual.c`, the
  first piece of the window system). The pointer is hidden while it is
  in the way.

**Colours and mix modes.** `DR_VID_RECT` draws with the `CommonAttr`'s
RGB value (the kernel maps an index to it), the draw mask (unless
`AO_MASK_1`), and the GState's mix mode (`MM_COPY` for
`AO_MASK_1_COPY`).

**Lines and bits** (`vidcomLine.c`, `vidcomRaster.c`):
- `DR_VID_LINE` is Bresenham's line in runs, each run a rectangle
  through the mask (`VidFillClipped`). Both ends are drawn. Where the
  error ties, a pixel may differ from the asm's DDA.
- `DR_VID_GETBITS` writes a simple 24-bit `Bitmap`: the header, then as
  many scan lines as fit.
- `DR_VID_PUTBITS` draws mono, 4-bit, 8-bit and 24-bit scan lines:
  - with their mask (`BMT_MASK`, ahead of each line) and the GState's
    mix mode;
  - indices go through the bitmap's palette or the driver's. The
    driver's palette starts with the 16 standard colors until
    `DR_VID_SET_PALETTE`.
  - with `PBF_FILL_MASK`, the 1s are drawn in the area color with its
    draw mask.
- `DR_VID_MOVBITS` copies where the destination is visible, bottom up
  when it moves down.
- All three walk the visible spans of each line (`VidForSpans`).

**Lines from runs.** Lines and everything built on them step through
`VidLineRuns`: Bresenham's line in horizontal or vertical runs, with
the run's first pixel index along the line.
- `DR_VID_POLYLINE`: the separator format (`SEPARATOR` between
  polylines, two at the end).
  - It draws with a brush (`al` wide, `ah` high, at least 1x1) in the
    line attributes.
  - It leaves out the first pixel of each line after the first.
- `DR_VID_DASH_LINE` steps the on/off pattern (`WWFixed` pixels) along
  the major axis.
  - It starts at `DI_pattIdx` and leaves it where the line stopped.
  - With `al` 1 the first pixel is left out and not counted.
  - With no pattern the line is solid.
  - Where a dash ends may differ from the asm's fixed-point stepping by
    a pixel.
- `DR_VID_DASH_FILL` fills each dash together with its copy moved by
  `ax`, `cx`, as a four-point polygon.
- `DR_VID_POLYGON` (`vidcomPolygon.c`): a convex polygon including its
  outline.
  - Each edge is stepped as a line; each row is filled from its
    leftmost to its rightmost edge pixel.
  - With `al` 1 it is drawn only when its points go clockwise (positive
    area, y down).
- `DR_VID_PUTLINE` (`vidcomPutLine.c`): pixel k of the line takes pixel
  k of the bitmap's first scan line, as far as the bitmap reaches.

**Regions.** `DR_VID_REGION` (`vidcomRegion.c`) draws a region (its
bounds, then bands) moved by `ax`, `bx`:
- each pair of a band is a rectangle through the mask;
- coordinates from `0x4000` to `0xbfff` take `PARAM_0`...`PARAM_3` from
  `DR_bpPtr`, as `TransRegCoord` did.

The exclusive collects the bounds of all these functions.

**The XOR region** (`vidcomXOR.c`) is the frame drawn while a window is
moved or resized.
- `DR_VID_SET_XOR` takes:
  - the position (`ax`, `bx`);
  - the region as a handle and an offset (`dx:cx`), locked for as long
    as the region is set;
  - the `VisXORFlags` (`si`);
  - the `VisXORParams` (`DR_bpPtr`).
- It is inverted over everything and clipped to the screen only.
- It is taken away around drawing that touches it.
- On `DR_VID_MOVEPTR` the position and parameters that the flags name
  move with the pointer. The asm moved them only while the pointer was
  shown.
- `DR_VID_CLEAR_XOR` returns the parameters and the position as they
  are at that moment.

**Save under areas** (`vidcomUnder.c`):
- Up to eight areas, each one bit of `WinUnderFlags`.
- The pixels are kept as 0x00RRGGBB in locked heap blocks owned by the
  driver: whole rows, up to 64 blocks of at most 60000 bytes each. The
  asm used one block or video memory. So the only limit on a new area
  is the eight bits: `DR_VID_REQUEST_UNDER` names the oldest area only
  when all eight are in use.
- Saving and restoring keep the pointer and the XOR region out.
- In C, `DR_VID_RESTORE_UNDER` takes the region to restore at `ds:si`:
  screen coordinates, rows without bounds, `NULL` for all. The asm used
  the window's `W_maskReg`.
- `DR_VID_CHECK_UNDER` and `DR_VID_INFO_UNDER` work as in the asm.
- Collision check: each drawing function checks its bounds (all of
  them when they are not known) against the areas whose bits are in
  the window's `W_savedUnderMask`, and clears the bits it touches.
  `DR_VID_COLLIDE_UNDER` is only this check.
- ctest `driver.video`.

**Not yet:**
- the escapes (all unsupported, `di` 0).

**`PUTSTRING`** (`vidcomChars.c`): the position (WBFixed, device) in
`ax.dl` and `bx.dh` (`dl`, `dh` the low and high byte of `DR_dx`), the
string, its length and the locked `FontBuf` in a `VidPutStringArgs`
(`videoDr.h`) at `DR_bpPtr`. The position after the text comes back as
it came in (`DR_ax`, `DR_bx`, `DR_dx`). Bitmap characters only: what the font driver would build,
region, greyscale and rotated characters, control characters and
`GS_textDrawOffset` are not done yet.

**The host display** is `Driver/Video/Host` (`hostvid.geo`). It has no
asm original: on a host the screen is the `ghal_display` surface, 32
bits per pixel, whether that is a window, the whole screen or a frame
buffer.
- The device name gives the size, either `"<anything>: WxH"` or
  `"WxH"`; the default is 640x480. Full screen takes the screen's size.
- The driver flushes what changed at the end of each function.
  `DR_VID_SCREEN_OFF` keeps drawing but shows nothing until the screen
  is on again.
- To GEOS it is a 24-bit device (`BMF_24BIT`, `DC_CF_RGB`).
- The pointer (`hostPointer.c`, after `vga24Pointer.asm`) starts hidden
  with the default arrow (`pBasic`). It can be up to 32x32; DOS16 took
  16x16.

**The memory video driver** is `Driver/Video/Dumb/VidMem`
(`vidmem.geo`; `Main/mainMain.c` and `vidmemUtils.c` beside the asm,
with the C vidcom). It draws into the bitmaps of `GrCreateBitmap`
(§13m), the default driver `GDDT_MEMORY_VIDEO`.
- The device part learns at the start of each function what it draws
  on (`VidDevBegin`, the window at `es:di`): the window's `W_bitmap`
  names the huge array (an optr, file << 32 | block, as handles are 32
  bits; DOS16 had file:block in a dword). It locks the directory block
  itself unless the kernel did (`W_bmSegment`), and the scan lines of
  one data block at a time.
- `DR_VID_INFO` (`VidDevInfo`) describes the bitmap: its size and
  format, `BMF_MONO` while the mask is edited.
- Formats: monochrome (1 = black), 4 and 8 bits (palette indices: a
  color is drawn as the nearest entry of the bitmap's palette or the
  default one, the mix modes work on the indices), 24 bits; the mask
  with `BM_EDIT_MASK`. A monochrome bitmap in `BM_CLUSTERED_DITHER`
  (the spooler's swaths) gets the clustered dither of black of the
  asm's Mono module (`CMYK/cmykDither.c`, the 33 levels of
  `ditherBlack`, by `CalcLuminance`), anchored at the bitmap's origin;
  otherwise black where a color is dark (DOS16's ordered dither is not
  ported).
- CMYK and CMY (`BMF_4CMYK`, `BMF_3CMY`, the spooler's swaths for the
  color printers): four planes of a bit a pixel in a scan line, yellow,
  cyan, magenta, black, as the CMYK module. A color goes to 255 less
  red, green, blue; in CMYK their minimum goes to black (the undercolor
  removal of `SetDither`), and each ink is drawn in the clustered
  pattern of its level (`CMYK/cmykDither.c`: cyan and magenta 40 pixels
  by 10 lines, yellow 8 by 4, black 24 by 6, the 33 levels each). A
  pixel reads back as the RGB of its inks, the mix modes work on it.
  `DR_VID_INFO` gives the format as 24 bits, the colors the kernel
  passes; `GrCreateBitmap` takes the CMYK formats (`IsFormatSupported`
  asked the driver). ctests `driver.dj500c`, `driver.mercury`.
- `DR_VID_SET_PALETTE` and `DR_VID_GET_PALETTE` work on the palette in
  the bitmap's header (`BMT_PALETTE`): `WinRealizePalette` on its window
  sets it, and indices drawn after take it. A bitmap without a palette
  keeps none; reading gives the default palette with a count of 0. The
  asm's `VidGetPalette` read from the header instead of the palette.
  The VidCom hook is `vidDevPalette`. ctest `kernel.draw`.
- Not yet: the ordered dither, color transfer (the printer's color
  correction, `EB_color`).
  There is no device to set, no pointer, no XOR region.

The host display got `VidDevInfo` and `VidDevBegin` too; they do
nothing there.

The input manager gets the screen's size from the root window it is
given (`ImSetPtrWin`, §13j). Without one, `ImSetScreenLimits` sets the
limits.

ctest `driver.video` loads `hostvid.geo` from `SP_VIDEO_DRIVERS` and
draws with a Window and GState of its own. It reads the pixels back
from the display, under Xvfb where the display is X11. It checks:
- the device and `DR_VID_INFO`;
- rectangles in a rectangular mask, and the clipping;
- a mask region with a hole;
- a draw mask with `MM_XOR`;
- the exclusive and its bounds;
- the pointer: shown, moved, nested hide, kept over drawing, and a
  pointer of the test's own;
- lines, including through the mask region;
- `GETBITS`;
- `PUTBITS`: mono, filled, 4 and 24 bits, and with a mask;
- `MOVBITS` over itself, in both directions;
- polygons, also clockwise-only, and the bounds of an excluded one;
- regions, also with a parameter;
- polylines with a brush;
- dashed lines with their pattern index, without the first pixel, and
  solid;
- fat dashes;
- a scan line along a line;
- the XOR region: over drawing, following the pointer, and cleared;
- `DR_VID_GETPIXEL`, the palette, an escape, and the screen off and
  on.

### 7.6 The printer drivers (`Driver/Printer`, P7)

As in DOS16, a printer driver is the common code of `PrintCom/` plus
its own. The C files are beside their asm. Each C file ports the asm
file of the same name and what that file includes
(`printcomPScriptJob.c` is `printcomPScriptJob.asm` with its `Job/`
files). `PrintCom/printcom.h` is the common header. The common code
calls the driver's routines and data by name:
- `PrintInit`, `PrintExit`, `PrintInitStream`;
- `printDevices[]`, `printDriverInfo`;
- `printEscTable[]` (the escapes);
- the `DR_PRINT_*` routines of the jump table.

**The strategy routine** (`printcomEntry.c`) keeps the asm's rules:
- From `DRE_SET_DEVICE` on, `bx` is the PState's handle, and that
  includes `DR_PRINT_DRIVER_INFO`. The PState is locked around the call
  and `PS_error` is cleared first.
- A routine gets the PState as a pointer (the asm's `bp`) and the
  registers, and returns the carry. The carry is the routine's: the
  asm read `PS_error` and then popped the routine's flags over it.
- An unknown escape returns `di` 0 and no carry.

**PState** (`CInclude/Internal/printDr.h`, under `GEOS_PORT32`). Port32
changes:
- The handles are `MemHandle` and `PS_bufSeg` is a pointer.
- `PS_streamToken` is a dword and `PS_streamStrategy` is a C strategy
  pointer. `DR_PRINT_SET_STREAM` with `dx` 0 keeps the strategy that is
  already there.
- `PS_epsLibrary` is a field of its own; the asm kept it in the word
  `PS_bandHeight`.
- The JobParameters follow the PState (`PS_JOB_PARAMS`).
- The records' masks (`PT_*`, `PC_*`, `PIO_*`, `POO_*`) replace the
  `CHECKME` placeholders.

**The device info is the driver's own data**, not resources:
- `PS_deviceInfo` points to the device's `PrinterInfo`.
- `DR_PRINT_DEVICE_INFO` returns a pointer in `DR_dsSi` (dx and si 0).
- `DR_PRINT_DRIVER_INFO` returns a pointer to the `PrintDriverInfo`
  itself. In DOS16 it pointed to a `DriverExtendedInfoTable` with the
  `PrintDriverInfo` after it.
- `DEIS_resource` is the kernel's block of the driver's `DriverDevices`
  (7.2); the driver itself uses `printDevices`.
- `DRE_SET_DEVICE` matches names as `EnumerateDevice` did: the passed
  name against the start of each table name.

The offsets within a device's info (`PI_hiRes`, `PSIS_prolog`) are
kept. They count from the start of the `PrinterInfo`, as in the
resource.

**The raster drivers** (the dot matrix code of `PrintCom/`: `Buffer/`,
`Graphics/`, `Cursor/`, `Text/`, `Styles/`, `Color/`):
- The driver's constants and control codes come from its
  `printcomDriver.h` (the C form of its `*Constant.def`); a control
  code is a `const byte pr_codes_X[]`, a count and the bytes, as
  `SendCodeOut` wants them.
- **The swath.** `DR_PRINT_SWATH` gets dx the VM file (32 bits) and cx
  the block of the bitmap's huge array; the PState keeps them in
  `PS_bitmapFile` and `PS_bitmap`, the locked scan line's address in
  `PS_curScanPtr` and the number of scan lines in `PS_bitmapCount`. A
  scan line past the end of the array reads as zeros.
- The band and output buffers are one block (`PS_bufSeg`): the 96 byte
  output buffer, then the band buffer.
- The style routines are tables (`printSetStyle[16]`,
  `printResetStyle[16]`, by `PrintTextStyle` bit) of the driver's
  style file (`printcomEpsonStyles.c`).
- Deviations, each commented: `PrLineFeed` of 0 sends nothing (the asm
  sent `ESC J` without its count); `PrMapRGBtoCMYKIndex` has the 7
  entries of its table (the asm read an 8th past it).
- The print UI (the options and country boxes) is not ported: the UI
  routines return no tree; the paper path and country are what the
  job's `JP_printerData` says.

**The Epson 9-pin driver** (`Driver/Printer/DotMatrix/Epson9`,
`epson9.geo`, protocol 5.0, from `epson932.gp`): `epson9ControlCodes.c`
and the `PrintCom` files of `epson9Manager.asm`.
`Tools/dmdevinfo2c` makes the device and font tables of the
asm at build time (`epson9DriverInfo.asm`, the `*Info.asm`,
`fontEpsonFXInfo.asm`): per info resource a structure of the
`PrinterInfo`, its `GraphicsProperties`, the font geometries and pitch
tables, with the offsets kept; `printFontInfoBase` is the base of the
font lists' offsets; the ISO substitutions and ASCII translations for
`SpoolUpdateTranslationTable` (`printTransTables`). Color correction
(gamma30, `CorrectInk`) is not ported.

**The Epson 24-pin driver** (`Driver/Printer/DotMatrix/Epson24`,
`epson24.geo`, from `epson2432.gp`): `epson24ControlCodes.c` and the
`PrintCom` files of `epson24Manager.asm`: the LQ cursor (1/180" line
feeds, `cursorConvert180.c`, `cursorPrFormFeed60.c`), the swaths of
`graphicsPrintSwath180.c`, 60 dpi in 8 pins, 180 dpi in 24
(`ESC * 39`, `graphicsMed24.c`, `rotate24.c`) and 360 dpi in two
passes of 24 (`ESC * 40`, `graphicsHi24IntX.c`, `rotate2pass24.c`),
the LQ fonts (`fontEpsonLQInfo.asm`). Both Epson drivers are built by
`geos_dotmatrix_driver` of `Driver/Printer/DotMatrix/DotMatrix.cmake`
with the `PrintCom` files they share.

**The other Epson style drivers** (`Driver/Printer/DotMatrix`), first
the 9-pin ones:
`epmx9.geo` (Epson MX), `eplx9.geo` (Epson LX, color), `eprx9.geo`
(Epson RX), `bchip9.geo` (BlueChip), `diconix9.geo` (Diconix ink jets),
`star9.geo` (Star) and `grpr9.geo` (IBM Graphics, color). Each takes
the groups of `PrintCom` files its manager's `printcom*.asm` include,
named alike in `DotMatrix.cmake` (`DOTMATRIX_BASE`, the Epson or IBM
job, color or none, the 9-pin cursor, the FX or MX graphics), and the
files that differ:
- the X position by a tab stop at the column of 10 pitch
  (`cursorSetCursorTab72.c`) or by spaces from where the head is
  (`cursorSetCursorSpace72.c`, with `textPrintStyleRunAddX.c` keeping
  the head's X), the units 1/144", 1/216" or 1/288"
  (`cursorConvert144.c`, `cursorConvert288.c`);
- the MX graphics: 8 pins a pass, interleaved down only
  (`graphicsHi8IntY.c`, `graphicsMed8IntY.c`), the Star's swath in
  1/144" (`graphicsPrintSwath144.c`);
- the IBM job (`jobStartDotMatrix.c`: the device's custom entry routine,
  no paper-out defeat; `jobPaperPathNoASFControl.c`), the BlueChip's
  country codes (`textLoadBchipSymbolSet.c`), the IBM Graphics styles
  (`grpr9Styles.c`: overline, no italic).

The late model 24-pin drivers `nec24.geo` and `epshi24.geo` and the
48-pin `epson48.geo` share the LQ2 cursor (`DOTMATRIX_LQ2_COMMON`: X
absolute in 1/60", line feeds as line feed characters of the spacing
`ESC +` or NEC `FS 3`, `cursorPrLineFeedSet.c`, 1/360"
`cursorConvert360.c`, the swath `graphicsPrintSwath360.c`). Their high
resolution is 360 x 360 dpi: two interleaves of 24 pins 1/360" apart,
each in two passes across (`graphicsHi24IntXY.c`; the NEC's `FS Z`), or
one pass of 48 pins (`graphicsHi48.c`, `rotate48.c`, `ESC * 73`).

The IBM style drivers `prop9.geo` (Proprinter 9-pin), `propx24.geo`
(Proprinter X24, 360 x 180 dpi), `ppds24.geo` (PPDS 24-pin, 360 x 360
dpi in two interleaves, the custom exit `customPPDS24.c` back to the
user settings, the page length on every path `pageStartForceLength.c`,
`pageEnd.c`) and `canon48.geo` (BJ-130, 48 jets) share the IBM job and
styles (`DOTMATRIX_IBM_COMMON`, `printcomIBMStyles.c` with overline,
`printcomIBMPPDS24Styles.c` with shadow and outline) and the 24-pin
graphics code `ESC [ g` (`graphicsIBMX24Common.c`: a byte count and the
mode, the drivers' graphics codes are the mode alone) with the swaths in
1/180" or 1/360" (`graphicsPrintSwath72To180.c`, `72To360.c`).
`jobEndDotMatrix.c` runs a device's custom exit as the asm does. A
driver may have several font files (Canon48: `FONTS` of
`geos_dotmatrix_driver`, `--fonts` of `dmdevinfo2c` repeated).

Three drivers speak no ESC/P: `oki9.geo` (Okidata: numbers in ASCII
with leading zeros `streamHexToASCIILeading0.c`, whose C name
`HexToAsciiStreamWrite0` takes the digits; tabs `cursorSetCursorTab72ASCII.c`;
7-pin graphics between `CR 1C 03` and `03 02`, the top in bit 0,
`rotate7Back.c`, every ETX doubled by `bufferOkiSendOutput.c`; no medium
resolution), `citoh9.geo` (C.Itoh 8510 and the Apple printers: X
absolute in 1/160" `cursorSetCursorAbsPitch.c`, line feeds in ASCII
`cursorPrLineFeedSetASCII.c`, graphics `ESC S dddd` with the top in bit 0
`rotate8Back.c`, the ribbon colors as ASCII digits
`colorIWMapRGBToCMYK.c`) and `tosh24.geo` (Toshiba: the asm files are
`toshiba24*`, `PREFIX` of `geos_dotmatrix_driver`; 1/48" `cursorConvert48.c`,
columns of four six-pin bytes `rotate24Into4.c`, `rotate2pass24Into4.c`).
As in the asm, the Toshiba rotation does not clear the byte between its
groups of six lines (the two bits above them keep the lines before), the
19 lines of a band end at the head's bottom pin, a band is followed by a
line feed of 5/48" for its 19/180", and the last part band by none (the
asm multiplied its lines by 0). The spooler maps a graphics mode the
device has not (the Okidata's and the C.Itoh's medium, offset 0) to one
it has, better ones first (`AvailableMode`, `processThread.c`); in DOS16
the print dialog offered only the device's modes.

The color DeskJets: `dj500c.geo` (CMY: the DeskJets with
three colors, 22 of them from the 500C to the 1600C, a CMY one without
color correction, the PaintJet XL300 with the PJL entry and exit of
`customPaintJetXL300PCL.c`) and `mercury.geo` (KCMY: 19 from the 550C to the 1600C
with four), the PCL job, page and cursor of the DeskJet without text and
styles (`printcomNoText.c` and `printcomNoStyles.c` give the routines the
cursor and page code call, as the asm's stubs). A scan line goes as its
planes, `ESC * b # V` each in the order of the palette (`ESC * r -3 U`
cyan, magenta, yellow; `-4 U` black first), from the planes of the swath
(yellow, cyan, magenta, black: `graphicsPrintSwathPCLCMY.c`,
`graphicsPrintSwathPCLKCMY.c`), then `ESC * b 0 W` of
`Pr1ScanlineFeed`, all TIFF compressed or not. A custom entry of
`jobStartPCL.c` that went on past the reset (`InitPState`) returns
`PR_CUSTOM_AT_INIT_PSTATE`. The color correction tables
(`correctDJ500C.asm`, `correctDJ550C.asm`) are not ported, nor is the
options box.

`canonbjc.geo` (Canon BJC-1000, -2000 and the GlobalPC ones, monochrome,
CMY and CMYK): the raster mode of the BJ printers, each command `ESC (`
with a letter and a 16-bit length, low byte first. The job resets the
printer, sets PackBits and a CMYK raster of a bit, the resolution (180
or 360 dpi, no medium one) and the quality (draft in the low
resolution); a scan line goes as its planes (`ESC ( A` with the ink
letter, yellow, cyan, magenta, black of the swath; black alone of a
monochrome one), a plane without ink not at all, then the raster skip
`ESC ( e` of a line (`graphicsCanonBJC.c`, PackBits counted as the
asm). The paper comes from a sheet feeder (`pageStartASFOnly.c`).
`canonrgb.geo` is not ported: it hands RGB rasters to Canon's library
`rgb2cmyk` (`CLRGBData`, `CLRasterData`), whose source is not in the
repository.

`quietjet.geo` (HP QuietJet, QuietJet Plus): the PCL job, page and
cursor in 1/192" (`cursorConvert192.c`), the dot matrix text with its
fonts and the styles NLQ, bold and underline (`quietjetStyles.c`),
raster lines uncompressed at 96 and 192 dpi (`graphicsPCLScanline.c`; a
white one as a raster line of a zero byte). `dmdevinfo2c` knows
`TP_21_3_PITCH`, and `TP_24_PITCH` has the value of
`CInclude/Internal/printDr.h` (0xd6, not 0xc2).

`lbp.geo` (the Canon LBP-4, -8 and -1260 in CaPSL): ISO 6429 control
sequences with the numbers in ASCII. The job enters the ISO mode, sets
the copies (`CSI n v`), the tray (`CSI n q`), the paper (letter, legal,
A4 and B5 by their code, others by their size in dots, for which the
printer asks the user) and the full paint mode in 1/300"; the cursor is
absolute (`CSI y ; x f`); the fonts are scalable, with their size in
dots and their pitch (`textSetFontCapsl.c`; the pitch is the
`TextPitch` value of the spooler); seven styles (`printcomCapslStyles.c`). A band
goes as a raster image of its live bytes (`graphicsCapslCommon.c`): the
cursor to the first byte with ink of any line (`CSI x \``), then `CSI
count ; width ; dpi . r` and the lines from there to the last byte with
ink of any line; after a band the cursor moves down absolutely
(`graphicsPrintSwath300.c`). `ctlcodes2c.py` takes tables of codes of a
stride (`pr_codes_SetGraphics`, indexed by the mode), `dmdevinfo2c`
constants with `shl` and `shr`.

`dumb.geo` and `diablo.geo` (Driver/Printer/Ascii): text only, no
graphics (`printcomNoGraphics.c`). Dumb sends the plain ASCII, the X by
spaces, the Y by line feeds of 1/6" (`cursorPrLineFeedDumb6LPI.c`:
1/48" units rounded to 8). The Diablo 630 adds the pitches of its wheels
(`ESC Q ESC US n`, n the HMI + 1), bold, underline and italic as the
second ribbon color, the X by an absolute tab (`ESC HT n`). Two asm
bugs are not ported: the counts of the Diablo pitch codes are one too
big (the asm sent the next code's count byte with them; `ctlcodes2c.py`
corrects them, `SHORT_CODES`), and `PrSetPaperPath` sent the bin byte
of the ASF without a code before it (now only after one). `dmdevinfo2c`
takes a label right before a `FontEntry` as a second name of it.

The control codes and the constants of these drivers come from the asm
by `Port32/tools/ctlcodes2c.py` (`printcomDriver.h`,
`*ControlCodes.c`, checked in). Labels without bytes of their own share
the next label's codes; codes of count 0 send nothing, but routines
that send an argument after them still do (the Star's empty ASF codes
send the bin number alone, as the asm).

**The HP DeskJet driver** (`Driver/Printer/HP/Deskjet`, `deskjet.geo`,
protocol 5.0, from `deskjet32.gp`), the first PCL driver:
`deskjetControlCodes.c` and the `PrintCom` files of
`deskjetManager.asm`, built by the same `geos_dotmatrix_driver`.
- **Tables.** `dmdevinfo2c` reads the symbol set list of an info
  resource (the control codes by `PrinterSymbolSet`, indices into
  `printFontCommands` as the font commands), drivers without a font
  file (the PCL NLQ list is an empty list in the info resource; the
  fonts are the printer's) and `ifdef`/`ifndef`/`else`/`endif` with no
  symbol defined (`GPC_ONLY` lists one device only).
- **PCL.** Positions in 1/300" (`cursorConvert300.c`, both coordinates
  in `PS_cursorPos`, `ESC * p # x # Y`). A code with a number is
  zero-terminated with `#` where the number goes in decimal
  (`WriteNumCommand`, `HexToAsciiStreamWrite`). The job sets the page
  length in lines of 1/8" from `PS_customHeight` and the input path
  (manual 2, trays 1, 1, 4, 6). The text selects the printer's
  resident fonts by spacing, pitch, height, style, weight and typeface
  (`textSetFontPCL.c`, `fontPCLInfo.c`); the PCL style run sets the font
  and its styles together (`PrSetFontStyle`).
- **Raster.** One scan line a band: `ESC * t # R`, `ESC * r 1 A`, each
  line without its trailing white bytes as `ESC * b 0 m # W` or, with
  bit 1 of `PUID_compressionMode`, TIFF PackBits (`ESC * b 2 m # W`), a
  white line one zero byte; `ESC * r B`. The PackBits runs come from a
  plain encoder (`graphicsPCLTIFF.c`): they decode to the same bytes as
  the asm's, the packets may differ.
- Not ported: the options box and the gamma correction tables of the
  medium and high resolutions (`GP_colorCorrection` 0).

**The HP PCL 4 driver** (`Driver/Printer/HP/Pcl4`, `pcl4.geo`, from
`pcl432.gp`), the LaserJets and 63 other devices of 13 info resources:
`pcl4ControlCodes.c`, `pcl4Tables.c` (the escape
`DR_PRINT_ESC_SET_COPIES`) and the `PrintCom` files of
`pcl4Manager.asm`; `printcomDriver.h` defines `PCL4MODE`, which turns on
the PCL 4 parts of the shared job files.
- **Job.** The device's custom entry routine before the reset and its
  exit routine instead of the reset at the end (PPDS to PCL and back,
  PJL with or without a message on the display, the total reset):
  `PI_customEntry`/`PI_customExit` are indices into
  `printCustomRoutines`, which `dmdevinfo2c` emits for every driver
  (`PrintCustomRoutine`, `printcom.h`). Uncollated copies are the
  printer's (`ESC & l # X`, the job's `JP_numCopies` set to 1), duplex
  `ESC & l # S` before the input path, the soft fonts and macros deleted
  by `PUID_initMemory` (0 all, 1 the temporary ones, 0FFh none), no
  page length for envelopes.
- **Raster.** By the printer's memory (`PUID_amountMemory`, megabytes
  as BBFixed, plus the mode's share) and `PUID_initMemory`
  (`printMethods`): a swath as one raster (`ESC * r 1 A`, each line
  without its trailing white bytes) or as the runs of its lines, split
  at 25 white bytes or more, each run a raster at its place
  (`ESC * p # Y`, `ESC * p # X` in 1/300"), white lines not sent.
- **Soft fonts.** On a printer of soft fonts (all but `PS_DUMB_RASTER`)
  the text modes print in fonts GEOS draws: a font for each face, size,
  style (underline is the printer's) and optional attributes, its
  64-byte header from the font's metrics at the size in dots
  (`GrFontMetrics`, `GrCharMetrics`), each character drawn by the font
  driver into a monochrome bitmap the first time a page uses it and
  sent as an HP character in bands of at most 16 KB (`ESC * c # E`,
  `ESC ( s # W`), spaces as moves (`ESC * p + # X`), the fonts deleted at
  the end of the page (`ESC * c # D`, `ESC * c 2 F`); within the limits of
  the device's `DownloadProperties`, beyond them the resident font.
  Port32 differences: the header's symbol set is big-endian (the asm
  stored PC-8 little-endian) and its font ID 0 (never set in the asm);
  a character's bands round up (the asm's sent fewer lines than its
  header says); an empty character is 8 by 1; a character's flags are a
  byte array; the bitmaps' VM file is a temporary file of `SP_SPOOL`.
- Not ported: the main and options boxes.

**The PostScript driver** (`Driver/Printer/PScript`, `pscript.geo`,
protocol 5.0, built from `pscript32.gp`):
- **Device tables.** `Tools/psdevinfo2c` makes them from the
  asm at build time (`pscriptDriverInfo.asm` without `GPC_ONLY`, and
  the `*Info.asm`): 109 devices on 20 info resources. Each is a
  `PrinterInfo`, its `GraphicsProperties`, the `PSInfoStruct` and the
  prolog in a row, so there is one copy of the device data. A compile
  time check keeps the `PSInfoStruct` right after the properties.
- **Records are filled by position, as esp did.** The asm writes the
  paper input as `<MF_x, TF_x, ASF_x>`, but the fields are `PIO_MANUAL`,
  `PIO_ASF`, `PIO_TRACTOR`. So the TF value lands in `PIO_ASF` and the
  ASF value in `PIO_TRACTOR` (`0x21` for most devices), and the tables
  keep that.
- **Custom routines.** `PI_customEntry` and `PI_customExit` are numbers
  (`PSC_*`, `pscript.h`) instead of code offsets. The UI fields are 0:
  the print UI is not ported, so `DR_PRINT_GET_MAIN_UI` and
  `GET_OPTIONS_UI` return no tree, and `EVAL_UI` and `STUFF_UI` do
  nothing.
- **The job.** `eps.geo` is loaded from `SP_IMPORT_EXPORT_DRIVERS` per
  job and called through `TR_*` (§13v). The job then writes:
  - the header from the `JobParameters` (the copies are PostScript's
    unless collated);
  - the device's prolog;
  - `SYSTEM/devpatch.ps`, which the asm wrote with `FileWrite` to the
    stream block's handle and which now goes through `TR_EXPORT_RAW`;
  - the PJL (LaserJet 4) and tray codes (IBM 4019) of the custom
    routines;
  - `DR_PRINT_ESC_SET_PAGE_TRANSFORM` (`SPT`, `SPS`) and
    `DR_PRINT_ESC_PRINT_GSTRING` through `EPSExportLow`.
- **Numbers.** The driver formats them itself, with its own fraction
  tables (they differ from the library's in the last entries).
- **Not ported:**
  - `DR_PRINT_SWATH` is an error until the library has
    `EPSExportBitmap`;
  - the host integration printer's temp file and ps2pdf: the host
    prints through the CUPS port driver (§13v, GAPI-Concept.md).

`CInclude/Internal/streamDr.h` is the C form of `streamDr.def`, for the
callers of stream drivers (the printer drivers, `eps.geo`, the CUPS
driver).

ctest `driver.pscript` loads `pscript.geo` from `SYSTEM/PRINTER`, with
`eps.geo` in `SYSTEM/IMPEX` and a `devpatch.ps`. It drives a job as the
spooler would and checks:
- the device and its info, the mode, the stream, the color format and
  the paper path;
- the header, the device prolog, the patch;
- the print area and the margins;
- a page with a sheared page transform and a graphics string;
- the ends;
- an unknown escape, a swath and an unknown function;
- a second job on the LaserJet 4 with PJL before and after and
  collated copies left to the spooler.

Where Ghostscript is installed, the output must run through it without
an error.

### 7.7 The power management driver (`Driver/Power`, P4)

The interface is `Internal/powerDr.h`, the C form of `powerDr.def`, with
the function numbers and records of DOS16. DOS16's kernel called the
driver when the CPU had nothing to do (`DR_POWER_IDLE`, from `Idle`) and
after the interrupt that ended it (`DR_POWER_NOT_IDLE`). The C kernel
does the same: the boot, when it has loaded the default power driver,
sets `ghal_idle_set_hook(KernelPowerIdle)`, and `ghal_idle` calls the
hook with the critical section released and interrupts on, before it
waits (dos32: instead of its short spin; elsewhere before the condition
wait). `KernelPowerIdle` calls `DR_POWER_IDLE` of the default driver;
`Dispatch` (`Thread/threadThread.c`) calls `DR_POWER_NOT_IDLE` once a
thread can run again after an idle spell. The hook runs on the stack of
the thread that blocked last with no thread to run: a driver's idle must
not block (no semaphores, no init file, no calls to other threads). The
screen saver still offers it the long term idle (§13j).

`MSG_PROCESS_CALL_ROUTINE` (`Object/objectProcess.c`, the drivers'
`CallRoutineInUI`): the `@stack` parameters in declaration order
(`dataDI` ... `dataAX`, `routine`, §5); the process thread calls
`routine(ax, bx, cx, dx, si, di)` with the words (the asm passed them in
registers). Words only: a handle does not fit (32-bit handles), so the
power drivers pass their strings by index.
`hostpwr.geo` (`Driver/Power/Host/hostPower.c`) is the host's, new in
Port32. DOS16 had a driver per machine: APM BIOSes, palmtops, and
NoPower as the template. On a host the power is the host's, and
`gapi_power_status` (`gapi.h`) says what it is: on the mains or not,
the machine's batteries, the charge and time left, and whether the host
calls the battery low. On dos32 GAPI asks APM (int 15h/530Ah), as the
APM drivers asked the BIOS. On Linux it reads `/sys/class/power_supply`:
supplies of type `Mains` and `Battery`, without those of scope `Device`
(a mouse's or a headset's battery). Several batteries count together:
their energy (or charge) now over full, and the time left as energy
over power while discharging; without energy values, the mean of their
capacities.

- **`DR_POWER_GET_STATUS`** reads GAPI on each call:
  - `PGST_POWER_ON_WARNINGS`, `PGST_POLL_WARNINGS`: `PW_MAIN_BATTERY`
    once when the battery became low away from the mains, again only
    after it was not low; bx `PW_MAIN_BATTERY` when there is a battery;
  - `PGST_STATUS`: `PS_AC_ADAPTER_CONNECTED`, `PS_CHARGING`; bx has the
    bits the host knows;
  - `PGST_BATTERY_CHARGE_MINUTES`, `PGST_BATTERY_CHARGE_PERCENT` (0 to
    1000) in dx:ax; carry when the host does not know.
- **`DR_POWER_DEVICE_ON_OFF`**: every device may be on, since the host
  powers them. `DR_INIT` hooks `SST_DEVICE_POWER`, as `PowerInit` did,
  and `DR_EXIT` unhooks it.
- **`DR_POWER_ON_OFF_NOTIFY`, `DR_POWER_ON_OFF_UNREGISTER`** keep up to
  eight routines (`DR_farPtr`, a `PowerNotifyRoutine`).
- **`DR_POWER_LONG_TERM_IDLE`** returns carry clear, so the screen saver
  blanks the screen; the host decides when to sleep.
- `DR_POWER_SET_STATUS`, the passwords and `DR_POWER_ESC_COMMAND` return
  carry: not supported.

Not yet: the warning to the user. DOS16 polled the battery from a timer
and showed a dialog in the UI thread; that comes with the UI library.
Also not yet: calling the on/off routines when the host suspends.

ctest `driver.power` boots with `[system] power = hostpwr.geo`. It
checks the default driver and the hooked `SST_DEVICE_POWER`, and, on
Linux, a stand-in for `/sys/class/power_supply` (`$GAPI_POWER_SUPPLY`):
- the mains off, a low battery discharging, and a mouse's battery that
  does not count;
- the warning once, and again after it was not low;
- on the mains and charging;
- a battery with only a capacity, and no supplies at all.

It also checks the eight on/off routines, the long term idle,
unsupported calls, and that `GeodeFreeDriver` unhooks. The test covers
the notifications too (§13u).

**The DOS power drivers in C** (2026-12-12), one C file beside each asm
file; the 16-bit build keeps the asm:

- `Common/`: `powerCode.c` (`PowerInit`: the battery poll timer and the
  `SST_DEVICE_POWER` hook; `PowerExit` also unhooks it),
  `powerBattery.c` (the poll, a warning dialog per bit),
  `powerUtils.goc` (`CallRoutineInUI` on `MSG_PROCESS_CALL_ROUTINE`,
  `DisplayMessage` on `MSG_GEN_APPLICATION_DO_STANDARD_DIALOG`, one
  dialog at a time, the responses to a queue of the driver's). The asm's
  assembly flags are a `PowerCommonConfig`; the driver supplies
  `PowerStrategy` and `PowerString(index)` (its `StringsUI` chunks by
  index). PCMCIA is not ported: there is no PCMCIA library.
- `NoPower/` (`nopower.geo`, every host): no warnings, no status; the
  long term idle asks for the password; "[power] showDevices" notes the
  first opening of a port.
- `hltpwr/` (`hltpwr.geo`, dos32): `DR_POWER_IDLE` runs `sti; int 28h;
  hlt; retf` in conventional memory in real mode (`ghal_dos_call`, DPMI
  0301h): HLT is privileged in protected mode under DPMI.
- `APMCommon/` with `APM11/` (`apm11.geo`) and `APM10/` (`apmpwr.geo`,
  `APM_MINOR_VERSION` 0 and the same `apm10Poll.c`), dos32: the real
  mode APM interface through `ghal_dos_int` (int 15h, 53xxh) under
  `ghal_hostlock` (the asm's `SysLockBIOS`). The suspend the asm did in
  the idle call is handed to the UI thread (`CallRoutineInUI`): the idle
  hook must not block. Without a UI it stays pending.

Fixed asm bugs (each named in its C file): NoPower's passive serial
ports used the active table (non-EC); APM's battery time in seconds left
the remainder in dx; an eleventh on/off routine was taken into a table
of ten; an escape command one past the table was called; the device
units were not checked (a passive serial unit indexed far off).
Kept: every BIOS suspend request counts as a press of the on/off button
(`APMCheckForOnOffPress` has no code for a PC); `APMReadRTC` is empty,
and the clock after a suspend is the host's.

ctest `driver.power.nopower` (every host), `driver.power.hltpwr`,
`driver.power.apm11`, `driver.power.apm10` (dos32, `test_pwrdrv.c`):
QEMU's SeaBIOS has APM 1.2, so APM10 refuses it as the asm did; APM11
connects, reads the version, the AC line and the events, keeps the
devices and stops the long term idle while a restricted one is on. The
suspend is only asked for: the test machine is never suspended.
`kernel.msg` checks `MSG_PROCESS_CALL_ROUTINE`.

### 7.8 The stream driver (`Driver/Stream/stream.c`, P4)

`stream.geo` (beside `stream.asm`) makes the streams other drivers work
on: a circular buffer of up to 32767 bytes in a block of its own,
reader and writer side each with a counting semaphore (bytes to read,
room to write), a lock, an error and a data notifier with a threshold.
`CInclude/Internal/strDrInt.h` is `strDrInt.def` in C: `StreamData`
with `SD_reader`/`SD_writer` (`StreamSideData`), the notifiers, the
state; the sound library and the sound drivers use it directly.

- The token of a stream is the handle of its block (the asm: the
  segment, or a virtual segment for a movable block). `StreamDataOf`
  gives the structure; `SSD_ptr` and `SD_max` stay offsets in the
  block, the buffer starts at `SD_DATA_OFFSET`.
- The semaphores in the structure are the kernel's (`KSem`,
  `CInclude/Internal/semInt.h`): `KSemInit`, `KSemP` (timeout 0 is the
  asm's `PTimedSem` with 0), `KSemV`, `KSemAdd` (n units at once, for
  the bulk copies), `KSemVAll` (`VAllSem`), exported to drivers.
  Interrupts off is `ghal_crit`. `SD_closing`, the asm's queue the
  destroyer blocks on, is such a semaphore: a wake-up before the block
  is kept, as `WakeUpLongQueue` kept it.
- Notification routines are C functions of `streamC.h`'s types
  (`StreamGeneralNotifyRoutine`, `StreamSpecialDataNotifyRoutine` for a
  threshold of 1); the asm passed `dx` = token and `bx` = segment as
  well. A message carries `StreamNotifyMessageParams` (count or error,
  token, side). `DR_STREAM_SET_NOTIFY` takes the routine in
  `DR_farPtr`, the destination of a message in `DR_cx` (handle) and
  `DR_dx` (chunk).
- The driver is a library too (`stream32.gp`: `type driver, library`):
  `StreamNotify`, `StreamWriteDataNotify`, `StreamReadDataNotify`,
  `StreamShutdown`, `StreamFree` and `StreamStrategy` are imported with
  `library stream` (glue's `driver stream`; gpgeode reads `library`
  lines only).
- ctest `driver.stream`: creation, bulk and byte transfers across the
  end of the buffer, non-blocking short transfers, data notifiers with
  a threshold and the ack, the special reader, errors, flush, blocking
  transfers between two threads, destroying with `STREAM_LINGER` and
  with `STREAM_DISCARD` while a reader waits.

### 7.9 The host sound driver (`Driver/Sound/Host`, P6)

`hostsnd.geo` is the sound library's driver (section 13aa) on the host's
audio, `ghal_audio` (GHAL-Concept.md 4.8: PipeWire on Linux), as the
Sound Blaster driver is on the card. `[sound] synthDriver =
hostsnd.geo`.

- **16 FM voices** played from the Sound Blaster driver's instruments:
  `sbigen` (`Tools/sbigen`) makes the `InstrumentTable` of
  `soundblasterVoice.asm` (175 SBI patches, the 128 melodic ones and the
  percussion) C at build time. Each voice is two operators synthesized as
  the OPL2 plays them: frequency multiple, the four waveforms, the
  envelope at the chip's attack and decay/release rates (attack 0: the
  operator never sounds; decay 0: it holds), sustain held or released
  on (EG type), total level in 0.75 dB steps, tremolo and vibrato, the
  modulator's feedback, FM or additive. The volume of a note sets the
  carrier's total level as `SBDVoiceOn` did. Not modelled: key scaling.
  Caller tables of their own (a far pointer in the asm) are not
  supported: the patch is taken from the standard table.
- **2 DACs** for sample streams: 8-bit PCM, mono or stereo (as mono),
  2000 to 48000 Hz, interpolated to the mix's rate; no ADPCM. The
  stream's size is a fifth of a second. The DAC reads its stream in the
  audio interrupt and tells the writer when there is room, and once when
  it ran empty (the library's "drained").
- **The mix**: mono, 16 bits, 44100 Hz, made in the `GHAL_IRQ_AUDIO`
  interrupt (inside `ghal_crit`, where the library's timer routine calls
  the voice functions too), scaled by the master volume (the only mixer
  setting). The stream plays only while there is sound: a note or an
  attached DAC starts it, a second of silent output pauses it. About
  50 ms of latency (the ring).
- `HOSTSND_GET_AUDIO` (0x7e00, for tests): `DR_farPtr` the `ghal_audio`,
  for its tap.
- No libm in a geode: the sine and attenuation tables are computed at
  the start by rotation and multiplication.

ctest `driver.hostsnd` (Linux), on `ghal_audio` "null", heard through
the tap: the stream paused while silent; a flute's A at 441.0 Hz by
autocorrelation; a softer note softer; silence after the release and
the stream paused after a second of it; a snare drum and a chord of
three voices; master volume off; a 200 Hz square wave of half a second
through a sample stream at 8000 Hz, its length and pitch.

### 7.10 The PC's sound drivers of dos32 (`Driver/Sound/SoundBlaster`, `Standard`, `Driver/DMA/DOSReal`)

On dos32 the DOS drivers of the card stay (GHAL-Concept.md section 5),
ported to C one file per asm file beside it, the hardware through
`ghal_io` and `GHAL_IRQ_HW`; built for dos32 only.

- **`standard.geo`** (the PC speaker): timer 2 of the 8253 as a square
  wave, the 8255's port B gating it to the speaker; one voice, no DAC.
  The sound library's default driver.
- **`sblaster.geo`** (`[sound] synthDriver = sblaster.geo`): BLASTER's
  A, I, D (default 220h, 7, 1); the DSP reset, the OPL2 at base + 8 with
  its 9 voices and the 175 instruments of `soundblasterVoice.asm`
  (`sbigen -n sbInstruments`), the 8-bit DAC on DMA: 8-bit PCM of
  Geoworks at 4000-23000 Hz, a block of a tick (rate / 60) per
  interrupt. The asm let the 8237 read the stream itself; a GEOS block is
  not DMA-able in Port32, so the 8237 reads a mirror of the stream's
  buffer in conventional memory (`ghal_dos_mem_alloc`,
  `GHAL_DOS_MEM_DMA`), auto-initialized over it as the asm did over the
  stream; each block is copied into it before the DSP plays it. The
  interrupt is a `GHAL_IRQ_HW` handler (GHAL sends the EOI). The
  stream's routine notifier gets the stream from the driver (a 32-bit
  token does not fit its data word). Kept from the asm: only Geoworks'
  8-bit PCM without a reference byte is found (the format compared
  with the manufacturer), `DRE_SOUND_DAC_FLUSH_DAC` masks DMA channel 0.
  Not kept: the DSP's ports moved by every new initialization
  (`DRE_SET_DEVICE`, `DR_UNSUSPEND`), the vector left hooked at exit.
- **`dosreal.geo`** (SYSTEM\DMA, `CInclude/Internal/DMADrv.h`): the 8237s;
  buffers as real-mode segment:offset, conventional memory being
  physical 1:1. The kernel's `SysGetConfig` has `SCF_2ND_IC` (every 486
  has the AT's second controllers): channels 5-7 are there.
- Device tables: `DriverDevices` (7.2) for the preferences;
  `DRE_TEST_DEVICE`/`DRE_SET_DEVICE` look the names up in the drivers'
  own tables.

ctest `driver.sblaster` (djgpp, `dosrun.sh` with `DOSRUN_SB16`: QEMU's
Sound Blaster 16 and OPL2 to the audio backend none): 9 voices and a
DAC found, notes played, two seconds of 8000 Hz PCM through the DAC
(121 interrupts in 1.99 s, the 8237 reading), the PC speaker's timer 2
and gate. The same program on 86Box's Sound Blaster 16 (muted,
`Port32/tools/86box-run.sh`'s machine) gives the same.

## 8. Kernel heap (`Library/Kernel/Heap`, P4)

The C kernel starts with the handle table and the memory block API of
`heap.h` (`heapHandle.c`, `heapHigh.c`; fatal errors in
`Sys/sysError.c`, internal interfaces in `Library/Kernel/kernelC.h`).

- **Handles** are the index of their entry times 16: 0 stays the null
  handle and handles keep the alignment they had as offsets into the
  16-bit handle table. The table grows in pages of 1024 entries (up to
  16M handles); entries never move. Memory handles have type `HT_MEM`,
  the other handle types keep the signatures of `heapInt.def`.
- **Blocks** are one GHAL block each (`ghal_mem_alloc`, as
  `GPMI_CALL_ALLOCATE_BLOCK` in the PM kernel). A block does not move,
  except through `MemReAlloc`. There is no compaction and no swapping;
  discarding frees the data and keeps the handle. `MemLock` on a
  discarded resource of a geode builds it again from the geode's module
  data and relocates it, as the asm loads it from the geode file
  (`GeodeReloadResource`); on any other discarded block it returns
  `NULL`. `MSG_PROCESS_OBJ_BLOCK_DISCARD` discards an object resource
  (the asm's `ProcessBlockDiscard`, with its EC checks).
- **Sizes stay words** (64K per block): LMem chunk handles are 16-bit
  offsets, and big data lives in HugeArrays and VM files.
- **`MemGetInfo` returns a `dword`** under `GEOS_PORT32`, so the owner
  (a 32-bit handle) fits. `MGIT_ADDRESS` is a fatal error (no segments;
  use `MemDeref`).
- **Fatal errors** keep the names of `kernelErrors.def`, not their
  numbers; the C kernel reports them by name (`KernelFatal`).
- `HandleP`/`HandleV`, `MemPLock`/`MemUnlockV` and `MemThreadGrab`
  use a semaphore in every handle entry (section 9).
- **Shared and exclusive locks** (`MemLockShared`, `MemLockExcl`,
  `MemUnlockShared`/`MemUnlockExcl`, `MemUpgradeSharedLock`,
  `MemDowngradeExclLock`): the handle's semaphore is held by one writer
  or by the group of sharers, counted in `HE_nesting`. A sharer joins a
  group that holds it, takes a free semaphore, or waits. Sharers wait
  on one kernel queue and all look again when a block is released or
  downgraded (the asm woke them on the handle's queue). Writers wait on
  the handle's semaphore. An upgrade by the only sharer happens at
  once. Otherwise the shared lock is dropped and the exclusive lock is
  waited for, as in the asm. `MemLockFixedOrMovable` returns the pointer,
  because there are no virtual segments.
- **`MemModifyOtherInfo` takes a `dword`** under `GEOS_PORT32`: the
  other info may hold a thread handle (exec thread, grabbing thread).

ctest `kernel.heap` covers allocation, locking, resizing (zero fill),
discarding, fixed blocks, reference counts, owners, 5000 handles and the
error checks (caught with `kernelFatalHook`) on all hosts, dos32 with
both DJGPP and Open Watcom.

## 9. Threads and semaphores (`Library/Kernel/Thread`, P4)

GEOS keeps its own scheduler (GHAL-Concept §4.1); the GHAL runs the
contexts (`ghal_ctx`).

- **`ghal_ctx`**: exactly one context runs; `ghal_ctx_switch` stops the
  caller and runs the target. The `ghal_crit` nesting belongs to the
  context. linux: one host thread per context and a baton (no
  `pthread_exit`; an ended context returns from its thread function).
  dos32: own stacks and one small stack switch routine (DJGPP and Open
  Watcom); Watcom's stack check limit `_STACKLOW` is switched with the
  context, so stack overflow checks keep working per thread.
  `ghal_idle` waits for the next interrupt when no thread can run;
  `ghal_irq_active` tells the kernel it must not switch.
- **Threads** are `SIG_THREAD` handles with a `KThread`. The run queue is
  ordered by priority (lower number first, FIFO within a priority). A
  thread switches when it blocks, ends, yields, or when a thread of
  better priority becomes ready outside interrupt code. Not yet: time
  slices and CPU usage (with the timer), the `ThreadDestroy`
  acknowledgement (with messages), event queues, exceptions.
- **Stacks**: the 16-bit stack sizes are too small for 32/64-bit code;
  every context gets at least the GHAL minimum (dos32 64K, linux 256K).
- **Semaphores** (`ThreadAllocSem`, `ThreadPSem`, `ThreadVSem`,
  `ThreadPTimedSem`) and **thread locks** (`ThreadGrabThreadLock`, nested
  per thread) are `SIG_SEMAPHORE` handles; the waiting threads are queued
  by priority. Timeouts are in ticks (1/60 s) of the GHAL clock;
  timeout 0 does not block.
- **`ThreadGetInfo` returns a `dword`** under `GEOS_PORT32` (thread and
  queue handles are 32 bits). `TGIT_PRIORITY_AND_USAGE` gives the base
  priority and the recent CPU usage, as the asm; the current priority
  is their sum (at most `PRIORITY_IDLE`).
- **Thread-private words** (`Thread/threadPrivate.c`): `ThreadPrivAlloc`
  gives a geode a range of the 16 words every thread has, first fit.
  The words of an exiting geode are freed. The asm read them at
  `ss:offset` in the `ThreadPrivateData`. A Port32 thread keeps them in
  its `KThread`, read through `ThreadPrivData(offset)` (`thread.h`,
  `GEOS_PORT32`). An offset is never 0, because 0 means no room.
- `ThreadSetError` sets what `ThreadGetError` returns.

ctest `kernel.thread` covers turn taking, priorities and preemption,
yield and `ThreadModify`, release of ended threads, nested thread locks
and `MemThreadGrab` between threads, `MemThreadGrabNB`, timed P and the
error checks; `ghal.core` covers `ghal_ctx` on every host.

## 10. LMem (`Library/Kernel/LMem`, P4)

`LMem/lmemCode.c` keeps the block layout of the asm kernel: header,
handle table at `LMBH_offset` (a chunk handle is the offset of its
entry; 0 is a free handle, `0xffff` a chunk without data), then the
chunks, each with a size word (data size + 2) right before its data.
That is the layout `goc -cg` describes (section 4), and
`LMemCreateResourceBlock` builds a resource's block from its
`GocResource`: header, handle table, chunks in handle order, the two
parts of a chunk one after the other.

- **Chunk data is aligned to 8** (objects hold pointers and 64-bit
  optrs): every chunk occupies a multiple of 8 bytes including its size
  word, and the heap starts where the first chunk's data is 8-aligned.
- Free chunks are linked through their first word, sorted by address and
  merged with free neighbours; a free chunk's size word is its whole
  slot. Allocation is first fit, then compaction, then growing the block
  (with some padding). Blocks stay below 64K.
- Chunks move (compaction) and the block may move when it grows, as in
  the asm kernel: dereference again after `LMemAlloc`, `LMemReAlloc`,
  `LMemInsertAt`. `LMemReAlloc`/`LMemInsertAt` return TRUE on failure
  (with `LMF_RETURN_ERRORS`; otherwise `LMEM_CANNOT_ALLOCATE` is fatal).
- Object blocks (`LMF_HAS_FLAGS`): handle 0 is the flags chunk, one
  `ObjChunkFlags` byte per handle; it grows with the handle table.
  `MemAllocLMem(LMEM_TYPE_OBJ_BLOCK)` makes the running thread the exec
  thread, as in the asm kernel.
- `LMemDeref` of a chunk without data returns `NULL`.
- `LMF_NO_HANDLES` (the ANSI C library's malloc heaps, section 13bf):
  no handle table, a chunk is the offset of its data, so chunks never
  move: no compaction, and `LMemReAlloc` resizes in place only (TRUE
  where the asm moved the chunk and returned its new offset in a
  register the C interface has no room for). `LMemAlloc`, `LMemFree`,
  `LMemDeref`, `LMemReAlloc`, `LMemGetChunkSize` take that offset.
- Not yet: `LMemSplitBlock`, GCN lists (they send messages). Object
  relocation: section 13.

**Chunk, element and name arrays** (`lmemChunkArray.c`,
`lmemElementArray.c`, `lmemNameArray.c`) keep the asm format: header
(`CAH_offset` bytes), fixed-size elements right after it, or for
variable-sized ones a table of `CAH_count` word offsets (from the chunk
start) and the elements. Element arrays start each element with a
`RefElementHeader` (24-bit reference count) and keep freed elements on a
free list (`EAH_freePtr`, `WAAH_high` = `0xff`), so tokens stay valid.
Name arrays are variable-sized element arrays of reference count, data
(`NAH_dataSize`) and name (no terminator).

- `RefElementHeader` is 3 bytes as in 16-bit GEOS (`WordAndAHalf`
  and `NameArrayElement` are packed, section 14.2): name and element
  arrays of DOS16 files are read as they are.
- `ElementArrayAddElement` has no size for variable-sized elements (the
  asm C stub passed none either): it serves fixed-size arrays;
  `ElementArrayAddElementSized` (Port32, exported) takes the size (name
  arrays, the text library's paragraph attributes).
- `ChunkArrayEnum` callbacks may delete or insert elements;
  `CAH_curOffset` holds the running enumeration's position.
- An element of size 0 has the offset of the next one: a pointer cannot
  tell them apart (`ChunkArrayPtrToElement`, `ChunkArrayInsertAt`), as
  in the asm kernel.
- **`goc -cg` writes the element count** of `@chunkArray` and
  `@elementArray` (the elements come first, the header counts them with
  `sizeof`); glue did that for the 16-bit backends, whose output is
  unchanged.

ctest `kernel.carray`: fixed-size arrays (insert, delete, range, enum
with deletion, sort), a random sequence on a variable-sized array
against shadows, element arrays (references, free list reuse, merging
in `ElementArrayElementChanged`, used index/token), name arrays and
`ArrayQuickSort`. `goc.resources` reads a goc `@chunkArray` through the
C kernel.

**EC heap and array checks** (`lmemErrorCheck.c`, `lmemChunkArray.c`):
`ECLMemValidateHeap` (geos.gp exports the asm's `ECLMemValidateHeapFar`
under that name) runs the asm's `LMValidate*` checks against the Port32
layout above, as `SysGetECLevel` asks (`ECF_LMEM`: sizes, handle table,
chunks, flags and classes of a relocated object block; `ECF_FREE`: the
free list; nothing inside `LMF_IN_LMEM_ALLOC`). Port32 writes no `0xcc`
into free chunks and chunk slack, so those byte checks are left out;
the output's `ECCheckOD` (`ECF_HIGH`) checks the handle's type only.
`ECCheckChunkArray` validates the heap, the chunk, and that the array
fills it (fixed size) or its offsets rise inside it (variable size);
it also checks that the chunk holds the header and the offset table.
Both do nothing without `ERROR_CHECK`. `sysECLevel` is 0 until
`SysSetECLevel`, so by default the heap check returns at once
(`ECCheckChunkArray` still checks the chunk and the array). ctest `kernel.carray` also breaks heaps and arrays on
purpose; `kernel.obj` checks the goc object blocks.
`ECCheckLMemObject` (objectErrorCheck.asm's `CheckLMemObject`, in
`lmemErrorCheck.c` beside `ECCheckClass` and `ECLMemValidateHandle`)
checks the chunk handle with `ECF_NORMAL` and, with `ECF_HIGH`, that
the block is a memory handle, no core block, `HF_LMEM`, in memory with
its own handle in the header, an object block, the handle valid and
the chunk neither free nor empty, a sane class, then the whole heap.
Given an optr, Port32 checks the handle before it reads the header
(the asm read `ds:[0]` first). `kernel.carray` expects each fatal error.

ctest `kernel.lmem` runs a random sequence of allocations, frees,
resizes, inserts and deletes against shadow copies and validates the
block after every step (`LMemValidate`), then object blocks,
contraction, the 64K limit and the error checks. `goc.resources` builds
the blocks of its goc resources with `LMemCreateResourceBlock` and finds
every chunk through its goc chunk handle.

## 11. Timer (`Library/Kernel/Timer`, P4)

`Timer/timerList.c` and `timerInt.c`: `TimerStart`, `TimerStop`,
`TimerSleep`, `TimerGetCount` and the timer interrupt.

- **Ticks** are 1/60 s of the GHAL clock (`KernelTicks`); the interrupt
  is `GHAL_IRQ_TICK` at 60 Hz (PIT/IRQ0 on dos32, a host thread on
  linux). `TimerGetCount` and the timeouts of `ThreadPTimedSem` use the
  same clock.
- **Routine timers** (`TIMER_ROUTINE_*`, `TIMER_MS_ROUTINE_ONE_SHOT`)
  pass the routine as `destObject` and its data as `msg` under
  `GEOS_PORT32` (`TimerRoutineOptr(fn)`, `TimerRoutine(word data, dword
  tickCount)` in `timer.h`); the routine runs in interrupt context, as
  in the asm kernel. Millisecond timers are rounded up to ticks.
- **Event timers** send their message from the interrupt (section 12):
  parameters `(dword tickCount, word id)`; for continual timers the id is
  the interval, as in the asm kernel.
- **Real-time timers** (`TIMER_*_REAL_TIME`): `ticks` is the
  `TimerCompressedDate` and `interval` holds the hour (high byte) and
  minute. They wait on a list of their own, sorted by that time. Every
  second the interrupt compares it with the clock, and so does
  `TimerSetDateAndTime`. Routine and event alike get
  `(TCD << 16 | hour << 8 | minute, id 0)`; the asm passed its handle
  and the time in registers.
- **Date and time** (`Timer/timerMisc.c`): when GEOS is the user's
  session (`[system] hostRole = session`, `Port32/GAPI-Concept.md` §2),
  `TimerSetDateAndTime` sets the host's clock through GAPI
  (`gapi_time_set_local`), as the asm set DOS's clock. That means DOS's
  clock on dos32. On linux it is systemd-timedated over GEOS's own D-Bus
  client (polkit may ask for the password), or `clock_settime` without
  timedated. It does not when the
  caller passes `TIME_SET_GEOS_TIME_ONLY` (0x20), and never before a
  boot, so tests do not. As a guest (the default), or if the host
  refuses (on linux, no `CAP_SYS_TIME`), GEOS keeps an offset to the
  host's clock. A refusal is logged once. Either way it sends
  `MSG_META_DATE_TIME_CHANGE` to `GCNSLT_DATE_TIME` and checks the
  real-time timers. The interrupt does not call the host. It counts
  ticks from the last time the clock was read (`KernelRealTimeNow`).
  Dates go from 1/1/1980 on, with the weekday computed.
  `TimerGetFileDateTime` and the file routines use the same clock.
- Interrupt code does not free memory (DJGPP's `malloc` under a hardware
  interrupt); ended timers are freed from normal code (`TimerReap`).
- **Timers started by interrupt code**: a timer routine may start a
  timer (the sound library starts the next event of a song from the
  routine of the last one, as the asm did). Interrupt code allocates no
  memory either, so `TimerStart` takes a spare timer (`TimerReap` keeps
  up to 8, with their handles) or one that ended and was not reaped yet;
  only normal code allocates a new one. Out of all three, interrupt code
  gets no timer (`TimerStart` returns 0).

**Scheduling** now follows `timerInt.asm`: every tick the running thread's
CPU usage and current priority go up; after a time slice (6 ticks) or
when a better thread became ready, the interrupt sets
`kernelReschedulePending`; every second the CPU usage of all threads is
halved and the priorities recomputed. The switch itself happens at the
next kernel entry (`KernelPreemptPoint`: `MemLock`, semaphore P,
`TimerGetCount`, ...) or at once when every thread waits (idle).
GHAL-Concept §4.1: soft preemption first; hard preemption of threads
that never enter the kernel is not needed so far.

ctest `kernel.timer`: the date and time set and read again (a leap day,
the weekday, the file date), real-time timers going off when the clock
reaches them, stopped, or in the past; sleep, one-shot and continual
routine timers,
`TimerStop` (found, ended, wrong id), millisecond timers, an interrupt
waking a blocked thread, event timers through the hook, and two
computing threads of the same priority sharing the CPU by time slices
(with rising priority) while a better thread sleeps and comes back.
A routine timer starting the next one from its routine, twenty times in
a row, while the main thread waits on a semaphore (so nothing is reaped
in between).

## 12. Events, queues and messages (`Geodes/geodesEvent.c`, `Object/objectClass.c`, P4)

**Events** are `SIG_EVENT_REG` handles (`SIG_EVENT_STACK` when the
parameter structure is longer than the 32 bytes kept in the event) with
destination, message and a copy of the parameter structure of section 5.
**Queues** are `SIG_QUEUE` handles: events linked through the handle
table, a semaphore counting them, the attached thread.

**Routing** (`CObjMessageP`, as `ObjMessage`): the destination's handle
names the thread that runs it: a thread; a queue (its attached thread);
a memory handle: `HM_otherInfo` (the burden thread of an object block,
the first thread of a process core block). Messages for the running
thread are direct calls unless `MF_FORCE_QUEUE`; others become events.
`MF_CALL` to another thread queues the event and blocks until the
receiver has dispatched it; the receiver writes the reply straight into
the caller's buffer. A message to optr 0 is ignored.

- Supported flags: `MF_CALL`, `MF_FORCE_QUEUE`, `MF_RECORD`,
  `MF_INSERT_AT_FRONT`, `MF_CHECK_DUPLICATE` with `MF_CHECK_LAST_ONLY`,
  `MF_REPLACE` and `MF_DISCARD_IF_NO_MATCH` (a duplicate has the same
  message and destination), `MF_DISPATCH_DONT_FREE`. `MF_CUSTOM` (a
  compare routine passed on the stack) is not supported yet. `MF_STACK`
  and `MF_FIXUP_*` mean nothing here (parameters are always a structure,
  there are no segments).
- Interrupt code may send with `MF_FORCE_QUEUE` (event timers): events
  come from a reserve that normal code refills, handles only from the
  free list; when both are empty the event is dropped and counted.
- `ThreadAttachToQueue(queue, class)` makes the running thread dispatch
  its queue for good; messages to the thread, its queue or its process
  (chunk 0) go to `class`.
- `ThreadDestroy` sends `MSG_META_ACK(exitCode, thread:ackData)` to its
  ack object, as in the asm kernel.
- API: `GeodeAllocQueue`, `GeodeFreeQueue`, `GeodeInfoQueue`,
  `GeodeFlushQueue`, `QueuePostMessage`, `QueueGetMessage`,
  `CMessageDispatchP`, `ObjDispatchMessage`, `ObjFreeMessage`,
  `ObjGetMessageInfo`, `MessageSetDestination`, `ObjDuplicateMessage`,
  `ObjSetEventInfo`. `ObjGetMessageData` has no registers to return:
  `ObjGetMessageParams(event, &size)` gives the parameter structure,
  `ObjSetMessageParams(event, params, size)` replaces it by one of the
  same size. `QueuePeekLastMessage(queue)` is the last event waiting on
  a queue the caller alone posts to and empties (0: none). The two
  stand in for the combine routine of `MF_CUSTOM`.
  `ObjQueueHasMessage(dest, messages, count)` says whether an event of
  one of the messages waits on the queue that reaches `dest` (the asm's
  `MF_CUSTOM` scan of ConView's check for a link being followed).

**Method calls** (`ObjCallMethodTable`): from the object's class up the
superclasses, through the thunks of section 5. `pself` is the chunk, or
for a class with a master level the master part
(`Class_masterOffset`). As in the asm kernel:

- a master part that is not built yet is built when a class of its
  level is reached (`ObjInitializeMaster`: `ObjResizeMaster` grows it
  to `Class_instanceSize`, then `MSG_META_INITIALIZE` to that class);
- `MSG_META_INITIALIZE` is not inherited across a master class;
- above a variant master class, the superclass is the class pointer at
  the start of its master part. While it is 0, the object gets
  `MSG_META_RESOLVE_VARIANT_SUPERCLASS(masterOffset)` and the answer is
  stored there.

Also `ObjDeref`, `ObjDeref1`, `ObjDeref2`, `ObjIsClassADescendant`,
`ObjResizeMaster`, `ObjInitializeMaster`.

**The base structure of an object** (class pointer, one word per master
level) has no padding: `goc -cg` declares the `<Class>Base` types
`GOCR_PACKED`, and `Class_masterOffset` is `sizeof(ClassStruct *) +
2 * (level - 1)` (8, 10, ... on 64-bit hosts; 4, 6, ... on 32-bit ones,
as in 16-bit GEOS). Before this, the C compiler padded the nested base
structures on 64-bit hosts, and goc wrote the 16-bit offsets 4, 6, ...

`MetaClass`, `ProcessClass`, `ObjInstantiate`, variable data and
relocation, composites: section 13.

ctest `kernel.msg` (with `Goc/kmsg.goc`, classes and objects from
`goc -cg`):

- direct calls to an object block of the running thread;
- a variant superclass resolved by the object, with the master part
  above it built and initialized once, and an override that calls its
  superclass;
- a process thread on its own queue, with order and
  `MF_INSERT_AT_FRONT`, duplicate checking with replace, and
  `@record`/`@dispatchcall` with a duplicated event;
- remote calls to an object block run by the other thread;
- an event timer sent from the timer interrupt;
- `GeodeFlushQueue` of one destination;
- `MSG_META_ACK` from `ThreadDestroy`.

`goc.resources` keeps its stand-in message kernel (fake handles show where
goc sends to), under its own names.

## 13. Objects (`Library/Kernel/Object`, P4)

**Layout of an object chunk.** Optrs are 8 bytes and pointers are 8 bytes
on 64-bit hosts, and armhf traps on some misaligned 64-bit accesses. So
everything in an object that holds them is aligned to 8. The chunk data
is 8-aligned (section 10). Then:

```
base structure   class pointer, one word per master level (packed, sec. 12)
master parts     each at an offset aligned to 8, occupying its
                 Class_instanceSize rounded up to 8, in level order
variable data    from the next offset aligned to 8 to the end of the chunk
```

- **`goc -cg`** marks the master parts and the variable data area of a
  resource object `GOCR_PART` (`__attribute__((aligned(8)))`), so its
  static objects have this layout. goc builds every master part that
  lies below an unresolved variant; the parts above one stay 0 and are
  built later.
- **`ObjResizeMaster`** builds a part where the next built part starts
  (parts are built from the last level up), or else after the base
  structure. It grows or shrinks by multiples of 8, so the later parts
  and the variable data stay aligned.
- Without master levels, the instance is the class's
  `Class_instanceSize` bytes from the chunk start (class pointer
  included), and variable data follows at the next offset aligned to 8.

**Variable data.** Each entry is a `VarDataEntry` and its data:

```
VDE_reserved[2]   4 bytes, 0
VDE_dataType      type | VarDataFlags
VDE_entrySize     8 + size of the data (always present)
data              8-aligned
```

The next entry starts at the next offset aligned to 8. Type and size
come right before the data, as in 16-bit GEOS (`VEDP_dataType` -4,
`VEDP_entrySize` -2), so the `VarData*Ptr` macros keep working.
`VarDataSizePtr` returns the size of the data under Port32. The 16-bit
macro returned the entry size, header included, and the callers in the
tree use it as the data size. goc writes each entry as an aligned
structure `{0, type|flags, sizeof(VarDataEntry)+sizeof(data), data}`.
Pointers to variable data point to the data, as in the asm kernel.
Where the C API passes such a pointer as a word (`ObjVarDeleteDataAt`,
the reply of `MSG_META_INITIALIZE_VAR_DATA`), the word is its offset
from the start of the block, like a 16-bit near pointer.

API: `ObjVarAddData` (an existing entry of another size moves to the
end, the data is cleared), `ObjVarFindData`, `ObjVarDerefData` (asks
the object with `MSG_META_INITIALIZE_VAR_DATA`), `ObjVarDeleteData`
(TRUE if deleted), `ObjVarDeleteDataAt`, `ObjVarScanData`,
`ObjVarDeleteDataRange`, `ObjVarCopyDataRange`.

**Relocation** (`objectReloc.c`). In an unrelocated optr or hptr, the
handle holds a resource number of the block's owner with
`GOCR_UNRELOCATED` set (section 4). Relocated, it holds that resource's
handle. `GOCR_PROCESS_RES` stands for the process.
`ObjRelocateObjBlock`/`ObjUnRelocateObjBlock` do the block output and
every object (`OCF_IS_OBJECT`) through its classes, as the asm kernel
does:

- `Class_relocTable` entries give an offset in the class's master part
  (skipped while the part is not built). goc makes them for `optr`,
  link and composite instance variables, and for `@reloc`.
- `Class_vdRelocTable` entries give a vardata tag and an offset in its
  data. They apply only to objects marked `OCF_VARDATA_RELOC`.
- A class with a relocation method (`@method XClass, _reloc`,
  `CLASSF_HAS_RELOC`) gets the call instead of its tables. Its
  `@callsuper()` is `ObjRelocOrUnRelocSuper`, which does the class's
  tables and goes on up. The method's "frame" word carries the
  `VMRelocType` and whether it unrelocates.

Table entries point to the handle: under `goc -cg`, the handle half of
an optr (`+GOCR_OPTR_HANDLE_OFS`, 4 on the little-endian hosts) or the
hptr itself. The 16-bit backends keep `+2`. Pointers
(`RELOC_RELOC_ENTRY_POINT`: classes, routines) need nothing at load
time: the module loader made them absolute. The relocation types of
resources are `VMRT_RELOCATE_FROM_RESOURCE` and
`VMRT_UNRELOCATE_FROM_RESOURCE`; the other `VMRelocType`s unrelocate
for a file (section 13d). goc casts a relocation
method to `MessageMethod *` through `void (*)(void)`, because its
prototype has `word` parameters. The kernel calls it with that
prototype (`ObjRelocMethod`).

Until `GeodeLoad` exists, the code that builds a geode's resources
registers their handles with `GeodeSetResourceHandles`
(`Geodes/geodesResource.c`). Entry 0 is the process, as in
`__goc_resource_handles`.

**MetaClass and ProcessClass** are written by hand in C
(`objectMeta.c`, `objectProcess.c`): a message table and thunks that
take the parameter structures of section 5. Their message numbers
(`KMSG_*` in `kernelC.h`) are checked against goc's by `kernel.obj`.

- `MetaClass`: `GET_CLASS`, `IS_OBJECT_IN_CLASS`, `GET_OPTR`,
  `BLOCK_FREE`, `OBJ_FREE`/`FINAL_OBJ_FREE`, `DEC_BLOCK_REF_COUNT`,
  `SET_FLAGS`/`GET_FLAGS`, `DISPATCH_EVENT`, `SEND_CLASSED_EVENT`
  (self if of the event's class, block output, process, or dropped),
  `ADD_VAR_DATA`, `DELETE_VAR_DATA` (TRUE if not found, as the carry
  was), `INITIALIZE_VAR_DATA`, `GET_VAR_DATA` (`0xffff`: not found),
  `SET_OBJ_BLOCK_OUTPUT`/`GET_OBJ_BLOCK_OUTPUT`.
- `ProcessClass`: `MSG_PROCESS_INSTANTIATE` (`{MemHandle, ClassStruct
  *}`, replies with the chunk), `MSG_PROCESS_INSTANTIATE_FOR_THREAD`,
  `MSG_PROCESS_FINAL_BLOCK_FREE`.
- `ObjInstantiate` allocates only the base structure for a class with
  master levels; parts are built on demand. Without master levels it
  allocates the whole instance and sends `MSG_META_INITIALIZE`. A block
  run by another thread is passed to that thread with
  `MSG_PROCESS_INSTANTIATE`. `ObjInstantiateForThread` keeps the
  thread's blocks of up to 4K (`T_dynamicObjBlock`).
- Freeing (`ObjFreeChunk`, `MSG_META_OBJ_FREE`, `ObjFreeObjBlock`)
  works as in the asm kernel. An object of a resource keeps its handle
  with no data and is marked dirty. A block in use (`OLMBH_inUseCount`)
  is only marked `LMF_AUTO_FREE`. The final message is sent only after
  the input queues are flushed (`ObjStartQueueFlush`,
  `MSG_META_OBJ_FLUSH_INPUT_QUEUE`). The message passes, each time queued,
  through the input manager's thread, the system input object (the
  pointer's output), the input object of the geode that owns the block,
  and that geode's process. Then the recorded event is dispatched. A
  stop that does not exist is passed at once: no input manager, no
  output, or an owner that is not a process with a thread (the kernel,
  a library). The stop numbers are the asm's (`OFIQNS_INPUT_MANAGER` 0
  to `OFIQNS_DISPATCH` 8). `metaC.goh` names them one stop later, so a C
  caller that passes `OFIQNS_SYSTEM_INPUT_OBJ` (0) starts at the input
  manager, as the asm did.
- Also: `ObjGetFlags`, `ObjSetFlags`, `ObjMarkDirty`,
  `ObjInitializePart`, the in-use and interactible counts (the latter
  notify the block output), `ObjBlockSetOutput`/`GetOutput`,
  `ObjLockObjBlock`, `ObjTestIfObjBlockRunByCurThread`,
  `ObjIsObjectInClass` (follows resolved variants).
- `MemAllocLMem` zeroes its block, so the rest of an
  `ObjLMemBlockHeader` (counts, output) starts at 0.

**Composites** (`objectComposite.c`, `objectLinkable.c`) work as in
the asm kernel. A composite's `CompPart` holds its first child. Each
child's `LinkPart` holds the next sibling, and the last child holds the
parent with `LP_IS_PARENT` set in the chunk. goc writes these links the
same way, unrelocated, and the class relocation tables cover them.

- The routines take the C API's offsets: the master offset, then the
  offsets of the parts in that master part.
- Children may lie in other blocks.
- `ObjCompAddChild` builds the master part of the composite and of the
  child if they are not built yet.
- `ObjCompProcessChildren` takes the next sibling before the callback,
  so a callback may remove its child. Without a callback, only
  `OCCT_COUNT_CHILDREN` exists in C (the count is added to
  `*(word *) cbData`). The other call types send a message in
  registers, and C uses `CObjSendToChildren` (`@send @children`)
  instead.
- `ObjLinkFindParent` is `@parent`.
- The register routines `ObjLinkCallParent`, `ObjLinkCallNextSibling`
  and `ObjSwapLockParent` have no C form.

**GCN lists** (`LMem/lmemGCNList.c`) work as in the asm kernel. This
covers the system lists, lists in a block, single lists, status
events, relocation, and `MetaClass`'s `MSG_META_GCN_LIST_*` with
`TEMP_META_GCN`.

- The Port32 `GCNListHeader` (`metaC.goh`) holds the status event as a
  32-bit `EventHandle`. Reserved words align the elements (optrs) to 8,
  so the header is 24 bytes.
- The objects on a list are taken from it before the first one gets the
  event, so a handler may change the list. The system lists are
  unlocked by then.
- Each object gets one reference to the data block, which
  `MSG_META_NOTIFY_WITH_DATA_BLOCK` gives back. The sender's reference
  is given up at the end.
- A status that is the same as the last one is not sent again: the same
  message and parameters, or a data block with the same bytes.
- Not yet: handing the events and blocks of system lists to the kernel
  geode (comes with geode exit).

`ObjSetFlags` and `ObjMarkDirty` do nothing in a block without chunk
flags, as in the asm kernel. GCN lists also live in plain LMem blocks.

**Detach and quit** (`objectShutdown.c`) work as in the asm kernel:

- `ObjInitDetach`, `ObjIncDetach` and `ObjEnableDetach` keep
  `DETACH_DATA`. `MSG_META_ACK` and `SHUTDOWN_ACK` count down, and at 0
  the object gets `MSG_META_DETACH_COMPLETE` (or `SHUTDOWN_COMPLETE`).
  `MetaClass` then acks the asker through the queue.
- An object that never called `ObjInitDetach` acks when
  `MSG_META_DETACH` or `APP_SHUTDOWN` reaches `MetaClass`. An ack to an
  object that is not detaching (a thread's exit, for instance) is
  ignored.
- Under Port32 the complete messages carry `(word callerID, optr
  ackOD)` as parameters, because the asm kernel passed them in
  registers. `metaC.goh` declares them with `@ifdef GEOS_PORT32`, which
  `goc -cg` predefines.
- Quit: `MSG_META_QUIT` (`MSG_META_QUIT_OBJECT`: the optr to ack) is
  acked with `MSG_META_QUIT_ACK`. An object with an active list
  (`MGCNLT_ACTIVE_LIST`) sends `MSG_META_QUIT` to each object on it in
  turn, keeps the ones it has asked in `TEMP_META_QUIT_LIST`, and ends
  with `MSG_META_FINISH_QUIT`. An abort ends the sequence.
- `ProcessClass`: `MSG_META_DETACH` queues `MSG_PROCESS_EXIT` with the
  same parameters, and that calls `ThreadDestroy(callerID, ackOD, 0)`.
  The ack data the asm kernel passed in SI is 0.

Aliases (`@alias`) have parameters of their own, and the method gets
the parameters of whichever alias the sender used. A method handles
the alias it expects (`@method X, MSG_META_QUIT_OBJECT`). `@callsuper()`
passes the parameters of the message the method was declared for.
An alias that returns one word register of the dword its message
returns (`MSG_GEN_VALUE_GET_INTEGER_VALUE() = dx` of
`MSG_GEN_VALUE_GET_VALUE() = dx.cx`) gets the message's reply buffer
from goc -cg, since the method writes the whole dword; the alias's
word is the high half (the register of `MPD_RET_DWORD_HIGH`) or the
low half (`Tools/goc/output.c`, `GccAliasShift`).

ctest `kernel.obj` (with `Goc/kobj.goc`) covers:

- the layout goc made: aligned parts and variable data, unrelocated
  optrs, string data, data of 4 bytes and entries without data;
- relocation across two resources and to the process, through instance
  and vardata tables, an hptr and a relocation method;
- unrelocation back to the bytes goc made;
- variable data through the API and the `MetaClass` messages;
- `ObjInstantiate` of both kinds of class, with parts built after
  variable data was added;
- the `MetaClass` messages and classed events;
- remote `ObjInstantiate` and `ObjInstantiateForThread`;
- `MSG_META_OBJ_FREE`, and `ObjFreeObjBlock` with and without an in-use
  count;
- a static tree of composites across two resources: links as goc made
  them, `@children`, `@parent`, finding, counting, callbacks that stop
  or start at a child, removing, adding at every position, moving, and
  new objects whose parts are built when they are added;
- GCN lists: adding, sending and removing on the system lists (also a
  block's objects at once); data block references; status events kept,
  sent to new objects, not sent again when unchanged, and replaced; an
  object's lists through the `MetaClass` messages; unrelocating and
  relocating them, with and without `GCNLTF_SAVE_TO_STATE`;
- detach with acks from other objects, an object that acks at once, app
  shutdown, quit over an active list, a quit that one object refuses,
  and detaching a process (its thread exits and acks);
- goc's numbers for the new messages and vardata tags, and the sizes of
  the GCN and detach structures.

**Duplicating resources** (`objectDup.c`).

- `ObjDuplicateResource` builds the copy from the module data of the
  resource: the `GocResource` of its owner, as the asm kernel read the
  geode file (`GeodeDuplicateResource` does the same without
  relocating). The source block itself is not used, so it may be in
  memory.
- The copy is relocated like a resource when it is loaded (chunk
  shadows, then the objects). An object block knows the resource it was
  built from: `OLMBH_resource` is a Port32 field of
  `ObjLMemBlockHeader` that goc fills in. An optr to that resource is
  the block itself. This makes references within a template lead to
  the copy, as glue's `ORS_CURRENT_BLOCK` did.
- Other resources are taken from the template's owner, unless the new
  owner runs the same geode (it has the same permanent name). In that
  case they are taken from the new owner.
- The owner and the thread can be given, or taken from the running
  thread (0) or from the source (-1). A source run by its process's
  first thread gives the new owner's first thread.
- The copy gets `LMF_DUPLICATED` and loses `LMF_IN_RESOURCE`.
- **The saved-block list.** A copy of a detachable resource, and a block
  given to `ObjSaveBlock`, goes onto its owner's saved-block list. Each
  entry is a `SIG_SAVED_BLOCK` handle: `HE_otherInfo` is the block,
  `HE_size` the VM ID and `HE_next` the next entry. The list starts at
  `GeodeCore.GC_savedBlocks`.
- `ObjFreeDuplicate` takes the block off the list and frees it. When a
  geode is freed, its entries are freed as well.
- **Calling a message as a given class** (the asm's
  `ObjCallClassNoLock`): `CObjCallClassP(cls, dest, msg, params, size,
  reply, size)` (`object.h`, Port32 only; `geos.gp` `incminor
  ObjCallClass`). The method search starts at `cls`, not at the
  object's class (`CObjCallSuperP` starts above its class); master
  parts are built as needed; the block may be locked by the caller.
  ctest `kernel.obj` (`KObjCallClass` in `Goc/kobj.goc`).

Not yet:

- Saving to state (`objectState.asm`, with VMem): the VM blocks of the
  saved blocks, and unrelocating the optrs in chunks that are not
  objects. Those optrs are relocated when a resource is loaded or
  duplicated (shadows, section 4).

## 13a. Files (`Library/Kernel/File`, P4)

The file routines of the kernel resolve a path to a disk and the path
on it. They call the file system driver of that disk for everything
that touches the medium (section 13f). The GEOS top directory is drive
`C` of the HostFS driver: a directory on the host. The kernel is told
where it is with `FileSetTopHostPath`.

- **Paths** (`filePath.c`).
  - A standard path is a directory below the top, named as in 16-bit
    GEOS (`WORLD`, `DOCUMENT`, `SYSTEM\FS`, `PRIVDATA\STATE`, ...,
    after `stdPathUpwardTree`). A DOS16 installation keeps its layout.
  - A path that starts with `\` is relative to the root of the current
    disk; for a standard path that is the top. A path that starts with
    a drive name (`C:`) is relative to the root of that drive's disk.
    Any other path is relative to the current path. `..` may leave a
    standard path; the current path is then the top plus the
    directories below it. Going above the root is
    `ERROR_PATH_NOT_FOUND`. An unknown drive or disk is
    `ERROR_INVALID_VOLUME`.
  - Every thread has a current path: a `StandardPath` or a disk
    handle, and a tail.
    `FileGetCurrentPath` returns them. A new thread starts with its
    creator's path, the first thread at `SP_TOP`.
    `FilePushDir`/`FilePopDir` keep a stack; a pop without a push is
    fatal.
  - A standard path need not exist on the host. A directory below it
    must exist.
- **Standard paths over several directories** (`filePath.c`, after
  `GetPaths` of `Loader/path.asm` and `Int_SetDirOnPath`).
  - `[paths]` in the init files gives a standard path further
    directories. The key is made of the names from the top down, in
    lower case, as the loader's: `document`, `systemfs`,
    `userdatafont`, and `top` for SP_TOP. The values of all init files
    count. The directories are separated by blanks or line ends (a blob
    for several lines).
  - Each directory is a GEOS path with a drive name (`D:\DOCS`). DOS16
    used DOS paths; here a drive must exist (`FSDInitDrive`). An entry
    on an unknown drive is skipped. A relative entry (no drive, not
    starting with `\`) is below the top, as upstream's loader expands
    it against the top-level path (`ExpandRelativeTopLevelPathElements`,
    #1280); one starting at a root with no drive is skipped.
  - The places of a path in standard path S, in order:
    1. the directory below the top;
    2. the `[paths]` directories of S;
    3. those of the standard paths above S, each with the names down to
       S (`top = D:\NET` gives `D:\NET\DOCUMENT` to DOCUMENT).
  - An existing file or directory is found at the first place that has
    it (`FileLocate`). This holds for open, delete, rename (the new name
    goes to the same directory), attributes, extended attributes,
    `VMOpen`, and the source of `FileCopy`/`FileMove`.
  - A new file or directory goes to the first place whose directory
    exists (`FileOpOnPath`, after `FileOpOnPathLow`). If no place has
    it, the error is `ERROR_FILE_NOT_FOUND` when some place had the
    directory, else `ERROR_PATH_NOT_FOUND`.
  - `FileCreate` with `FILE_CREATE_TRUNCATE` or `FILE_CREATE_ONLY`
    looks for an existing file only at that place; a file of the same
    name at a later (shared, read-only) place does not count.
    `FILE_CREATE_NO_TRUNCATE` opens an existing file at any place
    (layered setups, `fileOpenClose.asm`).
  - Write protection: `FileDelete` gives `ERROR_WRITE_PROTECTED` only
    for a file that is there. `FileCreateDir` in a write-protected
    directory gives `ERROR_FILE_EXISTS` for an existing directory,
    `ERROR_ACCESS_DENIED` for a file of that name, else
    `ERROR_PATH_NOT_FOUND`.
  - A current path below a standard path must exist at one of its
    places.
  - `FileEnum` enumerates every place. A name found at an earlier place
    hides the same name at later ones. `FEA_PATH_INFO` has
    `DPI_EXISTS_LOCALLY` for the first place, and the place number in
    `DPI_ENTRY_NUMBER_IN_PATH` for the others.
  - `FileInitStdPaths` reads `[paths]`; the boot will call it after the
    init file and the drives.
- **Open files** (`fileOpenClose.c`, `fileIO.c`).
  - A `FileHandle` is a `SIG_FILE` handle owned by the process of the
    opening thread. Its `HE_addr` is a `KFile` holding the driver's
    open file (`FSDFile`). `FileGetDiskHandle` returns its disk.
  - `FileDuplicateHandle` gives a second handle to the same `KFile`,
    so the position is shared, as in DOS.
  - Files a geode still has open are closed when it is freed.
  - A new file created read-only can still be written through its
    handle; its attributes are set when it is closed (DOS semantics).
    `FileSetDateAndTime` works on the open file.
  - A short read or write sets `ERROR_SHORT_READ_WRITE`. With
    `noErrorFlag`, other errors are fatal.
- **By name** (`fileFile.c`): delete, rename (the new name stays in the
  old directory unless it has a path; it never replaces a file),
  attributes, and create/delete directories (the current directory
  cannot be deleted).
- **Copy and move** (`fileFile.c`, after `FileCopyCommon`,
  `FileMoveCommon`). A source or destination disk of 0 means the
  current path. With a disk, the path is relative to its root; a
  standard path given as the disk means the path is relative to that
  standard path.
  - `FileCopy` copies the data through both drivers, and then the
    header attributes of a GEOS file (all but the name), the date and
    the DOS attributes. It replaces an existing file; a copy onto
    itself does nothing.
  - `FileMove` refuses an existing destination (`ERROR_FILE_EXISTS`).
    Within a disk, the driver moves the file (`FSD_rename`). Between
    disks, it copies and deletes, and a directory gets
    `ERROR_DIFFERENT_DEVICE`. `FileRename` between disks gives the
    same error.
  - `FileCopyLocal` and `FileMoveLocal` take the source only from the
    directory below the top, not from the other places of a standard
    path.
- **GEOS files**, extended attributes and host names: section 13c.
- **Errors.** Every routine sets the thread's error (`ThreadGetError`).
  A missing file is `ERROR_FILE_NOT_FOUND`. If its directory is
  missing too, the error is `ERROR_PATH_NOT_FOUND`.

- **Full paths** (`filePath.c`, after `FileConstructFullPathReal`):
  the full path of a standard path is its logical path from the root
  of the top's disk, as with `KLV_topLevelPath`. The top is that root
  here, so `SP_DOCUMENT` is `\DOCUMENT` (`C:\DOCUMENT` with the
  drive name). `FileConstructFullPath` puts the current path, a
  standard path or a disk's root before the tail and takes out `.`
  and `..` (never above the root). An absolute tail after a standard
  path stays below it, as in the asm (opening such a path takes it
  from the top). `FileParseStandardPath` finds the deepest standard
  path a full path is in. `FileResolveStandardPath` gives the actual
  path of a file at the first place of the path that has it.
- **Temporary files** (`FileCreateTempFile`, `fileOpenClose.c`): eight
  hex digits from the timer count and the process handle, `.TMP`,
  written into the caller's directory buffer; the next number while
  the name exists.
- **Record locks** (`fileIO.c`): DOS locked a region for its handle,
  and other handles of the file were refused. The host's POSIX locks
  are per process, and GEOS is one, so the kernel keeps the locks
  itself: per open file (its duplicated handles share them), for the
  file by its disk and `FEA_FILE_ID`. A region is unlocked exactly as
  it was locked; closing the file frees its regions.
- **`FileOpenAndRead`** (`fileIO.c`): the file in a new block, with CR
  LF, `^Z` and a null added as the flags ask.
- **All extended attributes** (`fileIO.c`): the list of the DOS driver
  (`dosvceaAllAttrs`, 13 attributes; a file that is no GEOS file has
  only the first two). The kernel fetches them one by one through the
  driver. `FileCopyExtAttributes` and `FileCopyPathExtAttributes` set
  them on another file with `FEA_MULTIPLE`.
- **Links** (`fileLink.c`, the link following of `filePath.c`). A link
  names a target: a saved disk (`DiskSave`) and a path on it.
  - `FileCreateLink` parses a standard path of the target down as far
    as it goes ("." for the path itself), saves the disk, and lets the
    driver make the link (`FSD_createLink`). Unless the flag says
    otherwise, the link then gets the target's attributes (type, flags,
    release, protocol, token, creator, desktop info, `FileAttrs`, geode
    attributes); the target's `FEA_FILE_ID` becomes
    `FEA_TARGET_FILE_ID`. If they cannot be set, the link is deleted.
  - A driver that meets a link on a path returns
    `ERROR_LINK_ENCOUNTERED` and gives the target, with what followed the
    link, through `FSDLinkEncountered`. The kernel keeps it per thread
    (`KLink`), restores the disk and goes on from there:
    `FileOpOnPath` and `FileLocate` (so every routine by path), at most
    16 times (`ERROR_TOO_MANY_LINKS`, as `MAX_LINK_COUNT`).
  - A link at the end of a path is followed by opening, creating,
    entering, `FileCreateDir`, `FileDeleteDir` and `FileEnum`. Deleting,
    renaming and the attributes work on the link itself, as on DOS16.
  - `FileSetCurrentPath` through a link makes the target the current
    path (its standard path and the path below it).
  - `FileSetCurrentPath` under a standard path (given as the disk, or
    the current path's with disk 0): a path that starts with a
    backslash starts at that standard path, not at the top, as the asm
    skipped the backslash (`FileSetCurrentPathReal`); GeoManager finds
    its tools at `SP_SYSTEM`, `"\\FILEMGR"`.
  - `FileReadLink` (the target's disk, 0 for a path with a drive name;
    the path in a `PATH_BUFFER_SIZE` buffer), `FileGetLinkExtraData`,
    `FileSetLinkExtraData`, `FileConstructActualPath` (links and the
    places of standard paths resolved). The C prototypes now match what
    the routines do: `FileReadLink` writes its `targetPath`, and the
    extra data routines return a `FileError`.
- **Comparing paths** (`FileComparePaths`, `fileLink.c`): both paths
  become full paths parsed down to standard paths. On the same disk or
  standard path the tails are compared (case matters, as in the asm).
  Otherwise path 2 is `PCT_SUBDIR` of path 1 only when path 1 is a
  standard path itself and path 2's standard path is below it. Links
  are not followed; `FileConstructActualPath` does that first.
- **Directories of standard paths at run time**
  (`FileAddStandardPathDirectory`, `FileDeleteStandardPathDirectory`
  in `filePath.c`; asm-only, so declared in `kernelC.h`): a directory
  with a drive name becomes the first place after the one below the
  top, or is taken away (`ERROR_PATH_NOT_FOUND` if it was not there).
  No change notification is sent yet.
- **`FileGetCurrentPathIDs`**: a chunk in the caller's LMem block with
  a `FilePathID` (disk handle, `FEA_FILE_ID`) for each place of the
  current path that exists. `FPID_disk` is a `DiskHandle` (32 bits;
  `word` in the 16-bit header).
- **File change notification** (`File/fileNotify.c`, from
  `FSDGenerateNotify` of `FSD/fsdFile.asm` and `fileUtils.asm`):
  `MSG_NOTIFY_FILE_CHANGE` (type, a sharable data block with a
  reference count of 1) to the GCN list `GCNSLT_FILE_SYSTEM`, forced
  onto the queues. On DOS16 the file system drivers sent it (the DOS
  driver only for files likely to be documents, `SEND_DOCUMENT_FCN_ONLY`);
  here the kernel sends it after the driver's operation, for every
  driver and every file:
    - `FCNT_CREATE` (`FileCreate` that made the file, `FileCreateDir`,
      `FileCreateLink`, the destination of `FileCopy`/`FileMove`): the
      `FEA_FILE_ID` of the directory, the name;
    - `FCNT_RENAME` (`FileRename`, `FileMove` within a directory): the
      ID of the file, the new name; a rename or move into another
      directory is `FCNT_DELETE` and `FCNT_CREATE`;
    - `FCNT_DELETE` (`FileDelete`, `FileDeleteDir`, the source of a
      move): the ID it had;
    - `FCNT_ATTRIBUTES` (`FileSetAttributes`, setting extended
      attributes by path or handle);
    - `FCNT_CONTENTS`: when the last handle of a file that was written
      or truncated is closed (DOS16: the dirty flag at close), and for a
      `FILE_CREATE_TRUNCATE` of an existing file;
    - `FCNT_OPEN`, `FCNT_CLOSE` while `FileEnableOpenCloseNotification`
      is on (a count, as `openCloseNotificationCount`);
    - not: `FCNT_DISK_FORMAT` (no formatting), the standard path ones.
  `FCND_disk` and `FCBNI_disk` are `DiskHandle`s (32 bits; the
  16-bit header keeps `word`). `FileBatchChangeNotifications` starts a
  batch in the thread (`T_fsNotifyBatch` for `TPD_fsNotifyBatch`),
  `FileFlushChangeNotifications` sends it as one `FCNT_BATCH` block;
  where the asm chained blocks past `FSD_MAX_BATCH_SIZE` (8192) the
  full block is sent at once and a new one begun. `GCNListSend` to the
  system lists before any exists no longer makes their block.
  `library.ui.boot` steps 205, 206 check what an object on the list
  gets.

Not yet:

- deny modes, and reading and writing a region another open file has
  locked;
- links in the destination of `FileCopy` and of a rename with a path; `FilePushTopLevelPath`,
  `FileCreateDirWithNativeShortName`;
- `SPA_DOES_NOT_EXIST_LOCALLY` (every standard path has its place
  below the top).

## 13b. VM files (`Library/Kernel/VMem`, P4)

**Format: DOS16 on every host (decided 2026-11-11).** VM files use the
format of 16-bit GEOS, on every host:

- the `VMFileHeader` at position 0 of the file data;
- the blocks, each rounded up to 16 bytes;
- the VM header block. Its table holds 12-byte entries from offset
  0x20, and a `VMBlockHandle` is the offset of its entry.

So block handles inside documents stay valid, and files move freely
between hosts. The header is kept in memory as it is in the file
(little endian, `vmemInt.h`). The memory of each block is kept beside it
(`KVMFile.VF_mem`), because the 16-bit `VMBH_memHandle` cannot hold a
32-bit handle; that field is 0 in the file. A VM file is a GEOS file
of type `GFT_VM` (section 13c): the VM data follow the 256-byte
`GeosFileHeader`, and the VM positions count from there, as on DOS16.

- **Block table** (`vmemBlkManip.c`), as in `vmemBlkManip.asm`:
  - used entries;
  - assigned free entries: free space, sorted by position, with
    neighbours merged;
  - unassigned entries, cleared;
  - the table grows by 4 entries when needed.
  
  A block is written in place if it still fits; any rest becomes free
  space. Otherwise it goes to the first free space that is large
  enough, then the free space at the end of the file, then the end of
  the file.
- **Header** (`vmemHeader.c`): the header is the block of the first
  entry. The `VMFileHeader` repeats that entry (signature, size,
  position). On open, the used size is computed again and the old
  memory handles are cleared.
- **API** (`vmemHigh.c`, `vmemChain.c`):
  - **Handles.** A `VMFileHandle` is a `SIG_VM` handle owned by the
    opening process; it owns the memory of its blocks. `MemOwner` of a
    block returns the file's owner, as in `heapHigh.asm`. Opening an
    open file returns the same handle again. The file routines take it
    for its file (`FileOf`), as DOS16, where it was the file handle:
    e.g. `FileGetHandleExtAttributes` (the TrueType driver reads its
    cache file's protocol so).
  - **Blocks** are read when first locked. `VMUpdate`/`VMClose` write
    the dirty blocks, then the header.
  - Implemented: `VMOpen` (open, create, create-only, truncate,
    temporary file, read-only, with the `VM_OPEN_OK_*`/`VM_CREATE_OK`
    status), `VMClose`, `VMUpdate`, `VMAlloc`, `VMFree`, `VMLock`,
    `VMUnlock`, `VMDirty`, `VMFind`, `VMInfo`, `VMModifyUserID`, map
    block, attributes, `VMGetDirtyState`, `VMMemBlockToVMBlock`,
    `VMVMBlockToMemBlock`, `VMAttach`, `VMDetach` (the file keeps the
    contents), `VMPreserveBlocksHandle`, `VMCopyVMBlock`, and the
    chains and trees of blocks (copy, free, compare, info).
  - VM files a geode still has open are closed when it is freed.
- **Checks:**
  - `Port32/tools/vmcheck.py` reads the format independently. It finds
    all 823 `.sym` files of the 16-bit tools sound.
  - ctest `kernel.vm.format` runs it in strict mode on the files the
    kernel writes.
  - `kernel.vm` reads a tools-written file (`vm_reference.h`) on every
    host, DOS included, and changes it.

- **LMem blocks** (`VMAllocLMem`, or an LMem block attached) are
  written in the **DOS16 LMem layout** and converted back on reading
  (`LMemToDOS16`/`LMemFromDOS16` in `lmemCode.c`; decided 2026-11-11:
  the Port32 `LMemBlockHeader` stays 20 bytes in memory):

  | DOS16 in the file | Port32 in memory |
  |---|---|
  | `LMemBlockHeader`, 16 bytes (`LMBH_handle` 0) | 20 bytes |
  | rest of a larger header (e.g. `ObjLMemBlockHeader`) as it is | after the 20 bytes |
  | handle table at `LMBH_offset` | at `LMBH_offset + 4` |
  | chunks in handle order right after the table, size word = data + 2, slots rounded to 4, no free chunk | chunk data aligned to 8, one free chunk at the end |

  The entry gets `VMBF_LMEM`. A 16-bit kernel sets that flag only when
  it writes an LMem block back, so older files lack it (the background
  pictures of the product, for example). On reading, the blocks with
  the IDs of the huge arrays (`SVMID_HA_DIR_ID`, `SVMID_HA_BLOCK_ID`)
  and of the DB items (`DB_ITEM_BLOCK_ID`) count as LMem blocks
  without the flag. On reading, the block gets
  `LMBH_handle`, `LMF_IS_VM` and `HF_LMEM`; `VMAttach` sets
  `LMF_IS_VM`, `VMDetach` clears it. Blocks with `LMF_NO_HANDLES` are
  written as they are. The chunk handles of a file are 4 lower than in
  memory: the chunk handles kept in data are known fields shifted by
  their owners (`DBII_chunk`, `HAD_dir`; section 14.2). The element
  blocks of DOS16 transfer items lack the flag (the asm cleared
  `HF_LMEM` on them): a block without it whose header is that of an
  LMem block of a VM file counts as one (`LMemIsDOS16VMImage`:
  `LMF_IS_VM`, a handle table and chunks inside `LMBH_blockSize`,
  which is the block's size less under 16; ctest `kernel.vm`).
- **Relocation** (`CallReloc` in `vmemBlkManip.c`, as `CallVMReloc`):
  before a block is written (`VMRT_UNRELOCATE_BEFORE_WRITE`), after
  it was written (`VMRT_RELOCATE_AFTER_WRITE`) and after it was read
  (`VMRT_RELOCATE_AFTER_READ`). An object block of a file with
  `VMA_OBJECT_RELOC` is relocated by the kernel (section 13d; after
  reading, the in-use and interactible counts are cleared and the
  block gets the thread of `VMSetExecThread`); any other block goes to
  the routine of `VMSetReloc`.

- **Huge arrays** (`vmemHugeArray.c` beside `vmemHugeArray.asm`): the
  DOS16 structure in the file. The directory block (user ID
  `SVMID_HA_DIR_ID`) has `HugeArrayDirectory` (`HAD_data`, `HAD_dir`,
  `HAD_xdir`, `HAD_self`, `HAD_size`), the user's part of the header,
  and a chunk array of `HugeArrayDirEntry` {`HADE_last`, `HADE_size`,
  `HADE_handle`} after a first entry with `HADE_last` -1. The data
  blocks (`SVMID_HA_BLOCK_ID`) have `HAB_next`, `HAB_prev`, `HAB_dir`
  after the LMem header and one chunk array of the elements (element
  size `HAD_size`, 0: variable). In the file `LMBH_handle` of these
  blocks is the chain link (`HAD_data`, `HAB_next`), as the asm left
  it on unlocking, and `HAD_dir` a file chunk handle (4 lower); the
  write and read of the block convert. `HugeArrayDirectory` is 32
  bytes in C (2 bytes padding after `HAD_size`), 26 in DOS16: the
  padding is a gap of the header that is not written
  (`LMemToDOS16`/`LMemFromDOS16` take it), so the user's part of the
  header (`EB_bm` of a bitmap) is at 26 in the file as in DOS16; the
  chunk handles of directory blocks are 6 lower in the file. The chain routines
  (`vmemChain.c`) take the link from `HAD_data`/`HAB_next`; a copied
  array gets its own handles (`FixupHugeArrayChain`), arrays are
  compared element by element. Blocks: an insertion that keeps a
  block within 6000 bytes goes into it, a larger one splits the block
  and adds blocks of about 4000 bytes (fixed size) or one element
  each (variable size); neighbours that fit within 6000 bytes are
  combined after every change, not only around the place of the
  change as in the asm, so blocks may be cut differently (the format
  allows that). `HADE_size` is the block's DOS16 size.
  `ECCheckHugeArray` checks nothing yet; `vmcheck.py` checks the
  structure in files.

- **Backup mode** (`VMA_BACKUP`; `vmemBlkManip.c`, `vmemHigh.c` after
  `VMBackupBlockIfNeeded`, `VMFree`, `VMSaveRevertCommon`, `VMSaveAs`):
  the entries are those of DOS16.
  - A USED block that is written or freed first gives its place in the
    file to a new `VMBT_BACKUP` entry (`VMBH_uid`: the block). The
    block becomes `VMBT_DUP` with `VMBF_HAS_BACKUP`.
  - A block allocated in backup mode is a DUP block without a backup.
  - A freed block stays as a `VMBT_ZOMBIE` until the next save or
    revert, unless it is a DUP block without a backup or a place.
  - BACKUP and ZOMBIE entries hold space (`VMH_usedSize`) but are not
    blocks (`VMH_numUsed`).
  - `VMSave` makes DUP blocks USED, frees the backups and zombies, and
    writes the dirty blocks in place (`VMUpdateNoBackup`).
  - `VMRevert` gives each backup's place back to its block and drops
    that block's memory. It frees the blocks that are new since the
    save (and the DB map if it is one of them), drops the dirty memory
    of USED blocks, and writes the header.
  - A block whose handle is preserved (`VMPreserveBlocksHandle`) keeps
    its memory handle, discarded, and is read into it again when
    locked.
  - `VMSaveAs` opens the new file, copies the file header's attributes
    (not the template or sharing flags), and gives it the block table
    with the same handles. The blocks in memory move with their handles
    (`VMTransfer`); the others are copied as they are in the file. It
    writes the new file, then reverts and closes the old one. If
    writing fails, the memory goes back and the new file is deleted.
  - `VMDiscardDirtyBlocks` drops what was not written. A file not in
    backup mode reads its header again; a backup file restores its
    zombies.
- **Exclusive access** (`VMGrabExclusive`, `VMReleaseExclusive`): a
  lock of the file's handle for one thread, counted, with the timeout
  in 1/10 s (`VMSERV_TIMEOUT` gives the owner's operation). The last
  release updates a changed file.
- **Update counter**: `VMFH_updateCounter` goes up with each update
  (`VMFH_updateType` `VMO_READ`). `VMCheckForModifications` and
  `VMGrabExclusive` (`VMSERV_CHANGES`) compare it with the value this
  handle last read or wrote.
- `VMGetHeaderInfo`: used blocks, the header's size, free entries.
  `VMSetDirtyLimit` and `VMEnforceHandleLimits` are kept but not
  enforced.

Not yet:

- sharing with other GEOS systems (`VMA_SHARED_MULTIPLE`: the record
  lock and rereading a file another one changed);
- discarding clean blocks;
- compression.

## 13d. Object blocks in files (`Object/objectReloc.c`, P4)

An object block written to a VM file is unrelocated completely, as the
asm kernel does (`VMObjRelocOrUnReloc`, `UnRelocateObjBlock`). A
reference becomes `GOCR_UNRELOCATED | source << 28 | index`
(`KUR_*` in `kernelC.h`):

| Source | Index | 16-bit counterpart |
|---|---|---|
| `KUR_RESOURCE` 0 | resource number of the owner (what `goc -cg` writes) | `ORS_OWNING_GEODE` |
| `KUR_SAVED` 1 | VM ID of a saved block (saved-block list) | `ORS_VM_HANDLE` |
| `KUR_VM` 2 | VM block handle in the same file | `ORS_NON_STATE_VM` |
| `KUR_UNKNOWN` 3 | handle >> 4 | `ORS_UNKNOWN_BLOCK` |
| `KUR_ENTRY_OWNER` 4 | export number of the owner | `ORS_OWNING_GEODE_ENTRY_POINT` |
| `KUR_ENTRY_LIBRARY` 5 | library number << 16, export number | `ORS_LIBRARY` |
| `KUR_ENTRY_KERNEL` 6 | entry number in `geos.gp` | `ORS_KERNEL` |

Handles are optrs, hptrs and the block output. Pointers are the class
of every object (relocated first, unrelocated last, as
`RelocOrUnRelocAndLoadClass`), the superclass of a variant master
part, and `RELOC_RELOC_ENTRY_POINT` entries: they must be **exported
entries** of the owner, one of its libraries or the kernel
(`GeodeEntryToReloc`/`GeodeRelocToEntry` in `geodesLoad.c`), so a
class whose objects are saved is exported, as in 16-bit GEOS. The
numbers do not change when a geode or the kernel grows: the export
number of a geode is its `.gp` order, and each kernel export carries
its entry number in `geos.gp` (`kexports` counts exports and `skip`
as glue does). Without a kernel export table (Open Watcom) the kernel
knows the numbers of `MetaClass` and `ProcessClass`. Relocation methods see the same
references through `ObjDoRelocation`/`ObjDoUnRelocation` (a per-thread
flag, `KThread.T_fileReloc`).

The instance data keep the Port32 layout of the host ABI (64-bit optrs,
8-byte pointers on 64-bit hosts), so such object blocks are not
portable between hosts with different pointer sizes; portable
documents do not store objects (section 14.2).

ctest `kernel.geode`: the process `kgapp` saves objects of its own
class and of `kglib`'s class with references in the same block, to
another VM block and to a resource, closes the file, opens it again,
and sends them messages.

**Entry points in documents** (`ObjRelocateEntryPoint`,
`ObjUnRelocateEntryPoint`, `objectReloc.c`): the stored form is the
DOS16 `EntryPointRelocation`, 10 bytes on every host (the permanent
geode name, 8 chars, then the export number as a little-endian word;
the kernel is `"geos    "` with its `geos.gp` entry number, e.g.
`MetaClass` 0x2c6), so GrObj's actions and classes in documents stay
compatible. In memory the entry point is the export's address (`void *`,
what `ProcGetLibraryEntry` returns), so the `object.h` prototypes need
no Port32 variant. As in the asm the geode must be the current process
or one of its libraries (or the kernel); otherwise, or for an export
number the geode does not have, `ObjRelocateEntryPoint` returns NULL.
`ObjUnRelocateEntryPoint` of an address that is no such export is
fatal with EC (`ILLEGAL_SEGMENT_VALUE`, as the asm) and leaves a zeroed
structure without. ctest `kernel.geode` (on `kgapp`'s thread) checks
round trips and the stored bytes.

## 13e. The state file (`Object/objectFile.c`, P4)

As `objectFile.asm`. The routines are asm-only in 16-bit GEOS (the UI
calls them); in C:

```c
Boolean ObjAssocVMFile(VMFileHandle file, MemHandle *extra); /* TRUE: protocol error */
void ObjDisassocVMFile(void);
void ObjCloseVMFile(void);
void ObjSaveExtraStateBlock(MemHandle mh);
VMBlockHandle ObjMapSavedToState(MemHandle mh);
MemHandle ObjMapStateToSaved(VMBlockHandle vmbh, GeodeHandle gh);
```

The process keeps its state file in `GeodeCore.GC_vmHandle`
(`PH_vmHandle`); the blocks to save are its detachable object
resources and its saved blocks (`GC_savedBlocks`: duplicated detachable
resources and `ObjSaveBlock`). The file is a VM file in the DOS16
format (section 13b) with the asm kernel's user IDs: the resource
number for a resource, `VM_SAVED_UI`/`VM_SAVED_APP` for saved blocks
(who runs them), `VM_EXTRA_DATA` for the extra block. A new file gets
`FEA_PROTOCOL`/`FEA_RELEASE` of the process and a map block with the
protocols of its libraries; an old one must match them.

- **Saving** (`ObjDisassocVMFile`): each block is written as a copy,
  compacted as `CompactObjBlock` does (clean resource chunks become
  empty, chunks neither dirty nor from the resource go, master parts of
  `CLASSF_DISCARD_ON_SAVE` classes above a variant go, variable data
  without `VDF_SAVE_TO_STATE` goes) and unrelocated for a file (section
  13d). The blocks stay in memory: the process is about to exit.
- **Restoring** (`ObjAssocVMFile`): the asm kernel did this when a
  block was first locked (`FullObjLock`), because its resources came
  from the geode file then. Port32 builds resources when the geode is
  loaded, so it is done at once: the saved blocks come back as blocks
  of the process (VM ID = their VM block handle); then each resource
  with saved chunks is unrelocated, the chunks are merged in with the
  same chunk handles (`MergeObjBlock`, `LMemAllocAt`), and the resource
  is relocated again.
- A saved block made while a state file is open gets a VM block at
  once (`AllocEmptyVMBlock`); one made before gets an odd ID, replaced
  by a VM block in `ObjAssocVMFile`.

The instance data keep the layout of the host ABI, as in section 13d:
a state file belongs to one host ABI.

ctest `kernel.geode`: `kgapp` attaches to a new state file, changes an
object of a resource, adds an object to it and saves on
`MSG_META_DETACH` with an extra block; loaded again, it finds the
changed and the added object, the unchanged chunks of the resource,
its static GCN list and the duplicated block with its references.

## 13c. GEOS files and host names (`Driver/IFS/HostFS`, the HostFS driver, P4)

**The header is in the file on every host (decided 2026-11-11).** A
GEOS file (created without `FCF_NATIVE`) starts with the 256-byte
`GeosFileHeader` of DOS16 GEOS (`Include/Internal/fileStr.def`): the
signature, the GEOS name, type, flags, release, protocol, token,
creator, user notes, notice, creation date, password and desktop info.
The same file therefore works on DOS16, dos32 and Linux, copied either
way. Host extended attributes (xattrs) are not used for it: they would
be lost on the way to a FAT disk (only the DOS attribute bits use one,
see below).

- **Data.** A handle of a GEOS file reads and writes the data after the
  header (`KFile.KF_base`). `FilePos`, `FileSize` and `FileTruncate`
  count from there; the position never goes into the header. Truncating
  keeps the header. `FileOpen` takes any file that starts with the
  signature as a GEOS file. `FileCreate` of an existing file of the
  other kind is `ERROR_FILE_FORMAT_MISMATCH`.
- **Extended attributes** (`File/fileFile.c`, `fileIO.c` over the driver, kept by HostFS): `FileGet/SetPathExtAttributes`,
  `FileGet/SetHandleExtAttributes`, one attribute or `FEA_MULTIPLE`
  (the first error is returned, the others are still done).
  - The header fields are read and set as they are in the file (little
    endian). Strings may be shorter than their field.
  - `FEA_MODIFICATION`, `FEA_FILE_ATTR`, `FEA_SIZE` (the data),
    `FEA_FILE_ID` and `FEA_DOS_NAME` (the host name) come from the host.
  - A native file has no header attributes: getting one is
    `ERROR_ATTR_NOT_FOUND`, setting one `ERROR_ATTR_NOT_SUPPORTED`. Its
    `FEA_FILE_TYPE` is `GFT_NOT_GEOS_FILE`, its `FEA_NAME` the host name.
  - `FEA_NAME` is changed by `FileRename` only
    (`ERROR_ATTR_CANNOT_BE_SET`). `VMOpen` sets `GFT_VM` and the flags,
    as `VMCreateFileHeader` did.
- **Host names** (`Driver/IFS/HostFS`). Three layouts:
  - *DOS names* (dos32; `HostFSSetDosNames`): as the DOS file system
    driver (`dosVirtual.asm`, `dosPath.asm`). A GEOS file gets a
    generated 8.3 name: the first eight characters, illegal ones as `_`,
    upper case, then `.000`, `.001` and so on. A directory whose GEOS name
    is not exactly a DOS name gets one too, plus a `@DIRNAME.000` with
    its GEOS name (type `GFT_DIRECTORY`). A native file needs a DOS name
    (`ERROR_INVALID_LONGNAME`). Renaming within the directory changes
    only the name in the header.
  - *DOS names with long file names* (dos32 when DOS has the LFN API:
    Windows 9x, DOSLFN; detected at the first use), as the MSLF driver
    of DOS16 GEOS. GEOS files still get generated 8.3 names. Native
    files and directories may keep a long DOS name (up to 32
    characters, none of `" * / : < > ? \ |`). A directory with such a
    name needs no `@DIRNAME.000`.
  - *Long names* (the other hosts): the GEOS name is the host name.
  - **Lookup**, on every host, for each part of a path:
    1. the name itself (with DOS names without LFN only if it is a DOS
       name, since DOS would cut it to 8.3);
    2. the name in any case;
    3. the GEOS name in the headers of the files with likely
       extensions (`.000`–`.999`, `.GEO`, `.VM`, `.DB`, `.STA`, `.BIT`)
       and in the `@DIRNAME.000` of directories.

    So either layout can be read on any host. A DOS16 installation
    works on Linux as it is.
- **Moving trees.** `Port32/tools/geostree.py todos [--lfn]|tolong SRC
  DST` copies a tree into the other layout (ctest `tools.geostree`).
- **dos32** uses long file names where DOS has them (DJGPP `_use_lfn`;
  Open Watcom's C library has no LFN calls, so it uses 8.3 names) and
  keeps the case of 8.3 names (`_crt0_startup_flags`). DOS updates the directory entry of
  an open file only on a commit, so a new GEOS file is committed after
  its header is written; otherwise it could not be found by its GEOS
  name while open.
- **Choosing the layout.** As in DOS16 GEOS, `[system] primaryFSD` in
  the init file chooses it (`FSDLoadPrimary`, `FSD/fsdInit.c`):
  - `mslf.geo` selects DOS names with LFN. On a DOS without LFN it falls
    back to DOS names.
  - `ms3`, `ms4`, `ms7`, `dri`, `os2` and `ntfat` select DOS 8.3 names.
  - `hostfs.geo` selects long names.
  - Without the key, the host's layout is used.
  - A Linux tree can therefore be kept in the DOS16 layout, and be used
    by DOS16 GEOS at the same time.
- ctest `kernel.file.geos` covers all of this on every host, DOS
  included (DOS names, with and without LFN, are tested on Linux too;
  the QEMU DOS has no LFN).
- The DOS attribute bits (`FileAttrs`) on POSIX (`Ghal/Posix`):
  read-only is "no write permission for anybody", a directory is a
  directory. Hidden, system and archive go into the one-byte xattr
  `user.geos.dosattr`, the only xattr the port writes. Those three bits
  are lost on the way to a FAT disk, as they would be on a copy by a
  DOS tool that drops them. Archive is kept as DOS keeps it: a file
  without the xattr has it (one made by the host, or never given other
  bits), it is off only once `FileSetAttributes` takes it away, and
  writing to or truncating the file puts it back. A directory never
  has it. GeoManager's Get Info therefore shows a new file as Archive,
  as on DOS. ctest `ghal.fs` covers it, DOS included.

Links are records in the `@DIRNAME.000` of their directory after its
header, in the format of the DOS driver (`dosLink.asm`,
`dosConstant.def`):

- `DOSLinkHeader` (107 bytes): "LN00", the long name, type, flags,
  release, protocol, token, creator, desktop info, `FileAttrs` (with
  `FA_LINK`), geode attributes, the target's file ID, 16 bytes unused;
- `DOSLinkData`: the sizes of the saved disk, the path (no NUL) and the
  extra data, which follow.

A directory without `@DIRNAME.000` gets one for its first link, also
with long names. A link is found by its name (case does not matter)
when the host has no file of that name. `FileEnum` returns the links
after the files. A new link goes to the end; setting its extra data
moves it there, and deleting one moves the later ones up. A directory
whose `@DIRNAME.000` holds links is not empty. A link's `FEA_FILE_ID`
is made of the directory's path and its name. A damaged record ends the
list (DOS16 also truncated the file there).

Not yet: the DOS code page for characters
above 0x7f in names; `FEA_GEODE_ATTR`, `FEA_CUSTOM` and the
network attributes; `FileGetHandleAllExtAttributes`;
`FileCopyPathExtAttributes`.

## 13f. File system drivers, drives and disks (`Library/Kernel/FSD`, `Drive`, `Disk`, `Driver/IFS/HostFS/hostfsDriver.c`, P4)

The asm kernel talks to a file system driver through `DR_FS_*` calls of
its strategy routine (`Include/Internal/fsDriver.def`). Port32 keeps
the same split but uses C. A driver is an `FSDriver`: a table of C
functions (`CInclude/Internal/fsDriver.h`). Each function returns 0 or a
`FileError`.

| `FSDriver` | asm |
|---|---|
| `FSD_diskID`, `FSD_diskInit`, `FSD_diskInfo` | `DR_FS_DISK_ID`, `DISK_INIT`, `DISK_INFO` |
| `FSD_curPathSet` | `DR_FS_CUR_PATH_SET` |
| `FSD_open`, `FSD_create` | `DR_FS_ALLOC_OP` `FSAOF_OPEN`, `FSAOF_CREATE` |
| `FSD_read` ... `FSD_close`, `FSD_handleExtAttrs` | `DR_FS_HANDLE_OP` `FSHOF_*` |
| `FSD_createDir` ... `FSD_pathExtAttrs` | `DR_FS_PATH_OP` `FSPOF_*` |
| `FSD_fileEnum`, `FSD_enumAttr` | `DR_FS_FILE_ENUM` |

- **Paths** passed to a driver are absolute on its disk. They are
  `\`-separated, with `.` and `..` already resolved by the kernel, and
  use the names GEOS knows (long names). How the names map to the
  medium is up to the driver.
- **Positions and sizes** are those of the data. For a GEOS file this
  is the data after the `GeosFileHeader`.
- **Drives** (`FSD/fsdDrive.c`, `Drive/driveHigh.c`). A driver makes a
  drive with `FSDInitDrive(number, name, status, media, fsd, private)`.
  The drive API (`DriveGetStatus`, `DriveGetExtStatus`,
  `DriveGetDefaultMedia`, `DriveTestMediaSupport`, `DriveGetName`)
  reads this table.
- **Disks** (`Disk/diskHigh.c`). `DiskRegisterDisk` asks the driver for
  the ID of the medium in the drive. It then returns the disk with that
  ID, or registers a new one (`FSD_diskInit`).
  - A `DiskHandle` is an even number, so it never collides with a
    `StandardPath`, which is odd (`DISK_IS_STD_PATH_MASK`).
  - A standard path used as a disk stands for the disk of the top
    directory.
  - Also available: `DiskGetDrive`, `DiskGetVolumeName`,
    `DiskGetVolumeInfo`, `DiskGetVolumeFreeSpace` (from
    `ghal_fs_space`), `DiskCheckWritable`, `DiskCheckInUse` (open
    files), `DiskCheckUnnamed`, `DiskForEach` and `DiskFind`.
  - A disk without a volume name gets a made-up one, as in DOS16
    (`FSDGenNameless`): "Unnamed" and the next number. The flag
    `FDK_NAMELESS` marks it, and `DiskCheckUnnamed` tests that flag.
  - `DiskSave` writes the DOS16 `FSSavedDisk`: name, `DiskFlags`,
    media, the driver's name (empty for the primary one), ID, a private
    word and the drive's name. A standard path saves as a zero byte and
    the path. A buffer that is too small gives `FALSE` and the size
    needed.
  - `DiskRestore` finds the drive by name. A registered disk with the
    saved ID is returned. Otherwise the disk in the drive is registered
    and accepted if the drive is fixed or the ID matches. Failing that,
    the callback is asked; without one the result is 0 and the thread
    error is a `DiskRestoreError` (`DRE_*`).
- **HostFS** (`Driver/IFS/HostFS/hostfsDriver.c`). A drive is a host
  directory (`HostFSDriveData`). The driver contains what section 13c
  describes: host names, the `GeosFileHeader`, `@DIRNAME.000` and
  extended attributes.
  - Its disk ID is a hash of the directory. The disk has no volume
    name, so the kernel makes one up.
  - `FEA_FILE_ID` is a hash of the host path, the same for every name
    the file is reached by. `VMOpen` uses the disk and this ID to find
    a VM file that is already open.
  - HostFS serves Linux, GonWare and, for now, dos32 too.
- **Driver binding.** Until drivers are geodes, HostFS is linked into
  the kernel and the kernel makes drive `C`.

- **Floppy drives (dos32).** `[hostfs] drives = A=A:\` serves the DOS
  floppy drive A: (or `B=B:\`) through HostFS as a drive of removable
  media (`FSDAddFloppyDrive`, `FSD/fsdInit.c`). The BIOS says whether the
  unit exists and what it is (int 13h function 8): `DS_PRESENT |
  DS_MEDIA_REMOVABLE | DRIVE_5_25/DRIVE_3_5`, `DES_FORMATTABLE`, the
  highest-density medium as the default. `DriveTestMediaSupport` also
  takes the lower densities (1.44M takes 720K, 1.2M takes 360K, 320K,
  180K and 160K). The disk is not swapped under the kernel (`DiskRestore`
  is never asked), and the HostFS disk keeps its made-up name.
  - `DiskFormat` (`Library/Kernel/Format`) formats such a drive on the
    IOCTL path of the asm (DOS category 08h: get and set the BPB, format
    and verify track, read and write track), through `ghal_dos_int` and
    parameter blocks in conventional memory (`Format/formatIoctl.c`). It
    sets the BPB of the medium for the duration, formats and verifies
    every track, writes boot sector, FATs and root directory (volume
    label as a label entry there and in the boot sector), reads the
    reserved area back, and puts the drive's own parameters back, also
    after an error or a cancel. The callback gets 0, then the percentage
    after each track (cancel with TRUE: `FMT_ABORTED`); it runs without
    the host lock. Good and bad bytes come back, a track that does not
    format makes the clusters on it bad (FAT12). Other drives:
    `FMT_ERR_DRIVE_CANNOT_BE_FORMATTED`, a medium the drive does not
    take: `FMT_ERR_DRIVE_CANNOT_SUPPORT_GIVEN_FORMAT`.
  - `DiskCopy` (`Library/Kernel/Diskcopy`) copies the whole disk, sector
    for sector, from one floppy drive to another (or the same: the
    callback asks for the destination disk). The format is found in the
    boot sector; a destination that is not formatted as the source is
    formatted first (`DCC_REPORT_FORMAT_PCT`), a formatted one is
    verified (`DCC_VERIFY_DEST_DESTRUCTION`). The destination keeps its
    volume ID. Other drives:
    `ERR_SOURCE_DRIVE_DOESNT_SUPPORT_DISK_COPY`.
  - Tests (ctest `kernel.format`, `kernel.diskcopy.*`): QEMU gets raw
    images as drives A: and B: (`DOSRUN_FLOPPY`, `DOSRUN_FLOPPY_B` of
    `Port32/tools/dosrun.sh`), never a real device; the host checks the
    images afterwards with `fsck.fat`, `mdir` and `minfo`
    (`Port32/tools/floppyimg.sh`).
  - Not done: fixed disks and partitions, the BIOS-only paths for DOS
    before 3.2, floppies on Linux and GonWare, a test of GeoManager's
    Format Disk and Copy Disk boxes on dos32.
- **`DosExec`** still fails with `ERROR_UNSUPPORTED_FUNCTION` (the asm
  shut GEOS down and let the loader restart it; Loader32 has no such
  restart), and so do the DOS launchers of GeoManager.

Not yet:

- drivers as geodes, and their registration (`FSDRegister`);
- the DOS file system driver (IFS) for dos32 (decided 2026-12-15: HostFS stays, see Port-Inventory.md);
- drive locks, aliases and removing drives;
- removable media in general (the `DiskRestore` callback is never asked to swap
  disks), renaming disks, and real volume names (formatting and copying: dos32 floppies, above);
- a current directory per drive (`C:NAME` is relative to the root).

The link part of the interface (`FSD_createLink`, `FSD_readLink`,
`FSD_linkExtraData`, `FSDLinkEncountered`) is described in section 13a.

**Drives per host (planned, not built yet).** The kernel already takes
drive names of up to 32 characters (`DRIVE_NAME_MAX_LENGTH`) and up to
255 drives; only HostFS's `[hostfs] drives` is letters only.

- dos32: the DOS drive letters, as DOS16.
- Linux: everything is mounted under `/`, so letters do not fit. `C:`
  stays the GEOS top; named drives are added: `ROOT:` (`/`), `HOME:`
  (`$HOME`), and each further mount under its file system label (from
  `/proc/self/mountinfo`; hot plug later through udisks2 over the GAPI
  D-Bus client). Volume name = label, disk ID = file system UUID.
  `[hostfs] drives` takes names as well as letters. Letters keep the
  numbers `A`=0 ...; named drives take the free numbers from 26 on.
- GonWare (ring 3; GonWare phase 6, not built yet). Agreed with
  GonWare (its CONCEPT.md, 2026-11-20):
  1. A process sees the volumes GonWare gives it under their names
     (`SYS:`, `HOME:`, mapped NCP volumes) and letters for removable
     media while they exist; a `VOL_LIST`-style call gives name, label,
     a stable volume ID (FAT serial or GPT partition GUID; NSS volume
     GUID) and removable/hot-plug flags, with an event on arrival and
     removal. GEOS volume name = volume name, disk ID = volume ID.
  2. Paths `VOL:\path` (NWLIB style), `/` accepted as a separator, long
     names, case-insensitive and case-preserving. GEOS uses `VOL:\`
     directly, not the POSIX mapping.
  3. GEOS runs as the logged-in GDS user; NSS trustees apply. Denied
     rights come back as `GDOS_E*` codes mirroring the NetWare
     completion codes (0x80 in use, 0x84 no create, 0x8A/0x8B no
     delete/rename, 0x8C no modify, 0x9C invalid path), mapped 1:1 to
     `FileError`; effective rights can be asked per file and directory.
  4. The install at `SYS:\GEOS` (system part, read-only for users);
     `geos.ini`, state files and documents per user on
     `HOME:\<user>\GEOS`.
  5. A stable file ID: volume ID and a 64-bit entry ID (the NSS zid; the
     FAT rights overlay would keep one in its `TRUSTEE.DB`), used for
     `FEA_FILE_ID` and so for `VMOpen`.
  `C:\GONWARE` is only GonWare's ring-0 start area (as `C:\NWSERVER`
  was for NetWare); `C:` is a ring-0 matter. `SYS:` is a volume of its
  own (NSS later; until then the GWTRUST rights overlay presents a FAT
  volume or directory tree as `SYS:` with trustees). The display: the
  GHAL backend draws through GWVIDEO tier 1, the UEFI GOP frame buffer
  as the baseline; mode-setting drivers come later (bochs-display,
  virtio-gpu first).
  Input and the user's settings: GonWare only delivers the devices and
  their raw events (keyboard scan codes with press and release, mouse
  motion relative or absolute, buttons, wheel; devices arriving and
  leaving) and the display modes a driver offers. What they mean is
  GEOS's, per user in the user's `geos.ini`: the screen resolution
  (chosen from the offered modes), the keyboard layout (GEOS's keyboard
  driver maps the scan codes, as on DOS), mouse speed and acceleration,
  double click time, left-handed. GonWare's own console layout is a
  separate matter. System settings (IP, IPX, NTP, time zone, drivers)
  are not in `geos.ini`: the Preferences modules read and write them
  through GAPI calls to GonWare, which checks the caller's GDS rights
  (a refusal asks for elevation). GonWare sends events through one
  queue: volumes arriving and leaving, input devices, display modes,
  time, network configuration, shutdown and suspend requests, the lock.
  The lock screen is GonWare's, one for console and GUI; GEOS may ask
  for it and hears when it locks and unlocks (proposed, 2026-11-20).

## 13g. FileEnum (`File/fileEnum.c`, P4)

`FileEnum` works as in the asm kernel (`fileEnum.asm`):

- For each entry the driver reports (`FSD_fileEnum`), the kernel
  collects the attributes named in `FEP_returnAttrs`, `FEP_matchAttrs`
  and `FEP_callbackAttrs`, plus `FEA_FILE_ATTR`, `FEA_FILE_TYPE` and
  `FEA_NAME`.
  - They go into the `FileEnumCallbackData`, an array of
    `FileExtAttrDesc`.
  - An attribute of a fixed size (`extAttrSizes`: a token, a protocol,
    the dates, ...) is asked of the driver whole, even if a descriptor
    names fewer bytes; such a descriptor (GeoManager matches the four
    characters of a token) compares or returns the first bytes.
  - An attribute the entry does not have has a null `FEAD_value`.
  - The kernel fills in `FEA_PATH_INFO`, `FEA_DISK` and
    `FEA_DRIVE_STATUS` itself.
- **Directories** are taken if `FESF_DIRS` is set.
- **Other entries** must pass two checks:
  - They must match `FEP_matchAttrs`:
    - Bit attributes (`FEA_FILE_ATTR`, `FEA_FLAGS`, `FEA_GEODE_ATTR`,
      `FEA_PATH_INFO`, `FEA_DRIVE_STATUS`): `FEAD_value` is not a
      pointer. Its low 16 bits are the bits that must be set, the next
      16 bits the bits that must be clear (the asm offset and segment).
    - Strings must be equal.
    - Anything else must be byte-for-byte the same.
  - They must have one of the file types in `FEP_searchFlags`.
- **Then the callback** (`FESF_CALLBACK`) decides. It accepts an entry
  by returning non-zero, as documented.
  - `FileEnumWildcard` returns TRUE for a match, as documented (the asm
    C stub returned the opposite).
  - `FEP_callback` NULL (`FESC_WILDCARD`) means the standard wildcard
    callback: `*`, `?`, `[..]`, `[^..]`, `\` escapes. The pattern is
    in `FEP_cbData1`; ignore case if the low byte of `FEP_cbData2` is
    non-zero.
- **Return types.** `FEP_returnAttrs` may be a
  `FileEnumStandardReturnType` cast to a pointer. In a return array,
  `FEAD_value` is the offset within the entry. Attributes the entry
  does not have are zero.
- **Buffer limits.** `FEP_bufSize`, `FEP_skipCount`,
  `FESF_LEAVE_HEADER` and `FESRT_COUNT_ONLY` work as before. The
  matches that did not fit go to `*numNoFit`. If there are no entries,
  there is no buffer, unless a header was asked for.
- **Standard subdirectories.** In a standard path itself (not below
  it), its standard subdirectories are entries even if they do not
  exist on the disk (`FEEnumSpecials`). A standard path that does not
  exist enumerates as empty.
- **Return value.** The number of entries, or -1 with
  `ThreadGetError`.

Port32 differences:

- `FEP_cbData1` and `FEP_cbData2` are `uintptr_t`, so they can hold a
  pointer (`CInclude/fileEnum.h`).
- The callback is called with frame 0. `FileEnumWildcard` finds its
  `FileEnum` through the calling thread.
- With `FESF_REAL_SKIP`, `FEP_skipCount` is set to the real skip count
  for the next call (the DI of the asm routine): the number of entries
  passed before the first one that did not fit.

Standard paths spread over several directories: section 13a.

Not yet: `FEA_CUSTOM`,
and the order of entries (it is the host's directory order).

## 13h. The init file (`Library/Kernel/Initfile`, P4)

The init file routines of `CInclude/initfile.h` work on the same files
as the asm kernel: geos.ini and the files it chains to.

**Format** (as before, `initfileLow.asm`, `initfileConstruct.asm`):

- `[category]` lines, then `key = value` lines. `;` starts a comment.
- Categories and keys compare without case and without spaces and tabs
  (`"My Cat"` is `mycat`).
- A value ends at the comment or the line end; spaces and tabs before
  them do not count.
- A value of several lines is a blob, `{` to `}`.
  - In a blob, `\` escapes `{`, `[`, `}` and `\`; `\n` and `\r` are a
    lone LF and CR.
  - Outside a blob only `\{` and `\[` are escapes.
- What `InitFileWriteString` writes:
  - A string becomes a blob if it starts or ends with a blank, or holds a
    line end or a `;`.
  - The empty string is `{}`.
  - Lines end with CR/LF.
- Integers are decimal; booleans are `true` and `false`.
- Data are two hex digits per byte, 20 bytes per line, and in a blob when
  the entry is longer than 40 columns.
- String sections are lines: runs of characters from the space up,
  separated by control characters.

**Files** (`Loader/ini.asm`):

- The init files are read on first use. The first is `geos.ini` in the
  top directory (`GEOS.INI` is also tried).
- `[paths] ini` names further files, separated by spaces, up to four in
  all.
- Reads search the files in order:
  - `IFRF_FIRST_ONLY`: the first file only.
  - `IFRF_READ_ALL`: every file; the values are joined by CR/LF.
- Writes and deletions change the first file, in memory.
  - `InitFileCommit` writes it back.
  - A file that cannot be written (a read-only geos.ini) is left alone.
- `InitFileSave` and `InitFileRevert` copy the first file to and from
  `ini.bak` in PRIVDATA.
- `InitFileReset` (kernel only) forgets what was read, e.g. after
  `FileSetTopHostPath`.

**Layered init files** (the first file is the primary one, the files
it chains to are lower, factory files; TechDocs/Markdown/Tools/tini.md
9.1):

- A value `@deleted` (that token, outside a blob, with blanks and a
  comment around it) is a deletion marker. The key is missing there
  and in the files after it, for every type and every read flag;
  `IFRF_READ_ALL` keeps what files before it gave.
- `InitFileDeleteEntry` writes the marker if a lower file gives a
  value (an empty one, zero and false count), keeps an existing
  marker, and else removes the entry. A write replaces the marker.
  `InitFileWriteString("@deleted")` writes a blob, which is data.
  `InitFileDeleteCategory` only removes.
- A list key is merged if `key.list` (read as any value: the first
  file that has it decides) is `merged` or `local-first` (any case)
  and there is a lower file. Its visible list is the factory entries
  of the lower files (up to a marker) without those in the primary
  `key.disabled`, then the primary entries (`local-first` with local
  entries: the other way round). Entries compare as token streams:
  blanks count only between two word characters, and in quotes. Each
  entry is listed once.
  - Reads (`InitFileReadString*`, `InitFileReadStringSection*`,
    `InitFileEnumStringSection`) give the visible list;
    `IFRF_FIRST_ONLY` the raw primary list. An explicitly empty list
    is present with no entries; a primary marker makes it missing.
  - `InitFileWriteString`: the string is the new list. Factory entries
    in it stay factory entries, the other factory entries go into
    `key.disabled`, the rest is stored locally. An empty string is an
    explicitly empty list.
  - `InitFileWriteStringSection` enables a disabled factory entry
    again, else appends a local entry (and lifts a primary marker).
  - `InitFileDeleteStringSection` removes the entry at that position of
    the visible list and every equal one: factory entries into
    `key.disabled`, local ones out.
  - `InitFileDeleteEntry` returns the list to its factory list (the
    local list and `key.disabled` go).
- `InitFileWriteStringSection` on an unmarked list that only a lower
  file has copies that list into the primary file first.
  `InitFileDeleteStringSection` on one removes from the list as it is
  read and writes the rest to the primary file.
- `InitFileWriteInteger` and `InitFileWriteBoolean` never treat a key as
  a list.
- The asm kernel rewrites a list through a snapshot it keeps between
  calls; the port computes the result in one call, so there is nothing
  pending for `InitFileSave`, `InitFileCommit` or
  `InitFileDeleteCategory` to finish.

**Return values** follow the C stubs of `initfileC.asm`:

- Reading routines return TRUE on error. A string read into a buffer is
  cut to the buffer.
- `InitFileEnumStringSection` returns TRUE only if the callback stopped
  the enumeration.
- `InitFileReadAllInteger` returns TRUE if the callback stopped it, or if
  no file has the key.

Port32 differences:

- **Lenient reading.** These cases are read the way an editor of the
  file means them; the asm kernel misread them:
  - A line without `=` is skipped by itself.
  - `key =` with nothing after it is empty, unless a blob starts on the
    next line.
  - A blob may start with `{` and a lone LF (a file edited on Linux).
  - A boolean may end at the end of the file.
  - A section must fit into the buffer together with its null.
  - `IFRF_READ_ALL` also reads into a buffer.
- **Files.**
  - The files of `[paths] ini` are GEOS paths (a drive name, or relative
    to the top directory), not host paths.
  - Without a geos.ini the first file starts empty, and `InitFileCommit`
    creates it.
  - The file is not kept open between commits.
- **Grab.** `InitFileGrab` copies the passed block. What is written
  while grabbed goes back into the block (with a `C_CTRL_Z` at the end)
  at `InitFileRelease`; until then other threads wait.

The loader's `/p<suffix>` switch makes `[paths] ini<suffix>` name the
further files (13i). Not yet: geosec.ini, the hash table of the
categories, `InitFileBackupLanguage`/`InitFileSwitchLanguages`, and
`InitFilePushPrimaryFile`/`InitFilePopPrimaryFile`.

## 13i. Starting the kernel (`Library/Kernel/Boot`, `Loader`, P4)

`Loader/main.c` is the program that starts GEOS on the host (`geos`,
`geos.exe` on dos32), after `LoadGeos` of `Loader/main.asm`.

- **Top and command tail.** As the DOS loader, it takes the current
  directory as the GEOS top. Its arguments, joined by blanks, are the
  command tail.
- **Switches.** The kernel reads the switches of the DOS16 loader from
  the tail itself (`Sys/sysInit.c`; `GetIniKey`, `ParseCmdLineStdPaths`
  and `SysCheckArg`):
  - `/p<suffix>`: the key `ini<suffix>` of `[paths]`, not `ini`, names
    the further init files (13h);
  - `/sp_<key>:<dir>`: a directory of a standard path, before those of
    `[paths]` (`<key>` as in `[paths]`, lower case: `system`,
    `userdatafont`; the letters of `sp_` in either case);
  - `/s`, `/r`, `/log`: `SCF_UNDER_SWAT`, `SCF_RESTARTED`,
    `SCF_LOGGING` (exact, case counts);
  - the memory switches `/m<nnn>`, `/mr<nnn>` and `/nomem` mean nothing
    on a host and are skipped, as are unknown switches.
  As in DOS16 a `/` anywhere in the tail starts a switch.
  `CInclude/system.h` had `SCF_RESTARTED` as `0x80` (the bit of
  `SCF_UNDER_SWAT`); it is `0x08`, as in `system.def`.
  `kernel.boot` boots with `/pxx /s /log /m512 /sp_system:D:\APPS`.
- **`KernelBoot`** (`bootInit.c`, after `InitGeos`) does, in order:
  1. the first thread and the timer;
  2. the top as drive C, and the initial path `SP_TOP`;
  3. the primary file system driver (`FSDLoadPrimary`): the HostFS name
     layout (§13c) and its drives;
  4. the standard paths of `[paths]` (§13a), then the power management
     driver of `[system] power` (below);
  5. the fonts, the font drivers and the memory video driver (§13n,
     §7.5);
  6. the input manager and the keyboard driver (§13j, §7.3);
  7. the UI (`LoadUI`);
  8. the geode the command tail names (`ProcessCommandLine`).
- **Drives.** DOS16's file system driver made a drive for each DOS
  drive. HostFS serves the top as drive C. `[hostfs] drives` gives it
  more: `D=/srv/geos E=/mnt/cd`, a letter, `=`, a host directory,
  separated by blanks or line ends. A host path with a blank cannot be
  given. The key is new in Port32.
- **The power driver.** `[system] power` names it, loaded from
  `SP_POWER_DRIVERS` with `POWER_PROTO` (3.0) and made the default
  `GDDT_POWER_MANAGEMENT` driver (§7.7). Without the key there is none;
  DOS16 then looked for a Poqet palmtop. A driver that does not load is
  not fatal, as in DOS16. Then `SST_DEVICE_POWER` notifications are
  ignored, unless the driver has hooked them.
- **Other drivers.** The memory drivers of `[system] memory` (EMS, XMS,
  extended memory) have no place in Port32: the host gives the memory.
  The mouse and the screen video driver are the UI's to load, as in
  DOS16.
- **The UI.** `[ui] generic` names the UI geode, loaded from
  `SP_SYSTEM` (`BootLoadUI`). If it fails, `ui.geo` is tried, and if
  that fails too, `CANNOT_LOAD_UI` is fatal. Without the key no UI is
  loaded. `kernelUIHandle` (`SGIT_UI_PROCESS`) holds it; the loader
  sets it before the UI's process runs (`kernelLoadingUI`), so the UI
  knows at its attach that it is the system's UI.
- **Screens for errors.** `SysRegisterScreen` notes each screen the UI
  registers, for the error boxes the C kernel does not show yet.
- **The command tail.** The switches (`/x...`, up to a blank) are
  skipped. The rest is loaded as a process from `SP_SYSTEM`, the path
  `LoadUI` left, as DOS16 did. `KernelBoot` returns that process.
- **Running.** DOS16 turned the boot thread into the scheduler's idle
  loop. Here the host schedules the threads. `KernelRun` keeps the boot
  thread waiting until no process is left or GEOS ends, and returns the
  exit flags. `geos` then prints the reason, if there is one, and exits
  with 1 after a dirty end.

**Shutdown** (`Sys/sysMisc.c` after `SysShutdown` of `sysMisc.asm` and
`sysC.asm`):

- The arguments follow `system.h`:
  - `SST_CLEAN`, `SST_SUSPEND`, `SST_CLEAN_REBOOT`, `SST_POWER_OFF`:
    `optr ackOD, Message ackMsg`;
  - `SST_DIRTY`, `SST_FINAL`: `const char *reason` (NULL for none);
  - `SST_CONFIRM_END`: `Boolean allow`.
- **A clean shutdown or suspend** sends `MSG_META_CONFIRM_SHUTDOWN
  (word confirmed, GCNShutdownControlType type)` to the objects on
  `GCNSLT_SHUTDOWN_CONTROL`.
  - Each answers with `SST_CONFIRM_START` and then `SST_CONFIRM_END`.
    `SST_CONFIRM_START` gives the right to ask the user, one at a time;
    it returns TRUE when someone has refused already.
  - After the last answer, `ackOD` gets `ackMsg` with `{ word confirmed }`.
    Without an `ackOD`, the UI gets `MSG_META_DETACH` if all agreed.
  - Only one clean shutdown or suspend runs at a time; another call
    returns TRUE.
- **`SST_CLEAN_FORCED`** detaches the UI, which comes back with
  `SST_FINAL`. Without a UI it ends GEOS at once.
- **`SST_RESTART`** returns TRUE: the C kernel cannot reload itself.
  DOS16 returned the same when it could not find `loader.exe`.

**EndGeos** (`Boot/bootBoot.c`), reached through `SST_DIRTY`,
`SST_FINAL`, `SST_PANIC` and `SST_REBOOT`:

1. clears the file change list;
2. gives `DR_EXIT` to the drivers that are not system drivers;
3. closes the files still open;
4. gives `DR_EXIT` to the system drivers;
5. for a reboot or power off (`KEF_RESET`, `KEF_POWER_OFF`): when GEOS
   is the user's session (`[system] hostRole`; on DOS by default), it
   asks the host through `gapi_power_do`. On DOS that is the reset of
   `bootBoot.asm` (warm start flag and keyboard controller) or APM, and
   it does not return. On Linux it asks logind, which then ends the
   session. As a guest, or if the host refuses (logged), only GEOS ends;
6. lets `KernelRun` return `KEF_DIRTY`, `KEF_RESET` or `KEF_POWER_OFF`,
   and the reason (`KernelExitMessage`).

On every thread but the boot thread, EndGeos does not return, as in
DOS16: the thread waits until the program ends the process. On the boot
thread it returns.

**`GEOS_ACT.IVE`** (after `InitSys` and `EndGeos`):
- `KernelBoot` creates it in the top. If it is there already, the last
  run did not end cleanly, and `SysGetConfig` reports `SCF_CRASHED`.
- A clean end deletes it; a dirty end leaves it.

**`SysGetConfig`** returns:
- `SCF_RTC | SCF_COPROC`, because every host has a clock and floating
  point, plus `SCF_CRASHED` when it applies;
- processor `SPT_80486`, the newest the type knows;
- machine `SMT_UNKNOWN`.

ctest `kernel.shutdown` stands queues in for the objects on the list
and for `ackOD`. It checks:

- a confirmed shutdown, and a second one refused while it runs;
- a suspend refused by one of two objects;
- `SST_RESTART`;
- `SST_DIRTY` from another thread: the reason, the files closed, the
  thread kept;
- `SCF_CRASHED` after a left-over `GEOS_ACT.IVE`, which the dirty end
  keeps.

`kernel.boot` ends cleanly with `SST_FINAL` on the boot thread and
checks that `GEOS_ACT.IVE` is gone.

It needs no geodes, so it also runs on Open Watcom.

ctest `kernel.boot` checks the chain on every host that loads geodes
(not Open Watcom):

- a geos.ini gives drive D;
- `[paths] system` puts `D:\GEODES` into `SP_SYSTEM`;
- `[ui] generic` names `kglib.geo`;
- the tail `/a /bc kgapp.geo` loads the process. Both geodes exist only
  on drive D.

Not yet:

- patches, the log file, `documentIsTop`, `FSDInitComplete`;
- `ExitFSD`, the task driver, the power-off message, and the
  switches `/s` and `/log` (`SCF_UNDER_SWAT`, `SCF_LOGGING`).

## 13j. The input manager (`Library/Kernel/IM`, P4)

The input manager is an event thread of the kernel with `IMClass`, a
subclass of `ProcessClass` (`IM/imInit.c`). `KernelBoot` makes it,
stopped, before the drivers load (`InitIM`). The drivers add their
monitors and send to it. It starts when the drivers are loaded. Its
`MSG_META_ATTACH` finds the default keyboard driver and reads
`[input]`: `leftHanded`, `doubleClickTime`, `rebootOnReset` and
`quickShutdownOnReset`.

**Messages.** `IM_FIRST_MESSAGE` is 8704 (`CInclude/Internal/im.h`).
- The drivers send `MSG_IM_PTR_CHANGE`, `MSG_IM_BUTTON_CHANGE`,
  `MSG_IM_KBD_SCAN` and `MSG_IM_MOUSE_WHEEL_VERTICAL` (8727).
- Their parameters are `IMParams`: `cx`, `dx` and `bp` as words, then
  `si`, the driver handle, as a `Handle`.
- What goes out are `MSG_META_KBD_CHAR` (119), `MSG_META_MOUSE_BUTTON`
  (117), `_PTR` (118), `_DRAG` (123), `_WHEEL_VERTICAL` (124) and
  `MSG_META_LEAVE_CONSTRAIN` (22). Their parameters are goc's three
  words `cx`, `dx` and `bp`. The wheel's prototype returns
  `MouseReturnParams`, so its parameters start with that pointer:
  `ImWheelParams` (`im.h`), the pointer NULL. ctest `kernel.obj` checks
  all these numbers against goc.

**The monitor chain** (`IM/imMonitors.c`). Every event goes through the
monitors in the order of their levels:

| Level | Name | What it does |
|---|---|---|
| 20 | `ML_DRIVER` | the keyboard driver |
| 40 | `ML_COMBINE` | pointer changes summed into a position; button state, double press, drag (by distance and by time), the lost drag on a release with the release held back (`MF_MORE_TO_DO`), the wheel, the shift state after a state key, `<Ctrl><Alt><Del>` ending GEOS (`SST_CLEAN_FORCED`, the second time `SST_DIRTY`, or `SST_REBOOT`) |
| 60 | `ML_PTR_PERTURB` | the rectangle of `ImConstrainMouse` |
| 100 | `ML_OUTPUT` | the screen limits; the events go to the output |

- A monitor is a C function on an `ImEvent` (message, `cx`, `dx`, `bp`,
  `si`). It returns `MonitorFlags`. Message 0 asks a monitor that said
  `MF_MORE_TO_DO` for its next event.
- `ImAddMonitor(mon, level, routine)` returns the input manager's
  thread.
- `ImRemoveMonitor` waits on a semaphore of the monitor while the chain
  is inside it.

**Pointer events.** DOS16 folded a pointer event into the last one in
the output queue when it had the same button info (`CombineMouseEvent`,
`MF_CUSTOM`). The C kernel has no custom combining. Instead, a pointer
event with the button info of the last one sent replaces the last event
in the queue (`MF_CHECK_DUPLICATE`, `MF_REPLACE`, `MF_CHECK_LAST_ONLY`).

**Routines** (`IM/imMisc.c`, exported as in `geos.gp`):
- input: `ImGrabInput`, `ImReleaseInput`, `ImInfoInputProcess`;
- buttons: `ImSetDoubleClick`, `ImInfoDoubleClick`, `ImGetButtonState`;
- pointer: `ImGetMousePos`, `ImPtrJump`, `ImForcePtrMethod`,
  `ImConstrainMouse`, `ImUnconstrainMouse`.

Positions are screen positions (DOS16 converted them for a window
passed in di).

**The pointer on the screen** (`IM/imPtr.c`, after `imPtr.asm`).
`ImSetPtrWin(driver, root, x, y)` puts the pointer on a root window
(the asm's `ax`, `bx`, `cx`, `dx`). `ImGetPtrWin(&driver)` returns the
window and the driver's handle:
- the window's bounds become the pointer's limits;
- its video driver draws the pointer. `DR_VID_MOVEPTR` moves it and
  returns the save under areas under it (`vidcomUnder.c`);
- without a root window, `ImSetScreenLimits` sets the limits and
  nothing is drawn.

Each move of the pointer that the output monitor passes on moves the
image (`CallMovePtr`). Then it tells the window system (`WinMovePtr`,
§13l). A button, key or wheel event first calls
`WinEnsureChangeNotification`, so the UI knows the window under the
pointer before it gets the event.

`ImSetPtrImage(level, ptrDef)` sets the image of one of the ten levels
(`PtrImageLevel`, `PIL_SYSTEM` first). An image is an optr to a
`PointerDef` chunk, which is locked while the driver takes it
(`DR_VID_SETPTR`). The first level with an image is shown, or the
driver's default if there is none. `ConstructOptr(0, PIV_UPDATE)` loads
the current image again. `PIV_VIDEO_DRIVER_DEFAULT` counts as no image,
as in the asm.

`ImSetPtrFlags(set, clear)` returns the old `PtrFlags`; `ImGetPtrFlags`
reads them (`Internal/im.h`).
- `PF_HIDE_PTR_IF_NOT_OF_ALWAYS_SHOW_TYPE` hides the pointer
  (`DR_VID_HIDEPTR`) unless its image has `PDW_ALWAYS_SHOW_PTR`, as the
  busy pointer has. It is shown again for such an image, or when the
  flag is cleared.
- With `PF_DISEMBODIED_PTR` the pointer does not follow the mouse. Only
  the save under areas at the mouse are checked (`DR_VID_CHECK_UNDER`),
  for `WinMovePtr`.
- ctest `kernel.win` checks both through its pointer driver.

`ImBumpMouse(msg, xBump, yBump)` sends `msg` to the output (cx, dx the
bump) and moves the pointer at once, with the monitor chain held; the
pointer event after it has the new position (ctest `kernel.im`).

**The screen saver** (`IM/imScreenSaver.c`) counts down in steps of 15
seconds once `MSG_IM_ENABLE_SCREEN_SAVER` is sent; the delay is
`MSG_IM_SET_SCREEN_SAVER_DELAY` (minutes, 15 at the start).
- At zero, the saver of `MSG_IM_INSTALL_SCREEN_SAVER` gets its begin
  message. Without one, the pointer's video driver gets
  `DR_VID_SCREEN_OFF`. Input brings the screens back (the end message,
  or `DR_VID_SCREEN_ON`); a pointer event that does not move does not.
- Install and remove take `IMScreenSaverParams` (`Internal/im.h`): the
  64-bit optr, then the begin and end messages. DOS16 passed them in
  cx:dx, si and bp.
- While `SysDisableAPO` holds, the screens are not blanked.
- `GCNSLT_SCREEN_SAVER_NOTIFICATIONS` gets `MSG_META_NOTIFY` with the
  `ScrSaverStatus` on enable, disable, blank and the deactivate message,
  not when input unblanks, as in the asm.
- When the count reaches zero, the power management driver comes first
  (`DR_POWER_LONG_TERM_IDLE`). If it returns carry (it dealt with it,
  turned the machine off), the count starts again and the screens stay
  as they are.

ctest `kernel.im` runs it with a queue as the saver.

**The move/resize xor** (`IM/imMisc.c`): `ImStartMoveResize` takes a
`StartMoveResizeParams` (`Internal/im.h`; DOS16 passed registers and
words on the stack) and returns TRUE if an xor is going already.
- The input manager starts it on its thread (`MSG_IM_START_XOR`): the
  bounds in screen coordinates, the limits of the pointer for the
  minimum and maximum size of a resize, the pointer moved into them at
  once, then `DR_VID_SET_XOR` to the pointer's video driver, which moves
  the region with the pointer (`VidCom/vidcomXOR.c`).
- Pointer events keep the pointer within the limits. The xor ends on
  the release flags: a button state on any pointer or button event, or
  a button action (`XF_END_MATCH_ACTION`) on a button event. It also
  ends with `ImStopMoveResize` (`MSG_IM_STOP_XOR`); both send
  `DR_VID_CLEAR_XOR`.
- Flipping (`XF_FLIP_*`) is not supported, as in the asm.
- ctest `kernel.im` checks it with a root window and a driver of its own.

**Not yet:**
- pen and ink;
- re-centering a pen's pointer.

DOS16 built without `QUIET_PTR_SUPPORT` and `INPUT_MESSAGE_RECEIPT`, and
so does the C kernel.

ctest `kernel.im` sends what pointer drivers send and reads the output.
It checks:
- relative and absolute moves;
- presses, releases and the button state;
- the double press and the time limit;
- the drag, and the lost drag;
- left-handed buttons and the wheel;
- keys;
- monitors of its own, with `MF_MORE_TO_DO`, eaten events and
  `ImRemoveMonitor`;
- `ImConstrainMouse` with `MSG_META_LEAVE_CONSTRAIN`;
- the screen limits and the grab.

ctest `driver.keyboard` covers the way from the HID event to
`MSG_META_KBD_CHAR`.

**Pen mode** (`imPen.c` beside `imPen.asm`). The boot reads `[system]
penBased`, `inkTimeout`, `penWidth` and `autoCursorCentering`
(`BootLoadPenDefaults`); `SysGetPenMode` answers from them.
- `ImStartPenMode` and `ImEndPenMode` are what the UI calls. `ImEndPenMode`
  queues `MSG_IM_EXIT_PEN_MODE`.
- The ink monitor sits at `ML_INK` (80), after the pointer combination.
  It collects points in a circular buffer, draws them into a
  transparent root window over the pointer's, and keeps or gives up a
  save under area through the pointer's video driver.
- `ImInkReply(gstate, brushSize, callback)` takes the flow's answer.
  The asm passed it in registers; the C kernel queues
  `MSG_IM_INK_REPLY_POSITIVE` or `_NEGATIVE` with `ImInkReplyParams`
  (`im.h`). The gesture callback is a C function
  `Boolean (Point *points, word numPoints, word numStrokes)`.
- The ink goes out as `MSG_META_NOTIFY_WITH_DATA_BLOCK` with
  `GWNT_INK`. Its block handle travels in the event's `si`. The output
  gets `{word cx, dx; MemHandle data}`. `MSG_IM_INK_TIMEOUT` carries the
  timer id in `bp`, as other timer events do.
- Erasing the ink asks the UI to redraw: `MSG_IM_REDRAW_AREA` in the
  IM, then `MSG_META_INVAL_BOUNDS` to the UI with `ImRedrawAreaParams`.
  The UI declares it as `MSG_META_P32_INVAL_BOUNDS(InvalBoundsParams *)`
  (`uProcC.goh`) and calls `WinInvalTree`.
- The window is opened with `WCF_TRANSPARENT | WCF_PLAIN`. The C
  `WinOpen` takes the color flags unshifted.
- The window is opened on the pointer's video driver, the one that
  `ImSetPtrWin` was given.

## 13k. Graphics (`Library/Kernel/Graphics`, P6)

**Regions** (`graphicsRegion.c` beside `graphicsRegion.asm`) are the
DOS16 format without bounds words:
- lines of the bottom y of a band, its on/off x pairs (inclusive) and
  `EOREGREC`;
- one more `EOREGREC` ends the region;
- the first band reaches up to the top of the coordinate space, and
  below the last one the region is empty.

The routines:
- `GrPtrRegOp` and `GrChunkRegOp` (`CInclude/Internal/grWinInt.h`)
  compute AND, OR and NOT. NOT works within `MIN_COORD` ..
  `MAX_COORD - 1`, as in the asm.
- One walk over the bands of both regions does all three operations.
  It merges equal neighbouring bands and touching pairs, and leaves out
  an empty last band. A result may therefore be shorter than the asm's
  for the same area.
- When the result does not fit, `GrPtrRegOp` says so and returns the
  size to try again with. This holds for NOT too (the asm did not check
  there).
- `GrChunkRegOp` takes optrs. It resizes the result chunk and
  dereferences after each resize.
- `GrMoveReg`, `GrGetPtrRegBounds`, `GrTestPointInReg` and
  `GrTestRectInReg` are as in `graphics.h`.

ctest `kernel.region` checks AND, OR and NOT of random unions of
rectangles point by point.

**Graphics states** (`graphicsState.c`, `graphicsGetState.c` and
`graphicsColor.c`, beside their asm files):
- A GState is an LMem block of type `LMEM_TYPE_GSTATE`, with the
  `GState` structure (`CInclude/Internal/gstate.h`, 32-bit handles) as
  its header.
- `GrCreateState` fills in the defaults of `GState <>`. There is no
  cache of free GStates.
- `GrSaveState` copies the whole block into a block of its own, linked
  by `GS_saveStateLink`. `GrRestoreState` copies it back and clears the
  window's cached flags if the window's `W_curState` is this GState.
- A color is kept as both a palette index and an RGB value. RGB maps to
  the closest entry by the asm's distance (`MapRGBtoIndex`): on the
  default palette, the first 32 entries and then one entry of the color
  cube. The palette is the window's (`W_palette`) or the default.
- `GrCreatePalette` gives a window its own palette, the default one at
  first, as a chunk of 256 RGB values in the window block.
  `GrSetPalette` and `GrSetPaletteEntry` change it, and
  `GrDestroyPalette` frees it. `GrGetPalette` returns a block with the
  number of entries (256) followed by the window's or the default
  values, as in the asm. None of these reach the device;
  `WinRealizePalette` does (§13l). Graphics strings record them
  (`GR_CREATE_PALETTE`, `GR_DESTROY_PALETTE`, `GR_SET_PALETTE_ENTRY`,
  `GR_SET_PALETTE`); paths do not.
- Draw masks come from the system table (`graphicsTables.c`, taken from
  `graphicsTables.asm`) and are lined up with `GS_xShift` and
  `GS_yShift`, as in `GrShiftMask`.
- The `AttrOpts` flags follow the asm (`CalcRectOpts`, `SetMask`).
- The setters and getters have the C API of `graphics.h`.

Not yet:
- graphics strings and paths: a setter only changes the GState;
- the fonts: see §13n;
- devices with 16 colors or fewer.

ctest `kernel.gstate` checks:
- the defaults;
- index, RGB, color cube, grey and CMY colors;
- a window's palette;
- masks with their `AttrOpts` and alignment;
- line, area and text attributes;
- nested save and restore;
- destroying a GState whose window holds it in `W_curState`.

**Fixed point math** (`graphicsMath.c` beside `graphicsMath.asm` and
`graphicsMathObscure.asm`) gives the asm's results bit for bit:
- products of the magnitudes, truncated (`GrMulWWFixed`,
  `GrMulDWFixed`); quotients truncated, `GrSDivDWFbyWWF` rounded; an
  overflowing quotient is 0;
- `GrReciprocal32` is the truncated `1.0 / v`;
- `GrSqrRootWWFixed` takes two Newton steps as the asm;
- sine and cosine interpolate the asm's tables (taken into
  `graphicsTables.c`), with its step in the last degree; the arc sine
  searches the table and mirrors only the integer part in the other
  quadrants, as the asm.
- `GrPolarToCartesian` (`graphicsMathObscure.c`; the C prototype is
  Port32 only, the 16-bit `graphics.h` had none) gives
  `x = GrMulWWFixed(cos, r)` and `y = -GrMulWWFixed(sin, r)` with the
  quick sine and cosine above (angle counterclockwise from the x axis,
  y growing downward), as the asm.

**Transformations** (`graphicsTransformUtils.c`, `graphicsTransform.c`,
`graphicsUtils.c`):
- a point is a row vector, `x' = 11 x + 21 y + 31`,
  `y' = 12 x + 22 y + 32`; the 2x2 part is `WWFixed`, the translation
  `DWFixed`;
- the asm multiplied only the elements that are not 0 or 1; the C code
  multiplies them all with the same truncating products, which gives
  the same results;
- `SetTMatrixFlags`: `x.0001` and `x.ffff` become whole numbers first;
- translation, scale and rotation go before the matrix
  (`GS_TMatrix = op * GS_TMatrix`), as does `GrApplyTransform`; all but
  the translation drop the font;
- `GrSaveTransform` keeps a stack of chunks in the GState (`next`,
  matrix, default chunk and its matrix); `GrInitDefaultTransform` and
  `GrSetDefaultTransform` use `GS_defTMatrix`;
- with a window the device matrix is `W_curTMatrix`: `GS_TMatrix *
  W_TMatrix`, moved by the window's left and top (`GrComposeMatrix`).
  A change of the GState's matrix clears `WGF_XFORM_VALID` and
  `WGRF_PATH_VALID` when the window holds the GState;
- the inverse (`CalcInverse`) is `1/11`, `1/22` or, rotated,
  `1 / det` in 32.32, its low word dropped as in the asm;
- `GrTransform`, `GrUntransform` and `GrGetCurPos` round to words and
  return `0x8000, 0x8000` on overflow;
- the pen position `GS_penPos` is kept in page coordinates; a relative
  move goes through the 2x2 part only.

ctest `kernel.transform` checks the math (products, quotients, square
roots, sine, cosine, tangent, arc sine, `DWFixed`, polar to
cartesian against values worked out from the asm), every transformation
and its flags, there and back in words, `WWFixed`, `DWFixed` and
dwords, the pen, saved and default matrices, and a window's matrix and
position.

## 13l. Windows (`Library/Kernel/Win`, P6)

The window system in C lies beside the asm: `winCreDest.c`,
`winWindows.c`, `winIndividual.c`, `winState.c`, `winTrans.c`,
`winUtils.c`, with `winInt.h` for the kernel.

**Windows and their regions.**
- A window is an LMem block of type `LMEM_TYPE_WINDOW` that starts
  with `Window` (`CInclude/Internal/window.h`).
- Its regions are chunks of the block, in screen coordinates, without
  bounds words.
- The asm's `WHOLE_REG` is not used. Where the asm made the invalid
  region WHOLE, it is the visible region here.

**The tree.**
- The first child is in front.
- A window goes behind every sibling with a smaller layer priority
  value. Within its layer (`W_layerID`) it goes behind those with a
  smaller window priority.
- On equal values it goes in front, or behind with
  `WPF_PLACE_BEHIND` (`WPF_PLACE_LAYER_BEHIND` for a new layer).

**Validation.**
- `W_univReg` is `W_winReg` in the parent's universe, without the
  siblings in front of it.
- `W_visReg` is the universe without the children's regions.
- The asm recalculated only the windows within the change bounds. The
  C code recalculates the whole tree of the changed window, which gives
  the same regions.
- What becomes visible is added to `W_invalReg`. It is washed out with
  the background through the driver's `DR_VID_RECT` (not for
  `WCF_TRANSPARENT`) and exposed with `MSG_META_EXPOSED` (69).
- There is one exposure at a time (`WRF_EXPOSE_PENDING`), none while
  the window is suspended, and none for `WCF_PLAIN`.
- Moving or resizing exposes the whole branch, as in the asm (no
  blit).

**Updates and the drawing mask.**
- `GrBeginUpdate` makes the invalid region the update region.
- `GrEndUpdate` and `WinAckUpdate` end the update and send
  `MSG_META_WIN_UPDATE_COMPLETE` (71) to the input object.
- The mask for a GState (`WinValWinStruct`) is the visible region
  without the invalid one, and for the update GState also within the
  update region. The GState's clip paths are ANDed into it (§13q).
- A `WCF_MASKED` window is how the specific UI darkens a disabled
  window. The video driver (`VidSetupDraw`) draws such a window through
  a 50% checker (`SDM_50 | SDM_INVERSE`), aligned by the parity of
  `W_ditherX ^ W_ditherY`. With `WCF_DRAW_MASK` set, it uses the other
  half. Washing the window out (`WashOutInval`) fills the background on
  one half and black on the other half, even when the window is
  transparent. ctest `kernel.draw` checks both. Bitmaps (not filled
  ones) are not yet drawn through the checker.

**Save under areas** (`winCreDest.c`, `winWindows.c`, `winIndividual.c`, driver side §7.5). A window
opened with `WPF_SAVE_UNDER` has the screen under it saved and gets
the area's bit in `W_saveUnder`. On close, the pixels go back within
what of the window was visible.

The asm left the regions of the windows below alone while the area was
up, and cut the area out of a window only when drawing to that window
hit it (`WinMaskOutSaveUnder`). The C code calculates the regions as
always and uses the bits only for the exposure:
- Opening marks the windows the area overlaps (`W_savedUnderMask` and
  `W_savedUnderFlags`), but not the window's own branch.
- The mask bit of a marked window is cleared when drawing to it touches
  the area (the driver's collision check) or when an invalidation does
  (`WinAddToInvalReg`).
- When the area closes, validation does not wash out or expose the
  restored part of windows whose mask bit is still set (`WinCalcVisReg`;
  the asm's state "mask 1, flags 1"). It exposes the others as usual.
  Then the bits are cleared.

An area is given up (`DR_VID_NUKE_UNDER`, bits cleared; the regions are
already right, so nothing is exposed) in the cases where the asm gives
it up:
- a window opens over it, unless the area belongs to one of the siblings
  below the new window;
- the driver needs the area's bit for a new area;
- a window moves, is resized, changes priority or closes, and the area
  overlaps that window's parent's bounds;
- the area's own window moves, is resized or changes priority.

ctest `kernel.draw` checks five cases: restored without washing, washed
after drawing under the area, not washed after drawing beside it,
washed after invalidating under it, and given up when a window closes.
It also checks a ninth area taking the oldest's bit.

**The window under the pointer** (`Win/winNotification.c`, after
`winNotification.asm`). The input manager reports each move
(`WinMovePtr`: the save under areas under the pointer, the root window,
the position). As long as the pointer stays in the rectangle of the
visible region it was last found in, nothing happens. Otherwise the
change object gets `MSG_META_WIN_CHANGE`. The change object is the UI's
flow object (`WinGrabChange`, `WinReleaseChange`).

It answers with `WinChangeAck`, which walks the tree from the window
the pointer was in to where it is now:
- each window whose universe the pointer enters or leaves gets
  `MSG_META_RAW_UNIV_ENTER` or `MSG_META_RAW_UNIV_LEAVE`
  (`WPF_PTR_IN_UNIV`);
- `MSG_META_IMPLIED_WIN_CHANGE` names the window the pointer ends in
  (the implied window) and its input object. It comes before the first
  enter, after the leaves, and once per answer even where nothing
  changed;
- the `PIL_GADGET` and `PIL_WINDOW` images follow the implied window, or
  the active window of its geode (`WinGeodeSetActiveWin`). `PIL_GEODE`
  follows its geode. With an active geode (`WinSysSetActiveGeode`),
  only that geode's windows count. `WinSetPtrImage` and
  `WinGeodeSetPtrImage` set the images.

All these messages go to the change object, in order, after the tree
lock is released. They take `WinPtrEventParams` (input object, window).
goc's prototype of `MSG_META_IMPLIED_WIN_CHANGE` has the same layout.
`MSG_META_WIN_CHANGE` takes `WinChangeParams` (position and root window,
to pass to `WinChangeAck`). Both are in `win.h`.

The next move sends `MSG_META_WIN_CHANGE` again after any of these:
- a change of a visible region (`WinCalcVisReg`, as `WinPerformVis`
  and `WinPerformObscure` did);
- a closed window;
- the pointer moving into another save under area.

While a change is outstanding, a button or key sends another one.

DOS16 builds without `WIN_ENTER_LEAVE_CONTROL`, so there is no
`WinMouseGrab`, no branch exclusion, and no filtered
`MSG_META_UNIV_ENTER`/`MSG_META_VIS_ENTER`. It also builds without
`WIN_VIS_ENTER_LEAVE` (`MSG_META_RAW_VIS_*`). So does the C kernel.

Differences from the asm:
- the messages wait in arrays instead of two event queues;
- without a change object nothing is counted as outstanding. The asm
  counted a change sent to nobody and then never tested the pointer
  again;
- before the input manager has reported a position, a change of a
  window sends nothing. The asm sent changes for tree 0, and each
  answer sent the next one;
- a window is freed when it closes unless a GState still holds it. So
  closing sends `MSG_META_RAW_UNIV_LEAVE` to the windows of its branch
  that the pointer was in, and the next walk starts at its parent. When
  a window is freed, the pointer's variables and its geode's active
  window forget it. The asm kept the window until the walk had left it.

**The window variables of a geode** (`Win/winGeode.c`, after
`winGeode.asm`) are a `GeodeWinVars` in the geode's private data (§7.1),
allocated the first time they are needed:
- the input object (`WinGeodeSet/GetInputObj`);
- the parent object, its field (`WinGeodeSet/GetParentObj`);
- the `PIL_GEODE` image;
- `GeodeWinFlags` (`WinGeodeSet/GetFlags`);
- the active window.

ctest `kernel.win` checks:
- the change and its answer;
- the enters, leaves and implied changes into a window, into its child
  and out onto the root;
- no message within the rectangle;
- another change for a key while one is outstanding, and for another
  save under area;
- the pointer images following the window;
- closing under the pointer;
- `ImSetPtrWin` through the driver;
- `WinGrabChange` and `WinReleaseChange`.

ctest `kernel.geode` checks the window variables of a geode. ctest
`kernel.obj` checks the new message numbers against goc.

**Locking.** The asm took the tree semaphore and P-locked each window.
The C code has one recursive tree lock for all of it (`WinTreeP`,
`WinTreeV`).

**Closing.** Before a window is freed, `WinClose` flushes the input
object's and the exposure object's queues (`WinFlushQueue`, §13
freeing). Each flush holds a reference until
`MSG_META_WIN_DEC_REF_COUNT` comes back to the object at its end. That
message is a MetaClass message, so it reaches `WinDecRefCount`. A window
without either object flushes the queue of its owning process, or else
the system input object's. So an event queued with the handle finds the
window closed (`WRF_CLOSED`, nothing visible), not freed. `WinSetInfo`
flushes the old object's queues when `WIT_INPUT_OBJ` or
`WIT_EXPOSURE_OBJ` changes.

**`WinForEach`** (Port32 C, `win.h`):
`Boolean callback(WindowHandle *win, void *data)` is called with the
tree locked. It returns TRUE to stop, or sets `*win` to the next window
(0 ends). In the asm the window was in `di`, the data in `ax`, `cx`,
`dx`, `bp`, and carry stopped.

**`WinRealizePalette`** passes the window's palette, or the default
one, to its driver (`DR_VID_SET_PALETTE`, all 256 entries). On a bitmap
the memory driver finds the bitmap itself.

ctest `kernel.win` checks the flush of a closing window's queues
(answered as MetaClass would), `WinForEach` with a stop, and
`WinRealizePalette` with the default palette and the window's own.

**`WinSetInfo` in Port32** takes 64 bits (`optr`):
- an optr for `WIT_INPUT_OBJ` and `WIT_EXPOSURE_OBJ`;
- for `WIT_PRIVATE_DATA`, a pointer to the `WinPrivateData`, as an
  integer;
- for `WIT_STRATEGY`, the routine, as an integer;
- for `WIT_COLOR`, `red | flags << 8 | green << 16 | blue << 24`.

`WinGetInfo` writes the C stub's layout with Port32's sizes (see
`winState.c`).

**Tests.** ctest `kernel.win` runs on a fake driver. It checks:
- opening, washing and exposure;
- updates, the mask, suspending and `WinInvalReg`;
- overlapping windows and priority;
- moving and resizing, child windows, closing;
- information and transformations;
- `WinLocatePointC`.

## 13m. Drawing (`Graphics/graphicsOutput.c`, `graphicsLine.c`, P6)

Every drawing routine starts like `EnterGraphics` (`GrEnterGraphics`,
`graphicsUtils.c`):
- the GState is locked;
- if it has a window, the tree lock is taken and the window locked;
- `WinValWinStruct` runs when the window was last used by another
  GState or its mask or matrix is not valid.

`GrExitGraphics` undoes this. The pen moves as in the asm, also when
nothing is drawn. Nothing is drawn (`TrivialReject`) without a window,
with a null mask, or with a matrix that maps everything to a line.

Coordinates go through `W_curTMatrix` (GState and window matrices plus
the window's position) and are rounded to words; on overflow nothing is
drawn. The driver is called with `DR_dsSi` the GState, `DR_si` the
offset of `GS_areaAttr` or `GS_lineAttr`, `DR_esDi` the window.

**Rectangles** (`GrFillRect`, `GrFillRectTo`, `GrDrawPoint`,
`GrDrawPointAtCP`):
- the 2.0 imaging conventions: the right and bottom pixels are not
  filled, unless they equal the left and top;
- `DR_VID_RECT`, clipped to `W_maskRect`;
- rotated, the four corners as `DR_VID_POLYGON`.

**Frames and lines** (`GrDrawRect`, `GrDrawRectTo`, `GrDrawLine`,
`GrDrawLineTo`, `GrDrawRelLineTo`, `GrDrawHLine`, `GrDrawHLineTo`,
`GrDrawVLine`, `GrDrawVLineTo`):
- a frame is four lines with square ends;
- `LE_BUTTCAP` leaves the last pixel out (`AdjustLineEnds`);
- horizontal and vertical lines go as `DR_VID_RECT`, others as
  `DR_VID_LINE`;
- lines are rejected on the mask's bounds.

**Polygons** (`graphicsPolygon.c`: `GrFillPolygon`,
`GrTestPointInPolygon`) are scan converted into a region in device
coordinates, as the asm did, and drawn with `DR_VID_REGION`. The polygon
covers its outline's pixels (as a polyline would draw them) and what is
inside by the even-odd or the winding rule. The asm's edge table,
active edge list and Bresenham steps are kept. The tables and the region
are in the C heap rather than a 64K block, and the region grows as it is
written. `GrTestPointInPolygon` transforms the point by the window's
matrix only, as the asm did.

**Polylines** (`graphicsPolyline.c`: `GrDrawPolyline`, `GrDrawPolygon`,
`GrBrushPolyline`) use the separator format of `DR_VID_POLYLINE`.
- A point past `MAX_COORD` draws nothing.
- The line width is scaled by the window's matrix (`ScaleScalar`).
- `GrBrushPolyline` takes the brush width as its fourth argument, as the
  C stub read it.

**Fat lines** (`graphicsFatLine.c`): each segment of a polyline wider
than a pixel is a six-point polygon.
- Ends: butt, square or round.
- Joins: beveled, mitered (beveled under the miter limit) or round.
- The arithmetic is the asm's WWFixed arithmetic.
- A round end or join is a filled circle (`GrFillEllipseDev`).

**Dashes** (`graphicsLineStyles.c`):
- A single thin line goes to the driver as `DR_VID_DASH_LINE`, with
  lengths scaled along its major axis.
- A polyline is cut into dashes along its Bresenham pixels. Each dash
  is a polyline of its own and goes round corners.
- Unlike the asm, the dashes of every polyline of the format are kept,
  and a skip distance past the pattern length is taken modulo that
  length.

**Ellipses** (`graphicsEllipse.c`, `graphicsArcLow.c`,
`graphicsCalcEllipse.c`, `graphicsCalcConic.c`):
- `CalcEllipse` transforms the bounding box and doubles the
  coordinates, so a center between pixels is a whole number.
- The ellipse is its center and two conjugate radii (with rotation, to
  the midpoints of the transformed box's sides). From them come the
  coefficients of `Ax^2 + Bxy + Cy^2 + Dx + Ey + F = 0`, with the origin
  on the curve.
- `CalcConic` steps along it octant by octant with the midpoint
  algorithm, in 64 bits. The halves and quarters the asm carried in `cl`
  and `ch` are carried the same way, so the pixels are the same.
- The points form one polyline in the separator format. Rows outside
  the mask (widened by the line width) are left out.
- An outline is that polyline drawn closed in the line attributes. A
  filled ellipse goes to the driver as a convex `DR_VID_POLYGON`.
- An ellipse at most two pixels thick is its four extreme points.

**Arcs** (`graphicsArc.c`, `graphicsArcLow.c`):
- A bounded arc runs counterclockwise from the point of the ellipse at
  the start angle to the one at the end angle (degrees from 3 o'clock).
  Its ends are swapped when the matrix mirrors (`TestFlip`).
- `CalcConic` steps round the ellipse twice and keeps the part between
  the ends.
- A chord closes from the end to the start, a pie through the center.
  An outline is drawn as a polyline. A filled arc is a polygon filled by
  the odd-even rule.
- A 3-point arc has its center where the perpendicular bisectors of
  points 1-2 and 2-3 meet. Points 1 and 3 are swapped so that the arc
  runs counterclockwise through point 2.
- Three points on a line draw a line from point 1 to point 3. The asm
  drew it untransformed; it is transformed here.
- The pen ends at the end of an open bounded arc and at the start of a
  closed one. For a 3-point arc it ends at point 1 if open and at point 3
  if closed. The "to" forms start at the pen and leave it at point 3.

**Rounded rectangles** (`graphicsRoundedRect.c`):
- Four quarter arcs (`CET_BOUNDED_ARC_RR`) joined into one closed
  polyline.
- The radius is at most half the width and half the height.
- It is filled as a convex polygon.

**Regions and the window** (`graphicsRegion.c`, `graphicsWin.c`):
- `GrDrawRegion` passes the region, with its bounds, to the driver as
  `DR_VID_REGION` at the pen. The four parameters of the call are
  `PARAM_0` to `PARAM_3` (`DR_bpPtr`).
- `GrInvalRect` invalidates in window coordinates. When rotated, it
  invalidates the region of the four corners.
- The window's and the mask's bounds go back to document coordinates:
  - without scaling or rotation, as the device rectangle less the
    translation (the asm's rounding is kept);
  - otherwise, as the box round the four corners untransformed.
- Without a window:
  - the bounds are the whole coordinate space;
  - `GrTestRectInMask` gives `TRRT_OUT`.

**Bitmaps** (`graphicsRaster.c`):
- A bitmap goes to the driver as `DR_VID_PUTBITS` at its device
  position, unchanged, when it can: uncompacted, with no scaling or
  rotation, at 72 dpi, and in a format the device takes.
- A complex bitmap comes in slices. The C callback returns the next
  slice; NULL means there is no more.
- A PackBits bitmap is unpacked slice by slice, the scan lines going
  on down until the mask's bottom.
- `GrFillBitmap` draws the 1s in the area color (`PBF_FILL_MASK`).
- A palette goes as RGB to a 24-bit device; other devices get their
  own indices for its colors.
- Scaled (by the matrix, or a complex bitmap not at 72 dpi), the
  scan lines and pixels are picked from the source in steps of the
  inverse factor, as `InitBitmapScale`/`ScaleSlice` do. The scaled
  size takes the fraction of the device position into account.
- A negative factor mirrors: to the left of the position in x, and
  upwards from it in y. The asm hands the driver a negative height for
  the latter; the C kernel flips the lines itself, so drivers only see
  positive heights.
- Rotated, the bitmap is scaled to the length of its rotated top edge
  and to the number of steps down its left edge. Each scan line goes
  along a line parallel to the top edge (`DR_VID_PUTLINE`), and the
  lines step down the left edge. Where the left edge also steps
  sideways, the line is put once more first, so that no holes remain.
  This also happens after the last line, as in the asm.
  - The asm's `BumpCoords` compared the step with the old position
    (`cmp di, ax`) instead of testing it. The C kernel tests the
    step.
- `DR_VID_PUTLINE` starts the scan line at the left end of a mostly
  horizontal line, and at the top end of a mostly vertical one, as
  the asm drivers do (`PutLineSetup`). The kernel mirrors the line
  when it needs it the other way round. The C driver had started at
  point 1; it is fixed.
- Huge bitmaps (`GrDrawHugeBitmap`, `GrFillHugeBitmap`, the `AtCP`
  forms; `graphicsBitmapHuge.asm`): the bitmap is the `CBitmap` after
  the `HugeArrayDirectory` (`EB_bm` of `EditableBitmap`), one scan line
  per element; drawn like a complex bitmap with each block of the huge
  array a slice (the directory stays locked, the data blocks are
  locked in turn), so scaling, rotation and PackBits work as for the
  others.
- Bitmaps to draw into (`graphicsBitmapCreate.c`): `GrCreateBitmap`,
  `GrCreateBitmapRaw`, `GrEditBitmap`, `GrDestroyBitmap`,
  `GrSet`/`GetBitmapMode`, `GrClearBitmap`, `GrGetPoint`,
  `GrSet`/`GetBitmapRes`, `GrGetBitmapSize`, `GrGetHugeBitmapSize`;
  `GrGetPalette` (`graphicsColor.c`). The bitmap is a huge array whose
  directory block is an `EditableBitmap` (`CInclude/Internal/videoDr.h`)
  with the DOS16 layout after the `HugeArrayDirectory`: the `CBitmap`,
  `EB_flags`, `EB_color` (a word: no color transfer yet), `EB_device`
  (the DOS16 `VideoDriverInfo`, 32 bytes, `CB_devInfo` 24), the
  scratch buffer the asm reserved, then the palette of a `BMT_PALETTE`
  bitmap. The window is a root window on the memory video driver (see
  §7.5). The kernel does not lock the directory block into
  `W_bmSegment` around drawing as `EnterGraphics` did; the driver
  locks it. `GrGetBitmap` returns what `DR_VID_GETBITS` gives, 24
  bits on the C drivers (DOS16: the device's format).
  `GrCompactBitmap`/`GrUncompactBitmap` pack and unpack each scan line
  (PackBits, runs of three and more repeated, at most 128); where a run
  meets those limits the bytes may differ from the asm's.
- Bitmaps of more colors than the device (`InitFormatConversion`,
  `ChangeBitmapFormat`) are converted scan line by scan line on their
  way to the driver, so slices, scaling, rotation, PackBits and huge
  bitmaps all get it. To monochrome: the luminance (`CalcLuminance`,
  bit for bit) picks one of 17 grey system draw masks, whose bit at x
  and at the line's number from the first converted line makes the
  pixel white; `MM_SET`, `MM_CLEAR` and `MM_INVERT` take black. To 4 or
  8 bits: the nearest of the first 16 or 256 entries of the window's
  palette. The mask is kept. The asm kept the line number across a
  draw too; it converted slices, the C code converts what goes to the
  driver, so the dither rows of scaled bitmaps follow the drawn lines.
- `GrDrawImage` and `GrDrawHugeImage` (graphicsImage.asm) draw a bitmap
  in the device's pixels: only the position is transformed, each pixel
  is 1, 2, 4, 8 or 16 device pixels square. At size 1 it is the bitmap
  unscaled. Larger, each run of one color is a rectangle in the area
  attributes (dithered), `IF_BORDER` gives the last row and column of
  each pixel to a grid in the line attributes, and masked pixels are
  left out unless `IF_IGNORE_MASK`. A 24-bit pixel is R, G, B together;
  the asm read the three a width apart.
- LZG compacted bitmaps (`BMC_LZG`): the data of a slice is LZG streams
  one after another, unpacked like PackBits. LZG itself
  (`Library/Kernel/Heap/heapCompress.c`) writes the asm's format and,
  except at the very end of the data (where the asm compared bytes past
  it), the same bytes. The compress stack is just the block of the hash
  tables. Compressed VM blocks (`COMPRESSED_VM`) and compressed XIP
  resources were off in the DOS16 kernels and are not supported.

**GrBitBlt** (`graphicsRaster.c`, `GrBltCommon` for `WinScroll` too):
- Only what is visible and valid at the source is copied, with
  `DR_VID_MOVBITS` within that region (it is the mask meanwhile).
- The rest of the destination becomes invalid.
- The source left behind becomes invalid with `BLTM_MOVE` and is
  washed out with `BLTM_CLEAR`.
- Under a scaled matrix, the size is scaled by `TM_11`/`TM_22`.

**WinScroll** (`winWindows.c`):
- The move is rounded to whole device pixels and applied to
  `W_TMatrix` as a translation.
- What is on the screen moves along with it through `GrBltCommon`
  (`BLTM_MOVE`), so what comes into view becomes invalid.
- The region of an update in progress moves too.
- The translation applied is returned in document units. With no move
  at all (less than half a pixel), the asm returned the move in device
  units, and so does the C port.

**Not yet:**
- graphics strings and paths (drawing to them does nothing);
- area patterns (the asm filled them through a path);
- splines; text is §13n.

**Tests.** ctest `kernel.draw` runs on the host video driver and reads
the pixels back. It checks:
- the windows' backgrounds;
- rectangles with the imaging conventions, clipping to the window and to
  windows in front;
- translated, scaled and rotated GStates;
- frames, butt and square line ends, 45 degree lines, lines from the
  pen, points;
- filled polygons by both rules, `GrTestPointInPolygon`, polylines,
  polygon outlines, a brushed polyline;
- fat lines with butt and square ends and mitered joins;
- dashes on a line and along a polyline;
- filled and outlined ellipses, a rotated one, a fat outline and round
  line ends;
- arcs (pie, chord, open, 3-point, from the pen, through a mirroring
  matrix) and rounded rectangles;
- regions, with a parameter; window and mask bounds,
  `GrTestRectInMask`, `GrInvalRect` (rotated too), `GrInvalRectDWord`;
- bitmaps: monochrome drawn and filled, 24 bits, PackBits, a complex
  one with a palette in two slices; scaled twice, half, mirrored in x
  and y, at 144 dpi; rotated by 90 degrees, and by 45 degrees without
  holes;
- `GrBitBlt`: copy, move, clear, and from a source partly hidden;
- `WinScroll`: the screen and the document move, and the rest is
  washed out;
- drawing during an update;
- exposure after moving and closing windows;
- text (§13n).

## 13n. Fonts and text (`Graphics/graphicsInit.c`, `graphicsChars.c`, `graphicsFont.c`, `graphicsTextMetrics.c`, `graphicsText.c`, P6)

`CInclude/Internal/fontDr.h` has the font structures of `fontDr.def`
and `graphicsConstant.def` in the host layout.

**Font files** stay the DOS16 files (`*.fnt` in `SP_FONT`). At the boot
(`GrInitFonts`, after the standard paths) the kernel reads each header:
`FontFileInfo` (`"BSWF"`, major version up to 1, the header size), then
the `FontInfo` from `FI_fontID` on, packed (33 bytes), and its tables
(`PointSizeEntry` 10 bytes, `OutlineDataEntry` 26 bytes) at offsets
that count the 2-byte `FI_fileHandle`. Each becomes a `FontInfo` chunk
in the host layout with its offsets recomputed; old outline weights
are adjusted (`AdjustFontWeight`). The font info block is an LMem block
with the four chunks of the asm at their fixed handles; the
modification data of the asm (for its font cache file) is not kept,
and that chunk is the list of open font files (`[system]
maxfontfiles`).

**A bitmap face** in the file is a DOS16 `FontBuf` image: 71 bytes of
header, `CharTableEntry` of 8 bytes, the kerning tables and the
characters, all at offsets from its start. Loading converts the header
and the table to the host layout and moves every offset by the
difference (`GrConvertBitmapFont`); the `CharData` stays as it is.

**The default font** is `[system] fontid` (a name, without case) at
`fontsize`, the nearest size there is; else Berkeley 10, else the first
font with bitmaps. It is loaded at the boot into a block that stays and
is in use from the start. Without font files the kernel runs without
fonts, and text draws nothing; DOS16 stopped there.

**The font of a GState** (`FindFont`): a font in use with the same
attributes (and the same matrix, if it is complex); else the font if it
has the bitmap of the size and style (plain matrix, normal weight and
width, no super- or subscript) or outlines; else the nearest
(`LibFindBestFace`: the nearest bitmap size, else the outlines, else
the default font, `FBF_MAPPED_FONT`). A new font in use is a discarded
block, filled when first locked: from the file for a bitmap, by the
font driver (`DR_FONT_GEN_WIDTHS`) for outlines. The GState keeps the
block and the entry; the entry counts the GStates, `GrInvalidateFont`
lets go. Locking sets the GState's font values (`UpdateFontOpts`).

**Widths** (`GrTextWidth`, `GrCharWidth`): the character widths, the
default character for one not there, the space padding, an optional
hyphen at the end only, and with kerning the track value and the pair
value, added to a width only while it stays positive. `GrFontMetrics`
has the table of the asm.

**Drawing** (`GrDrawText`, `GrDrawChar` and their `AtCP` forms): the
position is the top of the font's box, or the baseline, accent or
bottom (`TM_DRAW_*`). It goes through the window's matrix to
`DR_VID_PUTSTRING`. The kernel draws the underline and the
strike-through as a bar from the start to the end of the text. The pen
ends after the text.

**Text fields** (`GrDrawTextField`, the text object's lines). Under
`GEOS_PORT32` the `GDF_vars` of `text.def` are C (`graphics.h`):
`GDF_saved` stays as it was (number of characters, position, baseline,
limit, `HyphenFlags`). The style callback is a C function:

```c
word GDFStyleCallback(GDF_vars *vars, TextAttr *attr, word offset,
                      Boolean first, const char **text);
```

It fills the attributes of the run at `offset`, sets `*text` and
returns the run's length (asm: `bx:di` buffer, `si` offset, `cx` = 0 on
the first call; it returned `cx` and `ds:si`). The kernel sets the
gstate's space padding in the attributes and applies them without
recording them (`SetTextAttrInt`). Each run is drawn at the position,
`GDFS_drawPos.x` moves on after it, and the pen ends after the field.
`GDFS_limit` ends the underline and the strike-through (0xffff: no
limit). `HF_AUTO_HYPHEN` draws a hyphen after the field. A run of no
characters ends the field (the asm looped).

**Port32 differences:** names compare as bytes (`FEF_DOWNCASE`,
`FEF_ALPHABETIZE` on ASCII), not with the localization's collation. No
greyscale text, no deleting of fonts, no DBCS.

`GrCharMetrics` asks the font driver (`DR_FONT_CHAR_METRICS`): the
rounded values as integers, the others as WBFixed in the high 24 bits
(as `GrFontMetrics`); 0 if the driver fails.

**Text bounds** (`GrGetTextBounds`, `graphicsTextObscure.c`): the text
is laid out as for its width from the baseline, and each character's
box comes from the font driver (`DR_FONT_CHAR_METRICS`). A bitmap or
printer font has no metrics; its bounds are the font's height by the
text's width. The bounds are rounded away from the text. TRUE (the C
stub's error) without a font driver. `GrGetCharInfo` gives a
character's `CharTableFlags`, and `CI_NO_DATA` for one outside the
font's range.

**Right to left** (`GrSetTextDirection`, `SIMPLE_RTL_SUPPORT` as the
DOS16 kernel is built; `GS_textDirection`, `GR_SET_TEXT_DIRECTION`
(0x8f) in graphics strings): the characters are drawn from the last to
the first, so that the text ends at the position, and the pen moves
left by the text's width. The bars are not limited. The asm left the
pen at the position when the transformation was simple, so the next
text drew over this one; the C kernel moves it left in both cases.

**Other routines:** `GrGetInfo` (the private data, the window, and the
pen position, which the asm's table lacked), `GrGetGStringHandle`,
`GrSetVMFile` (the VM file of a bitmap window or a VM graphics string,
after `VMSaveAs`), and `GrGetExclusive`/`GrGrabExclusive`/
`GrReleaseExclusive` on the video driver's exclusive (§7.5; 0 is the
default video driver). The release gives the device bounds of what was
not drawn, or all 0xffff.

**Not yet:** the bars of rotated text, right to left text in paths,
hatch patterns in a text field.

**Tests.** ctest `kernel.draw` boots with `FontData/Berkeley.fnt` in
`USERDATA/FONT`. It checks:
- `GrEnumFonts`, `GrCheckFontAvailID`/`Name`, `GrGetFontName`,
  `GrFindNearestPointsize`, `GrGetDefFontID`;
- `GrFontMetrics`, `GrCharWidth`, `GrTextWidth` with space padding;
- the sizes of the file and the nearest one;
- the pixels of drawn text, the pen after it, text at the pen,
  underlined text, text at its baseline;
- a text field of two runs: the callback calls, the pixels, the
  position and pen after it, the limit of the underline, the auto
  hyphen.

## 13o. Font drivers (`Graphics/graphicsFontDriver.c`, `Driver/Font/TrueType`, P6)

**Loading.** At the boot, after the font files, the kernel loads the
drivers named in `[system] font` (a list; `truetype.geo` without the
key) from `SP_FONT_DRIVERS` (`SYSTEM/FONT`) with `FONT_PROTO` 3.0. Each
one that loads (`GrInitFontDriver`) goes into the `FONT_DRIVERS` chunk
(`DriversAvailEntry`: maker, geode, strategy) and gets
`DR_FONT_INIT_FONTS` to add its fonts to the font info block. Then the
default font is chosen, so it may be an outline font.

**Calls.** The kernel calls a driver by its maker (`GrCallFontDriverID`)
while it holds the font info block locked, as the asm did with ds. The
registers, as `DriverRegs`:

| Function | In | Out |
|---|---|---|
| `DR_FONT_INIT_FONTS` | `DR_bx` the font info block | |
| `DR_FONT_GEN_WIDTHS` | `DR_bx` the `FontBuf` block (discarded), `DR_esDi` the `GState`, `DR_bpPtr` the matrix (`TMatrix`), `DR_dsSi` the window's `W_TMatrix` or NULL | `DR_bx`, the block locked |
| `DR_FONT_GEN_CHAR` | `DR_dx` the character, `DR_esDi` the locked `FontBuf`, `DR_bpPtr` the `GState` | `DR_esDi`, the block may have moved |
| `DR_FONT_CHAR_METRICS` | `DR_dx` the character, `DR_cx` `GCM_info`, `DR_esDi` the `GState` | `DR_dx.DR_ax` |
| `DR_FONT_GEN_PATH` | `DR_bx` the GState handle, `DR_cx` `FontGenPathFlags`, `DR_dx` the character | |

The kernel unlocks the block of `DR_FONT_GEN_WIDTHS` itself. A
character that is `CHAR_NOT_BUILT` is built by the video driver
(`VidBuildChar` in `vidcomChars.c`): `DR_FONT_GEN_CHAR` through
`GrCallFontDriverID`, and the new address of the font goes back in
`VPS_font`, which the kernel takes over after `DR_VID_PUTSTRING`.

`FontDrFindOutlineData` returns the `OutlineEntry` (header, first or
second part) of the richest style that is a subset of the one asked
for, and the styles still to do. `FontDrGetMaxBufSize` and
`FontDrCharDataSize` are those of the asm.

**The TrueType driver** (`truetype.geo`): the FreeType 1 engine and the
GEOS adapter were C already and are unchanged in their logic.
`Main/mainManager.c` (beside `mainManager.asm`) has `DriverTable`, the
strategy, the bitmap and variable blocks, and the wrappers of
`truetype*.asm`. Port32 changes:
- `TT_Long` and the other FreeType "long" types are 32 bits
  (`TT_LONG_` in `freetype.h`, `tttypes.h`), and `LONG64` is not used:
  the engine was written for a 32-bit `long`.
- The render pool is of 32-bit `Storage`; a profile takes whole
  pointers of it and starts on a pointer boundary (`AlignProfile` in
  `ttraster.c`). The engine counted the profile in `sizeof(long)`,
  which overlapped the profiles where `long` is 64 bits.
- The driver is compiled with `-funsigned-char`, as HighC and ARM have
  it: the adapter counts the GEOS characters 128-255 in `char`.
- `TT_Alloc`/`TT_Free` are the C ones of `ttmemory.c` (a locked block
  each), not `ttmemory_asm.asm`; `TrueType_GrMulWWFixed` is the middle
  32 bits of the 64-bit product, as `ansic_runtime.asm`.
- The adapter takes the kernel's structures (`Internal/fontDr.h`); its
  `FontMatrix` is the `TMatrix` (checked at compile time).
- Without `PRIVDATA` there is no `TTF Cache` file; the cache functions
  then do nothing (they took a null handle before).
- `GeodeGetCodeProcessHandle` is a macro in a geode (`geode.h`): entry
  0 of its own resource handles.

**Kernel routines the driver needs** came along: the EC handle checks
(`Heap/heapErrorCheck.c`: by the handle's type; `ECCheckBounds` and
`ECCheckStack` do nothing, the host guards memory and stacks),
`CFatalError` (fatal `C_FATAL_ERROR`, the code logged) and
`CWarningNotice` (logged), Bezier curves (`graphicsSpline.c`:
`GrDrawCurve`, `GrDrawCurveTo`, `GrDrawSpline`, `GrDrawSplineTo`,
halved in the device until flat) and `GrComment` (stored in graphics
strings, §13p).

`DR_FONT_GEN_IN_REGION` fails and is not needed: the asm kernel used
it only to put text into region paths, and the C kernel fills text in
paths from the outlines (`DR_FONT_GEN_PATH`, §13q).

**Not yet:** the escape functions, greyscale text.

**Tests.** ctest `kernel.draw` puts `truetype.geo` into `SYSTEM/FONT`
and `FontData/Ttf/cooper.ttf` into `USERDATA/FONT/TTF`. It checks the
enumeration of the outline font by name, its height and the width of
"I" at 40 point, and the pixels of a drawn "I", which the driver builds
when it is drawn (on every host, arm64 and armhf in qemu too).

## 13p. Graphics strings (`Graphics/graphicsString.c`, `graphicsStringStore.c`, `graphicsStringMisc.c`, P6)

**The elements stay DOS16.** A graphics string holds the elements of
`gstring.def` byte packed and little endian, as goc writes static
graphics strings (`GS*` macros of `gstring.h`) and as documents and
metafiles hold them. The kernel builds them field by field
(`GrGSRecord`) and reads them field by field when it plays them; no
host structure is stored. The size of an element comes from the
element table (`grGSElemInfo`, after `GSElemInfoTab`): a fixed size
and, for a variable element, the offset of its count and what it counts
(bytes, words, coordinate pairs).

**A graphics string is a GState** without a window whose `GS_gstring`
is the handle of a block with the `GString` state (type, the handle
and chunk or VM block, the position, the element read). Every `Gr*`
routine that has an element stores it when `GS_gstring` is set; the
attribute and transformation routines also set the GState, and the
drawing routines move the pen as they would when drawing. Wrappers that
call another routine with an element (`GrDrawHLine`, `GrDrawCharAtCP`,
`GrDrawRelLineTo`) use internal routines, so each call stores one
element.

| Type | Kept in | Position |
|---|---|---|
| `GST_CHUNK` | a chunk of an LMem block, appended | bytes |
| `GST_STREAM` | a file; created with the metafile header (a `GR_COMMENT` "GEOS METAFILE 2.0") | the file position |
| `GST_VMEM` | a huge array of variable size, one element each | elements |
| `GST_PTR` | memory, read only | bytes |

The asm buffered stream and VM elements until a flush; here each
element is written whole when it is stored. A failed write sets
`GSF_ERROR`, and `GrEndGString` returns `GSET_DISK_FULL`.

**`GST_PTR`.** `GrLoadGString(PtrToSegment(p), GST_PTR, PtrToOffset(p))`
cannot carry a host pointer, and `geosport.h` has no segment macros.
Port32 adds `GrLoadGStringPtr(const void *gstring)` (`gstring.h`, under
`GEOS_PORT32`, a Port32 kernel export); `GrLoadGString` with `GST_PTR`
returns 0.

**Playing** (`GrDrawGString`, `GrDrawGStringAtCP`): the element at the
position is copied to the C heap, the variable part (points, text,
bitmaps) to an aligned buffer, and the `Gr*` routine of the opcode is
called. Drawing moves the transformation to the pen and makes it the
default (`GrSaveTransform`, `GrApplyTranslation`,
`GrInitDefaultTransform`) until the string is complete, faults or
reaches a new page. `GSControl` stops before an element of the asked
kind; that element stays read and is played first the next time, as
in the asm. The end of the data reads as `GR_END_GSTRING`. A complete
string goes back to its start. `GrParseGString` calls the callback for
the elements of the asked kind and plays all into the GState if one is
given. `GrCopyGString` into a graphics string copies the elements byte
for byte; into a GState it plays them. `GrGetGStringElement`,
`GrSetGStringPos` (skip, relative, beginning, end) and
`GrDeleteGStringElement` (VM only) work on the position.
`GrComment`, `GrEscape`, `GrLabel`, `GrNewPage`, `GrNullOp` and
`GrSetGStringBounds` store their elements only.

**Bitmaps** are stored whole, as `SliceToString` stores the first
slice: the header, a complex bitmap's palette and the data, packed data
as far as its scan lines go (`GrBitmapStringSize`).

**Text fields** (`StoreTextField`, `PETextField`). `GR_DRAW_TEXT_FIELD` is
followed by the 14 bytes of `GDF_saved`. Then, per run, come the count,
the 24-byte `TextAttr` (with the gstate's space padding) and the
characters, until the counts add up to the field's characters (at least
one run). Recording calls the callback once per run, then draws with it
again. Reading checks that the runs add up; a stream is read a run at a
time. Playing gives the runs to `GrDrawTextField` through a callback
(`TextFieldCB`), so the attributes stay set afterwards, as in the asm.
Bounds and paths take the runs as text with their attributes. The test
records a field into a chunk and checks its bytes, plays it, bounds it,
copies it into a file and plays it from there.

`GR_SET_PALETTE` holds three bytes for each of its entries (the C table
had counted bytes).

**Elements that point at their data** (`GR_DRAW_TEXT_PTR`/`_OPTR`,
`GR_DRAW_BITMAP_PTR`/`_OPTR`, `GR_FILL_BITMAP_PTR`/`_OPTR`). The kernel
never records them; code builds them, for example monikers made at run
time.
- In Port32 the `_OPTR` ones carry a whole optr: opcode, x, y, then the
  optr as a little-endian 64-bit value (13 bytes; DOS16 had 9 with a
  16-bit handle). Handles are not data, so no DOS16 file holds a usable
  one.
- The `_PTR` ones keep the 16-bit offset. It counts from the start of
  the graphics string, that is, the chunk, or the pointer of `GST_PTR`.
  The asm counted it from the segment, which Port32 does not have. In a
  huge array or a file it points nowhere, and the element is skipped.
- Played and bounded as the `GR_DRAW_TEXT`, `GR_DRAW_BITMAP` or
  `GR_FILL_BITMAP` element with the text (null terminated) or the bitmap
  (`PETextPtr`, `PEBitmapOptr`, ...). Copied byte for byte.
- ctest `kernel.draw` plays a `GST_PTR` string with text by offset and
  by optr and a bitmap by offset, and bounds it.

**Bitmap slices.** A complex bitmap drawn with a callback goes into the
string as its element (the first slice) and a `GSE_BITMAP_SLICE`
element for each slice after it: the size, the `CBitmap` with
`CB_data` right after it, the data, no palette (`BitmapToString`).
- Playing the element passes a callback that reads those elements in
  turn. As in the asm, `CB_devInfo` of the slice names the play.
- Copying keeps them byte for byte.
- ctest `kernel.draw` records, reads, plays and copies a bitmap of two
  slices.

**Not yet:** the truncation of a full stream.
(`GST_PATH` and the other path and clip elements: §13q.)

**Bounds** (`graphicsString.c`). `GrGetGStringBoundsDWord` and
`GrGetGStringBounds` play the string from its position until the
`GSControl` flags stop. They play into a GState without a window that
starts with the transformation, pen, line width and font of the GState
passed. Before each output element plays (`GSF_FIGURE_BOUNDS`), its
extent in page coordinates goes into the bounds:
- Most elements use the points the path walker makes of them
  (`GrElementBounds`), taken through a window on the stack whose matrix
  is the GState's. Lines are widened by half the line width. Arcs,
  ellipses, splines and rounded rectangles give their real points, as
  `GetArcCoords` did.
- Text uses the outlines of the characters. For a font without
  outlines it uses the font's box (`GrTextBox`).
- A point, `GR_SET_GSTRING_BOUNDS` and a bitmap use their rectangle.

The result goes back through the transformation at the start, with the
corners when it is rotated, and is rounded. An empty string gives
zeros, and `GrGetGStringBounds` returns FALSE when a bound does not fit
a word.  Return convention, checked against the asm: the routine
`GrGetGStringBounds` (graphicsString.asm) returns the carry set on any
overflow; its C entry (graphicsGStringC.asm, `GRGETGSTRINGBOUNDS`) turns
that into `ax = TRUE` for the carry clear (the bounds are in `*bounds`)
and `FALSE` for the carry set (`*bounds` is then not meaningful).  So
`if (!GrGetGStringBounds(...))` means overflow, as in the original
LastWords and ThumbDB; `GrGetGStringBoundsDWord` has no result.  An
earlier version of the port returned the sense of the carry (TRUE on
overflow); the ported callers (Bitmap, GrObj body, TextTrans) and the
tests were written for that and were turned round with the kernel.

Two deviations from the asm:
- The asm's `GrGetTextBounds` used character metrics; here text is
  bounded by its ink (outline fonts) or by the font box.
- Paths count through their elements as they are defined. The asm also
  asked `GrGetPathBounds` at `GR_DRAW_PATH`/`GR_FILL_PATH`.

ctest `kernel.draw` checks rectangles, wide lines, the pen, `GSC_OUTPUT`,
arcs, bitmaps, rotation, a bitmap font and Cooper Black, an empty
string, and a scaled GState.

**Tests.** ctest `kernel.draw` records into a chunk and compares the
bytes with the DOS16 elements, plays the string at a position, in parts
with `GSC_OUTPUT`, and from a goc-style byte array (`GrLoadGStringPtr`);
reads elements and moves the position; parses; copies it into a huge
array (one element each, the bytes again) and into a file (the
metafile header), and plays both.

## 13q. Paths (`Graphics/graphicsPath.c`, P6)

**Defining.** `GrBeginPath` saves the GState and points `GS_gstring` at
a graphics string of type `GST_PATH`, whose elements are kept in the C
heap. It starts with `GR_BEGIN_PATH` (the `PathCombineType`), the
transformation and the pen. The `Gr*` routines then store into it
instead of drawing. A path keeps output, transformation, pen and path
elements, not the attributes, as the asm did. `GrEndPath` stores
`GR_END_PATH` and restores the GState (so the attributes set in between
are dropped). It then combines the group with the current path, a chunk
of the GState block (`GS_currentPath`), so `GrSaveState` and
`GrRestoreState` carry it:
- `PCT_REPLACE` keeps the new group alone;
- `PCT_UNION` and `PCT_INTERSECTION` append it;
- `PCT_NULL` (at `GrBeginPath`) removes the path.

The stored elements are the DOS16 elements of §13p.

**Using.** The elements are played to polygons in device coordinates,
one group at a time. They use the GState's own transformation and pen
as the elements change them, and the GState gets both back afterwards
(`W_curTMatrix` is composed again):
- An element that is not a "to" one starts a subpath, and the "to"
  elements continue the subpath from the pen.
- `GR_CLOSE_SUB_PATH` closes the subpath, and a move ends it.
- Rectangles, polygons and ellipses are closed subpaths, and arcs as
  their `ArcCloseType` says. Curves and splines are halved as when
  drawn (`GrSplineDevPoints`).

`GrFillPath` turns each group into a region with the fill rule
(`GrPolygonRegion`). It combines the regions by union or intersection
(`GrPtrRegOp`) and draws the result with the area attributes
(`DR_VID_REGION`). `GrDrawPath` draws each subpath with the line
attributes, a closed one back to its start. `GrGetPathBounds(DWord)`
takes the device bounds of the filled path back through the inverse
matrix, and returns TRUE when there is no path. `GrTestPath` returns
TRUE when the path exists, as the C stub did. In a graphics string,
`GR_BEGIN_PATH`, `GR_END_PATH`, `GR_CLOSE_SUB_PATH`, `GR_FILL_PATH` and
`GR_DRAW_PATH` are stored and played.

**Clip paths.** The GState also keeps `GS_clipPath` and
`GS_winClipPath` as chunks in the same form, each group carrying its
fill rule in `OBP_flags` (0x80 = rule valid, bit 0 = the rule):
- `GrSetClipPath` and `GrSetWinClipPath` combine the current path into
  one of them;
- `GrSetClipRect` and `GrSetWinClipRect` combine a rectangle, which is
  recorded as a path of its own; the window rectangle is in page
  coordinates (a null transformation). The current path stays.
- `PCT_NULL` removes the clip path.

`WinValWinStruct` ANDs the mask with the regions of both
(`GrClipMask`), so the mask lies in both, as in GEOS. A change makes
the window's mask invalid for that GState. The clip paths are saved and
restored with the GState. In a graphics string the four elements are
stored and played.

**Asking.** These work on the path's region, computed through the
GState's window:
- `GrGetPathRegion` and `GrGetClipRegion` return that region (the clip
  region is both clip paths ANDed) in device coordinates, in a block
  with the bounds first. They return 0 when the region is empty or
  there is no window.
- `GrTestPointInPath` tests a document point against the region.

`GrGetPath` returns a path as a graphics string, as the asm did. Before
each `GR_BEGIN_PATH` it puts the group's transformation, as
`GR_APPLY_TRANSFORM`, and its pen. Played into a GState, the string
defines the same path again. `GrSetStrokePath` (it only stores the
element) and `GrGetPathPoints` (it returns 0) are as empty as in the
asm.

Rounded rectangles are closed subpaths (`GrRoundRectDevPoints`). 3-point
arcs are now stored in graphics strings and played (`GR_*_ARC_3POINT*`).
In paths, an open "to" arc continues the subpath at the pen.

**Text in paths.** A path stores text as the text element. When the
path is used, the kernel asks the font driver for the outline of each
character (`DR_FONT_GEN_PATH`, `GrTextOutline`), where `GrDrawText`
would have put it:
- the advance widths include kerning;
- the text mode decides top, baseline, accent or bottom.

The driver draws the outline with `GrMoveTo`, `GrDrawLineTo`,
`GrDrawCurveTo` and transformations. Its calls are recorded like a path,
between `GR_SAVE_TRANSFORM` and `GR_RESTORE_TRANSFORM`, and walked. Each
contour is a closed subpath. The pen ends after the text, as when it is
drawn. Only outline fonts give outlines (TrueType; a bitmap font gives
nothing).

**Bitmaps in paths** (`BitmapToPath`). A bitmap (or huge bitmap) drawn
or filled while a path is being defined goes into the path as the
rectangle it covers. Plain calls write `GR_DRAW_RECT`; the "at CP"
calls write `GR_DRAW_RECT_TO` from the pen. Nothing is drawn. The size
is the bitmap's size in points (`GrGetBitmapSize`), as it is drawn.
The asm's `ScaleBitmapSide` multiplied by resolution/72, where drawing
divides by it. A bitmap element that reaches a path some other way (a
graphics string played into it) is skipped. ctest `kernel.draw`.

A path defined while the GState writes a graphics string goes into the
string as well: `GrEndPath` stores the elements from `GR_BEGIN_PATH` to
`GR_END_PATH` there, so the string defines the same path when played
(`WritePathBackToGString`). The asm stored them by playing them into the
GState; the C kernel stores them as they are. ctest `kernel.draw`.

Text in a path is its outlines (`DR_FONT_GEN_PATH`); the asm's region
paths and `DR_FONT_GEN_IN_REGION` are not needed (§13o).

**Tests.** ctest `kernel.draw`:
- a path defined from lines with nothing drawn, filled, with the pen
  kept;
- a rectangle united with an ellipse, and the bounds;
- `GrTestPointInPath`, `GrGetPathRegion`, and `GrGetPath` played back
  into the GState;
- an intersection of two rectangles;
- a stroked rectangle;
- a filled rounded rectangle and a filled 3-point chord;
- a TrueType "I" in a path, filled where the drawn one is, and the pen
  after the text;
- a path filled from a graphics string;
- `PCT_NULL`;
- a clip rectangle that stays when the transformation changes, an
  intersection with a clip path, `GrSaveState`/`GrRestoreState`, a
  window clip rectangle with `GrGetClipRegion`, removal.

## 13r. Patterns (`Graphics/graphicsPattern.c`, P6)

**State.** The area and text patterns (`GS_areaPattern`,
`GS_textPattern`) are a `PatternType` with its data. A hatch or a
custom pattern is also copied into a chunk of the GState (`GCP_custom`),
so it is saved and restored with the GState:
- the six system hatches of `graphicsPatternHatch.asm` are C tables of
  `HatchPattern`;
- a custom one is the caller's `HatchPattern` or `Bitmap`, at most
  `MAX_CUSTOM_PATTERN_SIZE` bytes.

`GrGetAreaPattern` and `GrGetTextPattern` return a custom pattern in a
new block. The C binding of `GrSetCustomTextPattern` has no size, so the
size is taken from the hatch or the bitmap. The pattern elements
(`GR_SET_AREA_PATTERN`, `GR_SET_CUSTOM_AREA_PATTERN` and the text ones)
are stored in graphics strings and played. While a path is being
defined, setting a pattern does nothing, as in the asm.

**Filling.** This follows `EnterGraphicsFill` and `ExitGraphicsFill`.
A filled figure or text drawn with a pattern other than `PT_SOLID` goes
through these steps:
1. The GState is saved.
2. The figure becomes a path (`GrPatternStart`).
3. That path is intersected into the clip path, with the polygon's
   fill rule or odd-even.
4. The pattern is drawn over what is visible.
5. The GState is restored and the pen goes where the figure left it
   (`GrPatternFinish`).

`GrFillPath` with a pattern takes the current path as the clip in the
same way. Which figures get this:
- rectangles, ellipses, arcs (bounded and 3-point), polygons and
  rounded rectangles, each with its "to" form;
- `GrDrawText`, `GrDrawTextAtCP`, `GrDrawChar` and `GrDrawCharAtCP`
  for the text pattern; the text's outline comes from the font driver,
  §13q.

How each kind is drawn:
- **Hatch.** Each `HatchLine` is drawn in page coordinates: the GState's
  transformation is replaced by the line's origin and angle. It repeats
  every `HL_deltaX`, `HL_deltaY` over the window mask, taken back into
  that space. Lines are solid or dashed (square ends), one pixel wide,
  in the line's color; `CF_SAME` keeps the area color.
- **Bitmap.** It is tiled from the document origin (`GrDrawBitmap`).

**Differences:**
- Text patterns use the text attributes; the asm used the area ones.
- The asm had no system bitmaps and no user patterns. These fill solid
  here.

**Tests.** ctest `kernel.draw`:
- a horizontal system hatch in a rectangle, with the pen, path and clip
  left as they were;
- a vertical hatch in an ellipse;
- a custom dashed hatch in its own color, and `GrGetAreaPattern`;
- a tiled 8x8 bitmap;
- a path filled with the pattern;
- the pattern from a graphics string;
- a TrueType "I" in a hatch: only the hatch rows are drawn.

## 13s. Localization (`Library/Kernel/Local`, P4)

The SBCS localization code in C beside the asm: character classes
(`stringChar.c`), case (`stringCase.c`), lengths (`stringSize.c`),
dictionary order (`stringSort.c`), the DOS code pages (`dosConvert.c`),
quotes (`stringQuotes.c`), number and currency formats
(`numericFormats.c`), the measurement system and numbers and distances
as text (`numericMeasure.c`), dates and times (`dateTimeFormat.c`: the
standard formats, day of the week, time zone, comparing and normalizing;
`dateTimeFields.c`: formatting by a format string; `dateTimeParse.c`:
parsing by one, days of a month), and `LocalInit` (`localInit.c`, at the
boot after the standard paths), with the C signatures of
`CInclude/localize.h`. The tables and strings stay in the asm
(`stringCharTables.asm`, `stringCaseTables.asm`,
`stringSortTables.asm`, `cmap*.asm`, `localStrings.asm`):
`Tools/localgen` makes `localTables.c` and `localStrings.h` of
them at build time, the symbols resolved from `Include/char.def` and
`Include/Internal/lexical.def`.

The settings are the chunks of the asm's `LocalStrings` resource, a flag,
digit or character each: `localStrings.c` keeps a copy of every string
(`LS_*` of `localStrings.h`), under a lock that nests like
`MemThreadGrab`. `LocalInit` reads `[localization]` of geos.ini into
them as the asm does (the flags as booleans, separators, currency symbol
and quotes as data, the digits and `measurementSystem` as strings), and
the Set routines write them back the same way.

- Routines that set or cleared a flag return a `Boolean` (`LocalIs*`;
  `TRUE` where the default character was used for the text conversions),
  the comparisons -1, 0 or 1, as the C stubs of `localC.asm` made of the
  flags. `localize.h` declares, under `GEOS_PORT32`, the routines it had
  no C prototype for (`LocalUpcaseChar`, `LocalCmpChars`,
  `LocalIsPunctuation`, ...). The kernel exports `LocalIsUpper` and the
  others that `localize.h` maps to `isupper()` etc. under their own
  names.
- The code pages are tables of the kernel, not resources:
  `LocalSetCodePage` returns non-zero (the `DosCodePage`) for a known
  page instead of the handle of its resource, zero for an unknown one.
- `SORT_DOUBLE_S_CORRECTLY` (the German double s sorted as "ss") is
  not ported: only the MULTILANG product sets it.
- `LocalGetLanguage` is `SL_ENGLISH`, as the asm's `curLanguage`.
- `localize.h` has the `LocalDistanceFlags` of `localize.def` it
  lacked: `LDF_OMIT_UNITS_STRING`, `LDF_PASSING_DECIMAL_PLACES`,
  `LDF_DECIMAL_PLACES`.

- `LocalCustomParseDateTime` returns `0xffff` if the text parsed, else
  the offset of the mismatch, as the C stub did; `LocalParseDateTime`
  returns `TRUE` or `FALSE`, as `localize.h` declares it (the stub
  returned the same as the custom one). Fields a format lacks come back
  as `0xff` (the year `0xffff`), as `CSetDateTime` stored them.
- An unknown token in a format string puts in nothing and fails a
  parse (the asm died on it in the EC version).

**Not yet:** DBCS and the Japanese parts (Gengo, Kinsoku, Kana, Kanji,
word parts).

**Tests.** ctest `kernel.local`: the classes against ASCII, case of
letters with accents, strings converted up to a size, compares with and
without case, spaces and punctuation, and from a DOS code page, the
code pages US and multilingual both ways with the default character;
the defaults of quotes, number and currency format, the same from a
geos.ini at `LocalInit`, the Set routines and what they write;
`LocalFixedToAscii` with rounding and trimming, `LocalAsciiToFixed`,
distances to and from text in all kinds of units, full names, plural,
decimal places, clamping; days of the week and of months, every kind of
token formatted, file dates, parsing names without case, suffixes,
padded and short years, 12- and 24-hour clocks with am/pm and 24:00,
the mismatch offset, `LocalIsDateChar`/`LocalIsTimeChar`, comparing,
normalizing across a day, month, year and leap day, in place; time zone
and formats written to geos.ini and read at `LocalInit`.

### 13t. The database manager

`Library/Kernel/DBase` in C beside the asm: `dbaseGroup.c` (group
blocks, the DB map block, the "ungrouped" groups, `DBCheckDBFile`),
`dbaseStructure.c` (the item and item-block structures of a group and
their free lists), `dbaseItemBlock.c` (item blocks), `dbaseCode.c` (the
routines of `CInclude/dbase.h`), `dbaseInt.h`. `VMem/vmemHigh.c` has
`VMGetDBMap`, `VMSetDBMap`, `VMMarkUngroupAvail`, `VMFindAvailUngroup`;
`VMOpen` refuses a file whose DB blocks are not sane
(`VM_OPEN_INVALID_VM_FILE`), as the asm did.

The database is in the DOS16 format of the file:

- A group is a VM block (`DB_GROUP_ID`) with a `DBGroupHeader` and a
  heap of `DBItemInfo` (4 bytes) and `DBItemBlockInfo` (6 bytes)
  structures, each kind on its own free list. Group blocks of older
  files have a 14-byte header (without `DBGH_numItems`); their
  structures start at 14. An item is the offset of its `DBItemInfo`.
- The group and map blocks stay in memory as they are in the file
  (16-bit fields, little endian like the hosts). Their memory handle
  fields (`DBGH_handle`, `DBMB_handle`) cannot hold Port32 handles and
  are written as 0. The code keeps the handle beside the block.
- An item block is an LMem VM block (`DB_ITEM_BLOCK_ID`) with a
  `DBItemBlockHeader`, in the DOS16 LMem layout in the file (§13b).
  `DBII_chunk` holds the chunk handle of the file, which is
  `LMEM_DOS16_DELTA` (4) lower than in memory. The code converts it
  both ways.

Behaviour as in the asm:

- `DB_UNGROUPED` items go to the current "new ungroup" group. When its
  block reaches 8K and it has no free structures, it is full; one of
  that set with room again (`VMBF_UNGROUPED_AVAIL`, set when a full one
  drops to 1536 items) is taken, else a new group.
- An item that grows past the 8K an item block should have moves to
  another block, unless it is alone in its block. An item block goes
  away with its last item.
- `DBInsertAt` grows the item (perhaps into another block) and zeroes
  the new bytes.
- A pointer from `DBLock` stays good until `DBUnlock`, or until an item
  of the same block grows or is added (`DBAlloc`, `DBReAlloc`,
  `DBInsertAt`). The asm fixed up `ds` and `es` when that happened; C
  callers lock again, as with LMem.
- One nesting kernel lock serializes the DB routines. The asm relied on
  the VM file and the DB map block.
- The VM override (file 0) is not supported. Register/notify
  (`dbaseRegister.asm`) was empty and is not ported.
- VM chains (`vmemChain.c`) take DB items: a chain with an item in the
  low word is copied to `DB_UNGROUPED` of the other file, freed,
  compared byte for byte, and counted as an item by `VMInfoVMChain`.
- The asm register entries of `geos.gp` (`DBLock`, `DBAlloc`, ...) have
  no meaning without registers. C callers use the `*Ungrouped`
  functions behind the macros of `dbase.h`.

**Tests.** ctest `kernel.db`:

- the DB map made on first use; groups and items; lock, dirty, resize
  in a block and into another one; insert and delete; free, with the
  item block going with its last item;
- copies within a file and to another file; `DBInfo` of good and bad
  items; the map item;
- 4200 ungrouped items filling two ungroup groups, then the first
  group, with room again, reused;
- freeing a group; DB items as VM chains;
- everything written and read again; a file with a broken DB map
  refused;
- two files of DOS16 GEOS from the repository (`Graph___.000` with an
  old 14-byte group, `FCHELP.000`): the map item compared with the
  file's bytes, grown, an item added, read again.

ctests `kernel.db.format` and `kernel.db.format16` check the resulting
files with `vmcheck.py`. It now checks databases too: the DB map,
groups, free lists, item blocks and their back links, chunks against
`DBIBI_refCount`, `DBGH_numItems` and the map item. It finds all 2217
VM files of the repository with a database sound.

### 13u. Small system routines (`Sys/sysMisc.c`, `sysStats.c`, `sysError.c`, `Geodes`)

- **`SysSetExitFlags`** keeps the `ExitFlags` of `system.h`. `EndGeos`
  turns `EF_RESET` into a reset. `SysGet/SetECLevel` only store the
  value, because the C kernel's checks do not depend on it.
- **`SysGetDosEnvironment`** reads the host's environment; the asm read
  the loader's DOS environment block.
- **`UtilHex32ToAscii`, `UtilAsciiToHex32`** behave like the asm,
  including its edges: thousands separators from the numeric format,
  unsigned values up to 4294967295, and -2147483648 as an overflow.
- **`SysGetInfo`**: the handles are those of the table so far. Heap size
  and largest free block are 0xffff paragraphs, since there is no DOS
  heap. `SGIT_TOTAL_COUNT` is the tick count. The geodes are counted by
  type; the system disk, UI process and screen saver delay are
  reported. Values that mean nothing in Port32 are 0: segments, loader
  variables, the BIOS lock and text modes. Not yet: the number of
  volumes and the counter at the last input.
- **`SysStatistics`** gives the scheduler's counts of the last second:
  how often it found nothing to run, context switches, timer interrupts
  and the run queue. There is no swapping.
- **`SysNotify`** has no box yet. It logs both strings and answers with
  what needs no user: abort, else continue, else retry, else exit (a
  forced clean shutdown), else reboot. `kernelSysNotifyHook` may answer
  instead.
- `SysGetPenMode` is `FALSE` (no digitizer yet). The ink size is kept.
- **Subsystem notifications** (`Sys/sysNotification.c`, after
  `sysNotification.asm`): `SysSendNotification`, `SysHookNotification`,
  `SysUnhookNotification`, `SysIgnoreNotification`. Each
  `SysSubsystemType` is hooked (a routine gets the notifications),
  ignored (they are dropped), or neither. In the last case the
  notifications wait in a queue of the kernel until the subsystem hooks
  them (and gets them all, in order) or is ignored (and they are thrown
  away with the memory blocks they carry).
  - The four words are dwords in Port32, so a `MemHandle` fits
    (`SNF_WORD<n>_MEM`). Such a block becomes sharable and the kernel's
    (owner 0) until the subsystem has it.
  - The routine is a `SysNotificationRoutine` (`system.h`). DOS16 also
    had a register convention for asm routines.
  - The lock is not held while the routine runs, as in the asm.
  - `SysHookNotification` returns `TRUE` when hooked, and
    `SysIgnoreNotification` returns `TRUE` when ignored, as their C
    stubs in DOS16 did.
- **Geodes**: `GeodeAddReference`, `GeodeRemoveReference` (`TRUE` when
  the geode went), `GeodeGet/SetUIData`, `ProcInfo` (the first thread).
  `IsMultiLanguageModeOn` is `FALSE`.

ctest `kernel.sys` covers the numbers, flags, environment, `SysGetInfo`,
`SysStatistics` over a second and `SysNotify`; `kernel.geode` covers
the references, UI data, `ProcInfo` and the geode counts; and
`kernel.thread` covers the shared locks between threads, upgrade,
downgrade and the thread-private words. `driver.power` covers the
notifications: waiting, then in order with a block, hooked, unhooked by
the wrong routine, and ignored.

### 13v. The PostScript translation library (`Library/Trans/Graphics/Vector/EPS`)

The export side of `eps.geo` in C, beside the asm in `Export/`:
`exportMain.c`, `exportHeader.c`, `exportGString.c`, `exportPath.c`,
`exportArc.c`, `exportUtils.c`, with `exportInt.h` for the locals the
asm routines shared (`TGSLocals`); the entry and the default options in
`Lib/libMain.c`; the C interface in `CInclude/xlatPS.h`. The geode is
built from `eps32.gp` (the routines ported so far). It is what the
PostScript printer driver uses (§7.6).

- **Entry numbers.** `eps32.gp` keeps the numbers of `eps.gp`, the
  `TransRoutine` numbers (`TR_*` in `xlatPS.h`): the printer drivers
  call the library through `ProcGetLibraryEntry`, as the asm did. What
  is not ported yet is a `skip`; its entry is empty (NULL).

- **The PostScript text stays in the asm.** `exportPSCode.asm`,
  `exportComments.asm` and `exportProlog.asm` keep the procedures,
  comments and the prolog as `char` data. `Tools/asmchars2c`
  makes C arrays of them at build time, with a header that gives their
  sizes (`epsStrings.c`, `epsStrings.h`), so there is one copy of the
  text.
- **Interface.** The routines take C parameters instead of registers:
  `EPSExportHeader(options, stream)`, `EPSExportBeginPage`,
  `EPSExportLow(options, gstring, stream, flags, &ret)`,
  `EPSExportRaw(options, data, size, stream)`, `EPSExportEndPage`,
  `EPSExportTrailer`, `EPSNormalizeFilename(options)`,
  `TransGetExportOptions(ui)`. `options` is the handle of a
  `PSExportBlock`; `stream` that of an `EPSExportLowStreamStruct`,
  whose token and C strategy pointer take `DR_STREAM_WRITE` with
  `STREAM_BLOCK`. A zero stream is `TE_EXPORT_ERROR`, as the asm had it.
- **Graphics strings** are played into a GState of the library's own
  with `GSC_OUTPUT | GSC_PATH`, as `TranslateGStringCommon` did. Each
  output element is read with `GrGetGStringElement` and skipped with
  `GrSetGStringPos`, instead of being copied into a chunk. Its fields
  are read by byte offset in the DOS16 layout (the `Op*` structures of
  `CInclude/gstring.h` do not all match it).
- **Numbers** are formatted as the asm did, with the same fraction
  tables, rounding and limits. Line widths, the miter limit (GEOS keeps
  its inverse, so 10 is written 9.9994), colors (the 16 default colors
  mapped for printing), dashes, draw masks and system hatches come out
  as before.
- **Paths** come from `GrGetPath`, are loaded with `GrLoadGStringPtr`,
  and are played into a GState of their own. Clip paths are written
  before objects whose mask is not solid. 3-point arcs become a circle's
  bounds and two angles (`exportArc.c`). The distance uses a 64-bit
  integer square root instead of `SqrRootDWFixed`.
- **Fixes of asm bugs**, each with a comment: `Setup3PointRelArcTo`
  stored the second point into the first; `CheckFullPageHack` tested
  the width twice instead of the width and the height; a point in a
  path was read as a rectangle; `EPSNormalizeFilename` fell through from
  the forced `.PS` into the EPS check, compared one character three
  times and returned no `TransError`; `EPSExportBeginPage` returned
  `TE_NO_ERROR` after a write error.
- **Kept as the asm**, to be checked against DOS16 output: arcs are
  written "ang1 ang2 x2 x1 y2 y1" into a space whose y axis `SDT`
  flips, so they come out mirrored at the x axis.

**Text** (`exportText.c`): `GR_DRAW_TEXT`, `_CP`, `GR_DRAW_CHAR`,
`_CP` and `GR_DRAW_TEXT_FIELD` become style groups of style runs, drawn
by the prolog's `DSG` at the width GEOS measured.
- Each font and style becomes a page font: the closest PostScript font
  of the printer's font list (`PSEO_fonts`) by `CalcFontDiff`, the
  styles it lacks done by a matrix (bold, scripts, italic, weight,
  width), standard encoded fonts re-encoded to the GEOS character set.
  `Tools/epsfonts2c` makes the tables at build time from
  `exportFontTables.asm`, `exportMoreFonts.asm` and the face table of
  `Include/fontID.def`.
- The font, size and style are read before the metrics lock the font:
  locking puts the font that stands in for a missing one into the
  GState (`LibFindBestFace`, the asm too), and each text element is
  emitted between `GrSaveState` and `GrRestoreState`. The asm read them
  after, which gave the substitute's name where the font was not
  installed.
- The page fonts are found as the text comes, not before the page
  (`GetPageFonts`): that is only needed to download fonts, and its
  rewind to the string's beginning was the page's beginning only where
  each page is a string of its own.
- `GR_DRAW_CHAR` takes its y from `ODC_y1` (the asm used `ODC_x1`
  twice); a TextAttr in a field run is 24 bytes (`align word`).
- The prolog's `FAF` also asks for a font resource (`resourcestatus`,
  level 2) when the font list built by `CFL` lacks it: Ghostscript (and
  so CUPS) loads its fonts when asked and lists none, so every font
  became Courier (`exportProlog.asm`, shared with DOS16).

**Bitmaps** (`exportBitmap.c`): `GR_DRAW_BITMAP`, `GR_FILL_BITMAP` and
their `_CP` forms become "width height bytes scaledWidth scaledHeight x
y" and the prolog's `DMB` (monochrome through `imagemask` in the area
color, each line in packets sent binary unless a byte of `BadByteTable`
is in them, else hex), `DGB`/`DXB` (4- and 8-bit grey) or `DCB` (color,
each component of a line as PackBits runs in hex). Color becomes grey on
level 1 without CMYK and where the palette has only greys. The slices of
a complex bitmap (`GSE_BITMAP_SLICE`) are read in turn; PackBits lines
are unpacked.
- The palette is the default one with the bitmap's entries over it; the
  asm took the bitmap's entry for the index `P_entries` too.
- The bits of a monochrome line past its width are cleared (the asm's
  edge mask was always `0xff`: it rounded the width up first); wide
  lines with a mask are cut right.
- `DCB`'s runs come from a plain PackBits encoder, not `CompactPixel`;
  they decode the same.
- A missing slice is sent as blank lines, so that the image does not
  read the rest of the file.
- LZG bitmaps and the CMYK formats (which the asm read as 24-bit) are
  skipped. The size at other resolutions is divided first and then
  multiplied, as the asm (`0.9998` for 2 pixels at 144 dpi).

**Type 3 fonts** (`exportText.c`, `exportType3Fonts.asm`): a font
without an exact match among the printer's whose outlines GEOS has is
downloaded as a Type 3 font `/X<id><style>`. Its characters are the
paths of the font driver (`DR_FONT_GEN_PATH` with `FGPF_POSTSCRIPT`) in
the asm's compact hex code, drawn by the header's `BuildGlyph`.
- The asm found the characters of a page before it (`GetPageFonts`) and
  downloaded them at its start (`DownloadPageFonts`). Here the font is
  defined before its first text, with an empty `CharProcs` and every
  code encoded, and the characters a text needs that the page has not
  yet are added before the text: `/X.. findfont /CharProcs get begin
  /cNN <...> def ... end`. Each is sent once a page.
- The paths are made at 1000 points and the `FontMatrix` is the driver's
  transformation divided by 1000 in six decimals (the asm read it at 1
  point, rounded to 1/65536). The bounding box is `0 0 0 0` (unknown).
- Bold and italic are left to the driver (they are in the `FontMatrix`),
  the other styles to the text, as for the printer's fonts.
- `Tools/asmchars2c` reads `exportType3Fonts.asm` too: lines
  continued with a backslash, labels named `end*` only end a block.

Not ported yet: text in paths,
`EPSExportBitmap` (huge bitmaps, `TranslateBitmap`), embedded graphics,
`TransExport` through the file stream driver, the export UI and the
import side. Their elements are skipped, as `EmitNothing` skips the
pointer forms.

ctest `library.eps` loads `eps.geo` in a booted kernel and exports a
graphics string of lines, rectangles, polylines, ellipses, rounded
rectangles, arcs, a 3-point arc, a curve, a filled and a stroked path,
a masked fill, a zero mask, text (Berkeley mapped to Times, Helvetica
bold, Zapf Chancery with a bold matrix, an umlaut, underlined Courier, a
text field of two runs with its hyphen), bitmaps (monochrome with a
binary and a hex packet, masked PackBits, 4-bit, 24-bit at 144 dpi in
two slices; grey on level 1, color on level 2), Cooper Black through
`truetype.geo` as Type 3 fonts (plain and italic, characters added as
they come), a scaled line and a second page to a stream
of the test. It checks the header comments, the setup sections, the
code of each element and the trailer. Where Ghostscript is installed
(`gs` in the `PATH` on Linux, or `GEOS_TEST_GS`), the file must also run
through it without an error.

### 13w. The print spooler (`Library/Spool`, `Driver/Stream/Filestr`)

- The end of a job: a driver's `DR_PRINT_END_JOB` failing (its final
  output, after the last page) stops the job with
  `SERROR_CANNOT_CONVERT_PAGE`, unless an error or a cancel is there
  already (`ExitPrinterDriver`, upstream #1302).

The spool library `spool.geo` in C, beside the asm: the queue routines
in `Process/processQueue.c`, `processUtils.c`, `processLockQueue.c`,
the queue's thread in `processLoop.c`, `processThread.c` and
`processPDL.c`, the ports in `processPort.c`, `processFile.c`,
`processCustom.c`, `processNothing.c`, errors and the start in
`processError.c`, `processRestart.c`, the process class in
`processApp.goc`, the printers and spool files in `Lib/libPrinter.c` and
`Lib/libMisc.c`. `spoolLocal.h` holds the constants, the queue
structures and the variables of the `.def` files; `CInclude/spoolC.h`
is the C interface without the controller classes of `spool.goh`. The
geode is built from `spool32.gp`.

- **A library with a process**, as in DOS16, but a `ProcessClass`, not
  a `GenProcessClass`: there is no UI yet. `MSG_META_ATTACH` restarts the
  jobs of the state file or deletes the spool files of an earlier
  session (`SpoolBirth`), `MSG_SPOOL_CREATE_THREAD` makes a queue and
  its thread for a job whose port has none, `MSG_META_DETACH` lets no
  job in; while jobs print it writes the state file, stops the queues
  at the next page (`SI_DETACH`) and holds the detach back until
  `MSG_PROCESS_NOTIFY_THREAD_EXIT` of the last queue's thread
  (`SpoolThreadExit`). The
  semaphores of the queue and the error box are allocated in the
  library entry (`LCT_ATTACH`).
- **Entry numbers.** `spool32.gp` keeps the numbers of `spool.gp`: the
  controller classes (0–4) and the PageSizeControl's `SpoolSetDocSize`
  (21) and `SPOOLSETDOCSIZE` (31) are skipped, so `SpoolGetNumPaperSizes` is
  5, `SpoolGetNumPrinters` 13, `SpoolAddJob` 22 and
  `SpoolGetDefaultPageSizeInfo` 32, as before. The C stubs of the asm
  (`SPOOLGETDEFAULTPAGESIZEINFO` 34, the `publish`ed `SPOOLGETNUMPAPERSIZES`
  … `SPOOLVERIFYPRINTERPORT` 36–55) are the same C routines under a
  second entry (`export x as y`).
- **C routines** take what the registers held: `SpoolAddJob(&jp)`
  returns the job ID (`SPOOL_INVALID_JOB_ID` while detaching),
  `SpoolInfo(type, &params)` fills the `SpoolInfoParams` as the
  `SPOOLINFO` stub did, `SpoolCreatePrinter` returns `0xffff` for a name
  that exists (the asm's carry), `SpoolGetPrinterString(&info, n)`
  fills a `PrinterStringInfo`.
- **The queue** is one LMem block shared by all threads, guarded by
  `queueSemaphore` and `MemPLock` as in the asm (`LockQueue` returns
  with the semaphore held even when there is no queue, `UnlockQueue`
  releases it). A queue's thread keeps its `SpoolJobInfo` on its stack
  and passes a pointer where the asm routines shared the stack frame.
  `QI_threadInfo` is a pointer.
- **Printing** goes through the printer driver's C strategy (§7.6) with
  bx the PState: `DRE_SET_DEVICE`, `DR_PRINT_DRIVER_INFO` and
  `DR_PRINT_DEVICE_INFO` (pointers in `DR_dsSi`), `DR_PRINT_SET_MODE`,
  `DR_PRINT_START_JOB`, per page `DR_PRINT_START_PAGE`,
  `DR_PRINT_ESC_SET_PAGE_TRANSFORM`, `DR_PRINT_ESC_PRINT_GSTRING` on the
  spool file loaded as a `GST_STREAM` graphics string, and
  `DR_PRINT_END_PAGE`. The document's place on the paper (centred,
  scaled to fit, rotated, tiled) is computed as the asm did, with the
  kernel's fixed point routines.
- **Graphics modes** (`processGraphics.c`): the page is drawn into a
  bitmap one swath high (`GrCreateBitmap` in a temporary VM file of
  `SP_SPOOL`, through the memory video driver, which the boot now loads
  as DOS16 did: `vidmem.geo`, unless `[system] noVidMem`), the swath
  goes to `DR_PRINT_SWATH` with dx the VM file and cx the bitmap's
  block, and the page moves up a swath; tiling and the manual feed box
  as for PDL. The swath has the mode's format: monochrome, or CMYK and
  CMY for the color printers (the memory video driver's planes). The
  mode's color correction is not used. `VMOpen` with `VMO_TEMP_FILE` now returns the
  file's name in the caller's buffer, as DOS16 did.
- **Text modes** (`processText.c`): the text of a page is taken out of
  its graphics string (drawing it with `GSC_OUTPUT` on a gstate without
  a window and reading each text element) into the `TextStrings` block,
  sorted by line, then left to right, with its attributes in an element
  array; then each string goes to `DR_PRINT_STYLE_RUN` (`DR_dsSi` the
  `StyleRunInfo`, `DR_esDi` the `TextStrings` block, ax and cx the
  sheet's place on the paper), cut at the right edge of a sheet. A
  `GR_DRAW_TEXT_FIELD` is read whole and skipped instead of copied into
  a graphics string of its own. The style run elements have an even
  size. An optional hyphen at the end of a string is drawn when the
  text mode says so (the asm compared the mode with
  `TM_DRAW_OPTIONAL_HYPHENS` and had it the wrong way round).
- **The look at the next page** (`ProcessEndPage`) saves and restores
  the gstate around it: a drawing stopped on an element keeps the
  translation to the pen in the C kernel, which moved the next page.
- **The end of a page.** `ProcessEndPage` compared bl with
  `PEC_FORM_FEED`: the low byte of the PState handle the driver left in
  bx, not the `GR_NEW_PAGE`'s data. The C printer drivers return no
  data, so the spooler passes `PEC_FORM_FEED`, which is what the asm
  got in practice.
- **Loading the printer driver** is what `UserLoadExtendedDriver` of the
  UI did: the keys `driver` and `device` of the printer's category,
  `GeodeUseDriver` with `PRINT_PROTO` from `SP_PRINTER_DRIVERS`,
  `DRE_TEST_DEVICE` and `DRE_SET_DEVICE`.
- **Ports.** The file port creates the output file in the directory of
  the `FilePortParams` and writes it through the file stream driver;
  the custom port loads the driver named by `portDriver` in the
  printer's category (e.g. `cups.geo`) with `STREAM_ESC_LOAD_OPTIONS`;
  the nothing port gets a stream of the spooler that takes everything
  (the asm gave the driver none). Serial and parallel ports: 13av (they
  wait for their stream drivers). Every port gives its driver
  `StreamErrorHandler` (13av), but the C file and CUPS drivers notify of
  nothing: they keep a write error with the unit and fail the writes,
  so the job ends with an error.
- **Errors.** Without the UI, `SpoolErrorBox` logs the error
  (`ghal_log`, with the `SL-xx` code) and answers as a user most likely
  would: `IC_OK` for a manual paper feed, `IC_DISMISS` for the rest, so
  nothing is retried endlessly. The queue is paused while it runs, as
  before.
- **The state file** `spoolsta.dat` in the spool directory has a
  format of its own: the asm wrote the PrintQueue block as it was (with
  `nextJobID` in `LMBH_handle`), whose layout is not the DOS16 one in
  C. A header (magic `GSPS`, version, `nextJobID`, the number of jobs,
  `sizeof(JobParameters)`), then queue by queue each job's ID, its
  `JP_size` and the `JobParameters`. Another file (a DOS16 one) is no
  state file. The start restores it unless `SCF_CRASHED` is set, and in
  the setup (`[system] continueSetup`) only after `SCF_RESTARTED`;
  jobs with `SO_SHUTDOWN_ACTION` are dropped (`StripCanceledJobs`), the
  user is asked with `SERROR_PRINT_ON_STARTUP` (logged, answered
  `IC_YES`), and the jobs are queued again under their IDs.
- **Page sizes** (`Lib/libPaper.c`, the C port of `libPaper.asm`): the
  pre-defined sizes of paper, envelopes, labels and postcards with their
  names and default layouts and the default orders come from
  `libTables.asm` at build time (`Tools/papergen`, the
  standard build's conditionals); user-defined sizes, the order and
  the default page size live in the ini file as before (`[paper] order`,
  `newSizes`, `count`, `paper128` …, `[spool] width` …). The asm built
  the order arrays once in a discardable copy of its `PageSizeData`
  resource; C reads them from the ini file each time, so a new order
  counts at once. `SpoolGetPaperSizeOrder` takes the `PageType`, which
  the asm's C stub never passed (it used whatever `bp` held;
  `spool.goh` declares the parameter under `GEOS_PORT32`).
- **Routines for printer drivers** (`Lib/libDriver.c`,
  `CInclude/Internal/spoolDr.h`): `SpoolMapToPrinterFont` (29) and
  `SpoolUpdateTranslationTable` (30) for the text modes. The asm took
  the PState in es, the device info resource in ds and the driver
  info's handle in dx; C takes the `PrinterInfo` (whose
  `PI_fontGeometries` and `FG_pitchTab` stay offsets from it), the
  font as pointers, and the driver's ISO substitution and translation
  tables (chunks in the asm) as a `SpoolTransTables`. The symbol set
  tables come from `lib*Tab.asm` at build time
  (`Tools/symtabgen`). The Kanji font mapping of the Japanese
  build is not ported. Of `libPrintControl.asm` only
  `SpoolCreateSpoolFile` is ported: `SpoolGetPageSize`,
  `SpoolConvertToPaperSizes` and `SpoolGetPaperSizeString` are neither
  exported nor called.
- **The installed printers** (`Lib/libPrinter.c`): `[printer] printers`
  may be a merged list of layered init files (§13h), so the number of
  printers is counted in the list as it is read (the `count` keys of
  the files are kept, but not added), and the default printer is kept
  by its name (`defaultPrinterName`, the number in `defaultPrinter` for
  older Spool versions): deleting a printer before it keeps it, deleting
  it gives printer 0.
- **The host's printers** (`Lib/libHost.c`, new in Port32) join the
  printer list at the spooler's start, as if installed in Preferences:
  `gapi_print_list` gives the queues, and each becomes a printer with
  `driver = pscript.geo`, `device = PostScript Compatible` (a color
  queue: `HP Color LaserJet (PostScript)`), `port = CUSTOM`,
  `portDriver = cups.geo`, `hostQueue`, `hostDuplex` and
  `hostPrinter = true`. The name is the one the user sees on the host
  (printer-info), or the queue's when a printer of the user has it. A
  host printer whose queue is gone is deleted; without a
  `defaultPrinter`, the host's default becomes it. When the host cannot
  be asked (dos32, no CUPS) the list stays as it is; `[spool]
  hostPrinters = false` turns it off. Without a default page size in
  the ini, the paper of the host's default printer (`media-default`,
  read by `gapi_print_list` from the PWG media name) becomes it,
  portrait with the default margins; `[spool] hostPaper` marks it as the
  host's, so it follows the host until the user sets one. The kernel exports
  `gapi_print_list` for it.
- **`[spool] noPrinting`** is looked at every second instead of every
  15 seconds.
- **No heap reservation** (`GeodeRequestSpace`): the C kernel's heap has
  no fixed size.
- **Kept as the asm:** a digit of a spool file name runs up to 8 before
  it rolls over (`SpoolCreateSpoolFile`'s `jl '9'`); `SPS_ROTATED` is
  never set, so tiles of a rotated document move as upright ones.

**The file stream driver** `filestr.geo` (`Driver/Stream/Filestr/
filestrMain.c`, `filestr32.gp`) is self-contained: the asm opened a
stream of the Stream driver per file and wrote it from the stream's
notification; the C driver keeps a buffer per unit (`DR_STREAM_OPEN`:
bx the file, dx the buffer size; up to 4 units), writes it with
`FileWrite` when it is full, and on `DR_STREAM_CLOSE` with
`STREAM_LINGER` (`STREAM_DISCARD` drops it). The file stays the
caller's. Reads fail.

Not ported yet: the PrintControl, the PageSizeControl, the printer
control panel, the error boxes, the
detach confirmation (`SpoolApplicationDetachConfirm`), graphics and text mode
printing, labels, Tiramisu (fax) printing, serial and parallel ports,
the mailbox's medium notifications.

ctest `library.spool` boots a kernel with `spool.geo`, `filestr.geo`,
`pscript.geo` and `eps.geo`, and checks the printers of the ini file
(create, duplicates, counts per type, default, delete), the spool file
names, `SpoolBirth` deleting an old spool file, and four jobs: two
pages to a file, the same with two collated copies (four pages), the
nothing port, and a printer without its driver (an error, no output).
It waits for the queues to empty, checks the PostScript and the deleted
spool files, and runs Ghostscript where it is installed. On Linux a job
goes through the custom port to `cups.geo` and the stand-in for CUPS,
which must get the same PostScript as the file. Then two jobs wait
(`[spool] noPrinting`) while the spooler is detached: the state file
is written and the spool files stay; loaded again, the spooler prints
both under their IDs, deletes the state file, and the next ID follows
them. Last, on Linux, the spooler starts again with the host's printers
on: of the stand-in's two queues, `fake1` joins as "fake1" (its name
"Drucker 1" is a printer of the user; mono, one-sided) and `fake2` as
"fake2" (no printer-info; color, duplex, the default), a host printer
whose queue is gone is deleted, the default page size becomes `fake2`'s
A4, and a job to "fake1" reaches its queue. On every host the test
checks the page size routines: sizes, names and layouts of each
`PageType`, the conversion upright and on the side, user-defined sizes,
an order of the user, the default page size and the second entries of
the C stubs; and the driver routines: font, size and pitch mapping
against a device's font table, the translation table of a symbol set
with a country's national characters and the driver's translations.

### 13x. The UI library (`Library/User`)

`ui.geo` in C beside the asm, built from `Library/User/ui32.gp` (the
16-bit build keeps `ui.gp`); its exports grow with the port. So far the
visual classes of `Library/User/Vis`:

- **Files.** goc wants all methods of a class in the file of its
  `@classdecl`, so `Vis/visClass.goc` has the `VisClass` methods of
  `visClass.asm`, `visUtilsResident.asm`, `visUtilsClass.asm` and
  `visGeometry.asm`, and `Vis/visComp.goc` those of `visComp.asm`
  and `visCompGeometry.asm`.
  The routines are in `Vis/visUtilsResident.goc`; `uiInt.goh` has the
  library's internal ones. `VisEmptyClass` (no C header had it) is
  declared in `uiInt.goh`.
- **Routines.** The asm routines took the object in `*ds:si` and
  registers. Their C forms take the optr (`visC.goh`, `#ifdef
  GEOS_PORT32`): `VisMarkInvalid(obj, flags, mode)`,
  `VisFindParent(obj)`, `VisGetBounds(obj, &r)`, `VisQueryWindow(obj)`,
  `VisDrawMoniker(obj, moniker, flags, &args)` and so on. The object's
  block must be run by the calling thread, as in the asm. A routine that
  goes to another block locks it.
- **Passing messages on.** `VisCallParent`, `VisSendToChildren` and
  `VisIfFlagSetCallVisChildren` take the message with its goc -cg
  parameter structure (section 6). A return structure travels as a
  pointer in it (`MouseReturnParams *` of the mouse messages). There are
  no registers to pass on unchanged, so the methods that pass a message
  on do it per message, with its arguments.
- **Carry.** Messages that answered with the carry return their value,
  as the C prototypes of `visC.goh` have them
  (`MSG_VIS_VUP_CREATE_GSTATE` the gstate, `MSG_VIS_VUP_UPDATE_WIN_GROUP`
  a Boolean); 0 is "not answered". `VisIfFlagSetCallVisChildren` with
  `VIS_CALL_UNTIL_TRUE` stops at the first child that answers TRUE.
- **No stack borrowing.** `ThreadBorrowStackSpace` is not needed:
  threads have big stacks.
- **The update.** As in the asm:
  - `VI_optFlags` holds the invalid and path bits;
  - `VisMarkInvalid` sets the path up to the win group;
  - the win group updates now, or once queued (`VOF_UPDATE_PENDING`) on
    its own queue or, through `MSG_META_DISPATCH_EVENT`, on the queue
    of the block's owner;
  - the update is geometry, then opening or
    `MSG_VIS_UPDATE_WINDOWS_AND_IMAGE`;
  - rectangles invalidated while the win group updates go into its
    `TEMP_VIS_INVAL_REGION` (`GrChunkRegOp`), which is invalidated in
    the window at the end;
  - exposure draws the children within the mask.
- **Classed events.**
  - `TO_VIS_PARENT` goes up the visual tree;
  - `TO_APP_*` goes to the application object, `TO_SYS_*` to the
    system object (`UserCallSystem`);
  - an event dispatched with `MF_CALL` has no reply in C, as in the
    kernel's `MetaSendClassedEvent`.
- **The geometry manager** (`Vis/visCompGeometry.goc`):
  - `VisCompRecalcSize(obj, width, height, info)` sizes the managed
    children along the composite's length in the two passes of the asm
    (their choice for the width passed, then the extra length offered
    child by child, with wrapping); `VisCompPosition(obj, x, y, info)`
    places them by the justifications. `info` is a
    `VisCompSpacingMarginsInfo` (`vCompC.goh`), or 0 for the messages;
  - the sizes stay 16-bit words with the asm's unsigned and signed
    comparisons (`RSA_CHOOSE_OWN_SIZE` is a negative length), so the
    results are those of DOS16;
  - the state the callbacks of `ObjCompProcessChildren` had in
    registers is in a structure;
  - the line width and the center parts go from sizing to positioning
    in `ATTR_VIS_GEOMETRY_DATA`, as in the asm;
  - `VisRecalcSizeAndInvalIfNeeded`, `VisSendPositionAndInvalIfNeeded`,
    `VisSendCenter`, `VisGetParentCenter` and `VisCompGetCenter` are
    routines too;
  - a composite with `VCI_geoAttrs` 0 manages its children (they are
    laid out in a line from its origin); one that places them itself
    sets `VCGA_CUSTOM_MANAGE_CHILDREN`, and then removing a child
    starts no update (as in the asm).
- **The Flow routines** (`User/userFlowUtils.goc`, after
  `userFlowUtils.asm`): grabs kept in an object's instance data.
  - `FlowForceGrab`, `FlowRequestGrab` and `FlowReleaseGrab` work on a
    `BasicGrab`; `FlowAlterHierarchicalGrab` and
    `FlowUpdateHierarchicalGrab` on a `HierarchicalGrab`, a node of the
    focus, target or model hierarchy;
  - they take the optr, the offset of the master part's offset word
    (0: in the chunk) and the offset in the part, with the C prototypes
    `uiInputC.goh` always had (the `Segment` they returned is 0);
  - the gained and lost messages go out without the grab's data word
    (the asm had it in `bp`): their C prototypes have no parameters;
  - `FlowGetTargetAtTargetLevel` answers
    `MSG_META_GET_TARGET_AT_TARGET_LEVEL` for a node; `MetaClass`
    answers it for a leaf (now in the C kernel);
  - `FlowDispatchSendOnOrDestroyClassedEvent` and
    `FlowMessageClassedEvent` handle classed events at a node;
    `FlowDestroyMessage` frees an event with what it carries (a nested
    event, the reference to a notification's data block). It reads the
    event's parameter structure through the kernel's new
    `ObjGetMessageParams(event, &size)` (`object.h`), which stands in
    for the registers of `ObjGetMessageData`;
  - `MetaGrabFocusExclLow` and its six relatives send
    `MSG_META_MUP_ALTER_FTVMC_EXCL` for an object;
  - the IACP completion message is dispatched instead of freed
    (`FlowDestroyMessageInMessage`): a `MSG_META_DISPATCH_EVENT` with
    a third parameter `0xadeb` (the asm's `bp`).
  - `User/userFlowMisc.goc`: `FlowTranslatePassiveButton(message,
    inputState)` gives the passive message of the active button
    function; `FlowCheckKbdShortcut` asks the keyboard driver
    (`DR_KBD_CHECK_SHORTCUT`, section 7.3) and returns the entry's
    offset in the table or -1. `FlowGetUIButtonFlags` returns the
    input map's flags.
- **The input map** (`User/userMain.goc`, after `userMain.asm`): the
  button maps of one, two and three buttons (which function a button
  starts with which modifiers) and the `UIButtonFlags` of `[input]`
  (`clickToType`, `selectRaises`, ..., `keyboardOnly`, by default set
  without a mouse driver or if the driver says so, not in pen mode;
  `floatingKbd`). Port32: the map is a structure of the library, not a
  block; the library entry (`User/userLibrary.goc`, `UILibraryEntry`)
  sets it up on `LCT_ATTACH` until the UI's process does.
- **`FlowClass`** (`User/userFlowInput.goc`, after `userFlowInput.asm`;
  `CInclude/Internal/flowC.goh`): the one flow object. It gets the input
  manager's events (`ImGrabInput`) and the window system's pointer
  messages (`WinGrabChange`).
  - The mouse: a button press becomes the UI function of the input map
    (`MSG_META_START_SELECT`, `_MOVE_COPY`, `_FEATURES`, `_OTHER` with
    the `UIFunctionsActive` bits in the high byte of the state); the
    geode under the pointer (the implied grab) gets it, or the one that
    pressed it until all buttons are up (the active grab); drags and
    pointer events alike, with `UIFA_IN` when the pointer is in a window
    of that geode. A press may only go to a geode that is allowed
    (`MSG_FLOW_TEST_WIN_INTERACTIBILITY`: the active grab's, the system
    modal geode's). `<Shift>` (the map's constrain keys) sets
    `UIFA_CONSTRAIN`. The wheel becomes `MSG_META_SCROLL_VERTICAL`.
    `MSG_VIS_VUP_GET_MOUSE_STATUS`, `_TERMINATE_ACTIVE_MOUSE_FUNCTION`,
    `_BUMP_MOUSE` (`ImBumpMouse`, the next pointer event moved),
    `MSG_FLOW_GRAB_MOUSE`/`_RELEASE_MOUSE`/`_RELEASE_MOUSE_IF_GRABBED`.
  - The windows: `MSG_META_WIN_CHANGE` is acknowledged
    (`WinChangeAck`); raw universe enters and leaves go to the input
    object (`WinGeodeSetInputObj`) of the window's owner; the implied
    window changes the implied geode, which hears it with
    `MSG_META_IMPLIED_WIN_CHANGE`; the geode with the mouse is the
    window system's active geode (`WinSysSetActiveGeode`).
  - The keyboard: one active grab (`MSG_VIS_VUP_ALTER_INPUT_FLOW` with
    `VIFGF_KBD`) through the Flow routines; keys go to it, repeats may
    be dropped when the queue is full. The thread of the geode with the
    keyboard or the mouse runs at `PRIORITY_UI`, as before afterwards.
  - Input held up (`MSG_VIS_CONTENT_HOLD_UP_INPUT_FLOW`) waits in a
    queue of the flow object, pointer events combined, and goes to the
    front of the thread's queue when let go.
  - Ink, in pen mode: a press of the first button alone is held up.
    The active or implied grab is asked with
    `MSG_META_QUERY_IF_PRESS_IS_INK`, which is forced onto the queue
    without a return value. The answer comes back by
    `MSG_GEN_APPLICATION_INK_QUERY_REPLY` and then `MSG_FLOW_INK_REPLY`.
    The flow passes it to `ImInkReply` and lets the input go. The ink
    (`GWNT_INK`) goes to the grab that wanted it (`FI_inkDestination`,
    an `InkGrab {optr IG_OD; GStateHandle IG_gState}`). Holding the
    button down without moving starts ink as well
    (`MSG_FLOW_INK_PRESS_AND_HOLD_TIMEOUT(dword tick, word timerID)`).
  - `MSG_FLOW_SET_MODAL_GEODE`/`_GET_MODAL_GEODE`,
    `MSG_FLOW_SET_SCREEN` (the video driver of the pointer's screen;
    the pointer image updated and shown),
    `MSG_FLOW_REGISTER_NO_INK_WIN`,
    `MSG_META_ENSURE_MOUSE_NOT_ACTIVELY_TRESPASSING` (to the
    `GAGCNLT_WINDOWS` list of the geode with the mouse), notifications
    to the geode with the keyboard, else the mouse, else the UI's
    application object.
  - The first press (`DefaultBehaviorOnMousePress`): the geode grabs
    the mouse; unless a geode is system modal, the system brings it to
    the top (`MSG_GEN_SYSTEM_BRING_GEODE_TO_TOP`, its layer found up the
    windows of its owner; a layer above the standard one only if it is
    the geode's), the UI's application lets go of the focus, a layer of
    a block comes up and then the geode without its exclusives. The
    system's default field follows the screen (`MSG_FLOW_SET_SCREEN`).
  - Port32:
    - the window system's pointer messages have the parameters it sends
      (`WinChangeParams`, `WinPtrEventParams`): goc aliases
      `MSG_META_P32_WIN_CHANGE`, `_RAW_UNIV_ENTER`, `_RAW_UNIV_LEAVE`
      in `flowC.goh`;
    - a mouse event's `MouseReturnParams` pointer is NULL: the events
      are sent, not called;
    - pointer events are combined with the last one sent to the same
      object (`FI_lastPtrDest`; the asm passed a routine with
      `MF_CUSTOM`);
    - the window of a geode has to be opened with its owner: the C
      kernel's `MemAlloc` gives blocks to the kernel.
  - Not yet: ink (`MSG_FLOW_INK_REPLY`, the press and hold timer), the
    quick transfer's cursor (`UpdateMoveCopy`), the duplicate check of
    hard icons.
- **`VisContentClass`** (`Vis/visContentClass.goc` and
  `visContentCommon.goc`, after their asm files): the top of a tree
  shown in a view's window, and its input node.
  - The view: `MSG_META_CONTENT_SET_VIEW`, `_VIEW_WIN_OPENED`,
    `_VIEW_OPENING` (linked up to the view, made visible),
    `_VIEW_SIZE_CHANGED`, `_VIEW_ORIGIN_CHANGED`,
    `_VIEW_SCALE_FACTOR_CHANGED`, `_VIEW_CLOSING`, `_VIEW_WIN_CLOSED`.
    The content's geometry follows the view where
    `VCNA_SAME_WIDTH_AS_VIEW`/`_HEIGHT_` say so; the view is told the
    document bounds. A content is only updated "now" once its view's
    window is there and it is linked (`VisContentGetVUM`, also in
    `VisCompClass`'s `MSG_VIS_VUP_UPDATE_WIN_GROUP`).
  - Mouse events go to the pre-passive grabs, the active grab or else
    the implied one, then the post-passive grabs; the pointer only to
    the active or implied one. A grab gets them in its coordinates:
    relative to its window, less its translation, small, or large
    (32.16 in the document, through the view's scale factor and origin
    with `VCNA_WINDOW_COORDINATE_MOUSE_EVENTS`). Without an active grab
    drags and ends are those of "other"; a replay
    (`MRF_REPLAY`) happens if the grab's object changed.
  - `MSG_VIS_VUP_ALTER_INPUT_FLOW` keeps the grabs: the active mouse
    grab and the keyboard grab through the Flow routines, the passive
    lists as chunk arrays of `VisMouseGrab`.
  - Focus and target below the content are `HierarchicalGrab`s
    (`MSG_META_MUP_ALTER_FTVMC_EXCL`, the gained and lost messages, the
    queries, classed events `TO_FOCUS` and `TO_TARGET`); the view gets
    `MSG_GEN_VIEW_UPDATE_CONTENT_TARGET_INFO`.
  - Input held up (`MSG_VIS_CONTENT_HOLD_UP_INPUT_FLOW`) waits in a
    queue of the content and goes to the front of the thread's queue
    when it may flow again.
  - Port32:
    - a `VisMouseGrab` has the 32-bit window handle, so the Flow
      routines' data word is only its low half; the content sets the
      whole handle itself;
    - a grab is used as a copy while events are sent (chunks move);
      `MSG_VIS_CONTENT_UNWANTED_MOUSE_EVENT` gets a pointer to that
      copy;
    - an event that is held up is recorded again with its parameter
      structure. The `MouseReturnParams` pointer of a mouse event is
      cleared in it: the sender has gone on (it got `MRF_PROCESSED`);
    - pointer events are combined in the hold-up queue (the asm passed
      a routine with `MF_CUSTOM`) with the kernel's new
      `QueuePeekLastMessage(queue)` and `ObjSetMessageParams(event,
      params, size)` (`object.h`);
    - `MSG_GEN_VIEW_UPDATE_CONTENT_TARGET_INFO` is called, not sent:
      its parameter is a pointer to the caller's structure;
    - `MSG_VIS_CONTENT_TEST_IF_ACTIVE_OR_IMPLIED_WIN` returns the asm's
      carry: FALSE for the window of the active (else implied) grab;
    - ink: `MSG_META_NOTIFY_WITH_DATA_BLOCK` with `GWNT_INK` goes to
      the child under the ink's bounds (`VisCallChildrenInBounds` with
      `MSG_VIS_QUERY_IF_OBJECT_HANDLES_INK`). The child that answers is
      in the new field `VCCIBF_object` of
      `VisCallChildrenInBoundsFrame`, because an optr does not fit into
      `VCCIBF_data1`/`data2`. `VisCallChildrenInBounds(optr, Message,
      VisCallChildrenInBoundsFrame *)` and `VisObjectHandlesInkReply(optr,
      VisCallChildrenInBoundsFrame *)` are exported C routines (`visC.goh`);
    - not yet: the end of a quick transfer
      (`ClipboardHandleEndMoveCopy`), the sound for an unwanted press,
      the EC messages `MSG_VIS_VUP_EC_ENSURE_*`; `CLASSF_DISCARD_ON_SAVE`
      (goc has no keyword for it; nothing is saved to state yet).
- **GenClass** (`Gen/genClassBuild.goc`, `genClassCommon.goc`,
  `genClassMisc.goc`, after their asm files; the routines in
  `Gen/genUtils.goc`, the specific part's in `Vis/visSpec.goc`, the
  `MSG_SPEC_*` handlers at the end of `Vis/visClass.goc`):
  - the generic tree (add, remove, move, find, copy, destroy), the
    usable and enabled states with their checks up to the application
    and the notification of a built branch, monikers (use, replace,
    create from text, a gstring or a `VisMoniker` through
    `VisCreateMonikerChunk`), the keyboard accelerator and its search
    path, size and window hints, the output action, the geometry hints,
    upward queries, classed events (`TO_GEN_PARENT`, `TO_APP_*`), init
    file options, the help file and type, detach abort;
  - messages the specific part may answer only once it is grown go to
    `MetaClass` before (the asm's `GenCallMeta`): `CallMeta` calls the
    super from `VisClass`, past the unresolved variant;
  - the specific UI: a Gen subclass resolves its variant with
    `GenQueryUICallSpecificUI(obj, SPIR_BUILD_*, masterOffset)`, which
    grows the parents first and calls the routine the library exports
    as entry `SPIR_*` (`CInclude/Internal/specUI.h`, protocol 727.0):
    `ClassStruct *routine(optr obj, word masterOffset)`. The library is
    `[ui] specific` (default `motif`), loaded on first use by
    `UserGetSpecificUI`, freed by `UserFreeSpecificUI`.
    `GenApplicationClass` (`Gen/genAppMisc.goc`, only the resolve
    and its state so far) takes `GAI_specificUI` or that library;
  - becoming usable builds the branch from scratch
    (`GenSpecShrinkBranch`, then `MSG_SPEC_SET_USABLE`): a win group is
    shown by `MSG_META_UPDATE_WINDOW` (`VisCompUpdateWindow` in
    `visComp.goc`: visible if the branch is usable and not minimized,
    attached and realizable, the application not detaching; built
    first, `MSG_GEN_GUP_ENSURE_UPDATE_WINDOW` up the tree), any other
    object is built into its visual parent in the generic order
    (`VisAddChildRelativeToGen`) and that parent's geometry marked
    invalid. Not usable unbuilds the branch; a win group that stays
    usable keeps its tree and a one-way link
    (`SA_TREE_BUILT_BUT_NOT_REALIZED`);
  - `VisClass`: `MSG_META_INITIALIZE` sets `VTF_IS_GEN` for a generic
    object, `MSG_VIS_OPEN`/`CLOSE` send the visibility notifications,
    `MSG_META_MUP_ALTER_FTVMC_EXCL` sends the model up the generic tree;
  - Port32:
    - `MSG_SPEC_GUP_QUERY` has `MSG_GEN_GUP_QUERY`'s parameters and
      return (`MSG_SPEC_P32_GUP_QUERY`), `MSG_SPEC_RESCAN_GEO_AND_UPDATE`
      the `VisOptFlags` (`MSG_SPEC_P32_RESCAN_GEO_AND_UPDATE`),
      `MSG_GEN_GUP_ENSURE_UPDATE_WINDOW` returns its carry
      (`MSG_GEN_P32_GUP_ENSURE_UPDATE_WINDOW`); the aliases are in
      `CInclude/Internal/specC.goh`;
    - a moniker's source is a `VisMonikerSource` (an optr): a pointer
      for `VMST_FPTR`, `ConstructOptr(handle, offset)` for `VMST_HPTR`;
    - `MSG_GEN_SET_WIN_POSITION`/`_SIZE` take the mode and type in one
      word, as the asm's `dx` (`@ifdef GEOS_PORT32` in `genC.goh`);
    - `GenFindObjectInTree(startObject, childTable)` returns the optr;
    - `UWF_FROM_WINDOWS_LIST` is in `metaC.goh` (the `UWF_*` lost their
      stray semicolons);
    - `VisCompClass` uses `GenClass` (`@uses` under `GEOS_PORT32` in
      `vCompC.goh`), so it may handle its messages;
    - the state walks of the generic branch (`VisGetGenBranchInfo`)
      stop at a parent of another thread;
    - the moniker of `VisCreateMonikerChunk` is copied directly (the
      block is the caller's thread's), not by
      `MSG_PROCESS_COPY_CHUNK_OVER`;
  - goc: no warning for an `@alias` outside a class (`Tools/goc`); the
    vardata relocations of `HINT_SHORT_LONG_TOUCH` name their fields
    (`genC.goh`; offsetof of a number is no C).
- **The system, screens and fields** (`Gen/genSystem.goc`,
  `Gen/genScreen.goc`, `Gen/genField.goc` after `genSystem.asm`,
  `genScreen.asm`, `genField.asm`):
  - `GenSystemClass`: the one system object, made by
    `UserCreateSystemObject(block)` (the part of the asm's `UserAttach`
    that made it; `gSysC.goh`, Port32 internal until the UI is a
    process) with the specific UI of `UserGetSpecificUI`, usable and
    enabled without a parent. `UserCallSystem(msg, params, size, reply,
    replySize)` calls it (`genC.goh`), `MSG_GEN_CALL_SYSTEM` and
    `TO_SYS_*` go to it. The default screen and field, the screens as
    a composite of their own (`GSYI_screenComp`, generic upward links),
    `MSG_GEN_SYSTEM_FOREACH_FIELD` with a C callback
    (`Boolean callback(optr field, word data)`, the field it stopped at
    returned), the pointer image, the detach: the fields first, then
    (when the UI is a process) the UI process, the caller acked last;
  - `GenScreenClass` (the new `CInclude/Objects/gScrnC.goh`): its video
    driver (0: the default one); the first screen sets the UI's display
    type (`UserGetDisplayType`), changed by `[ui] tinyScreen` and
    `tvMode`, and `FakeScreen`'s page size `[ui] xScreenSize`,
    `yScreenSize` (not with `[system] continueSetup`); without a video
    driver `SysShutdown(SST_DIRTY)` with the asm's message;
  - `GenFieldClass`: initialized targetable and with
    `ATTR_GEN_INIT_FILE_KEY`; its attach loads the options (interface
    and launch levels, launch model and options, interface options of
    its category, default `uiFeatures`; `UserGetDefaultUILevel`,
    `UserGetDefaultLaunchLevel`, `UserGetLaunchModel`,
    `UserGetLaunchOptions`, `UserGetInterfaceOptions`), becomes the
    system's first child and saves the default launcher's token
    (`[<category>] defaultLauncher` in `SP_APPLICATION` or
    `SP_SYS_APPLICATION`); applications starting (busy on the system),
    the lists of processes (`GeodeHandle`s) and applications (`optr`s)
    in chunks at the CompChildFlags' place, the process given to the
    UI, a process exiting; no focus in the field (a launcher needed,
    `GFI_notificationDestination` told, else lowered); the detach
    (after the applications that are starting; the specific UI's part,
    the system's exclusives given up, `MSG_META_DETACH` to each
    application's process, waiting for the processes; then not usable,
    out of the system, notified); `quitOnClose` through `SysShutdown`'s
    shutdown control;
  - Port32: the screen and the field take their specific UI as the
    application does (`UserGetSpecificUI`), not from
    `MSG_SPEC_GUP_QUERY` to the system (`GenReturnParams` hold no
    32-bit handle); `MSG_GEN_SYSTEM_SET_SPECIFIC_UI`,
    `_SET_DEFAULT_SCREEN`, `_ADD_SCREEN_CHILD`, `_REMOVE_SCREEN_CHILD`,
    `MSG_GEN_FIELD_SET_VIS_PARENT` and
    `MSG_GEN_FIELD_SHUTDOWN_CONTROL_RESPONSE` have the asm's parameters
    (`@ifdef GEOS_PORT32` in `gSysC.goh`, `gFieldC.goh`);
    `ObjAckDetach` is `ObjEnableDetach`;
  - fixed with them: `MSG_GEN_LOAD_OPTIONS` and `MSG_GEN_SAVE_OPTIONS`
    get a pointer to the `GenOptionsParams`, as their prototype says
    (`GenClass` passed the structure).
- **The process and the application's life** (`Proc/procClass.goc`
  after `procClass.asm`; `Gen/genAppAttDet.goc`,
  `genAppCommonIACP.goc`, `genAppMisc.goc` after their asm files):
  - `GenProcessClass` undo (`Proc/procUndo.goc`): per process an
    LMem block of chains (`START`/`REDO` token, the actions, `END`
    token) in a private word of the geode (`GeodePrivAlloc` at the
    library's attach); the actions' data in the undo file (the
    clipboard file). Start, end, abort and flush chains, ignore and
    accept actions, contexts; playback sends `MSG_META_UNDO` for each
    action of the last chain while a redo chain takes the actions
    the objects add. The undo state goes to
    `GAGCNLT_EDIT_CONTROL_NOTIFY_UNDO_STATE_CHANGE` through
    `MSG_GEN_PROCESS_SEND_TO_APP_GCN_LIST`. The undo block is freed at
    `MSG_GEN_PROCESS_FINAL_DETACH`.
  - `GenProcessClass`: `MSG_META_ATTACH` with the AppLaunchBlock (the
    system busy meanwhile, `SP_TOP` the path), `MSG_META_APP_STARTUP` to
    the application object, then the mode message
    (`MSG_GEN_PROCESS_OPEN_APPLICATION`, `_OPEN_ENGINE`, a custom one)
    with the AppAttachFlags, the AppLaunchBlock freed,
    `MSG_NOTIFY_APP_STARTED` on `GCNSLT_APPLICATION`;
    `OPEN_APPLICATION` attaches the application object. The detach:
    `MSG_META_DETACH` detaches the application object, its ack brings
    the CLOSE message (application mode; an extra state block it
    returns is freed), `MSG_GEN_APPLICATION_CLOSE_COMPLETE`; the
    application, with nothing to stay for, asks for
    `MSG_GEN_PROCESS_REAL_DETACH` (the CLOSE message of the engine or
    custom mode, `MSG_META_APP_SHUTDOWN` to the application), its
    `MSG_META_SHUTDOWN_ACK` gives the input to the process and, after
    the input queue, `MSG_GEN_PROCESS_FINAL_DETACH`: `ProcessClass`
    ends the process and acks. The quit levels (`MSG_META_QUIT`,
    `MSG_META_QUIT_ACK`: before the UI, the UI, after the UI, the
    detach, after it; an abort before the detach ends the quit);
  - `GenApplicationClass`: the startup (the reference and launch flags
    from the AppLaunchBlock, `AS_QUITTING` until attached, single
    instance unless multi-launchable, the one-way link to the field and
    `MSG_GEN_FIELD_ADD_GEN_APPLICATION`, the `MGCNLT_APP_STARTUP` list),
    the attach (usable, the branch shrunk first, the Save Options
    trigger, the specific UI, the options, the active list, the
    windows, `MSG_GEN_BRING_TO_TOP` unless `ALF_DO_NOT_OPEN_ON_TOP`,
    busy until the queue is through, `MSG_GEN_APPLICATION_OPEN_COMPLETE`),
    the detach (the specific UI told, the windows, the active list
    acked, the queue), the close, `MSG_GEN_APPLICATION_APP_MODE_COMPLETE`
    (an application open for IACP only quits), the shutdown (the
    startup list, the exclusives given up, off the field, the link
    cut), the quit (`MSG_META_QUIT`: input ignored, the process's quit
    levels; the windows quit, then the active list; the last chance to
    abort), the state and the mode message;
  - Port32: `MSG_META_ATTACH` of the process is
    `MSG_META_ATTACH_PROCESS` (the 32-bit AppLaunchBlock handle comes as
    two words); without one the process makes an empty one. The asm
    hid the ack optr of a detach in the registers of the messages that
    followed it; the process keeps it (with the detach in progress) in
    its geode private data (`genProcessPrivOffset`, `GeodePrivAlloc` in
    the library entry). A detach while one is in progress takes over
    when the first had nobody to ack (a quit), else is acked at once,
    as is one while the application is not usable. Without a field in
    the AppLaunchBlock the application goes on the system's default
    field (the asm asked the specific UI's system). The application
    object is the IACP server of the application's token and of
    `ATTR_GEN_APPLICATION_ADDITIONAL_TOKENS` (`genAppCommonIACP.asm`):
    `MSG_GEN_APPLICATION_IACP_REGISTER(mode)` has the `IACPServerMode`
    as its parameter (CL in the asm, missing in the C prototype); its
    connections with their mode in `GAI_iacpConnects`; a new
    connection with a launch block for application mode opens it for
    the user and its document (`MSG_GEN_DOCUMENT_GROUP_OPEN_DOC` down
    the model hierarchy), kept in `TEMP_GEN_APPLICATION_SAVED_ALB`
    while it detaches (Lazarus); it goes once it is not usable and has
    no connections;
  - the kernel: a geode's parent process is the process that loaded
    it; when a process exits its parent gets
    `MSG_PROCESS_NOTIFY_PROCESS_EXIT` (process, exit code), as from the
    asm's `KillProcess`.
- **The UI's process** (`User/userMain.goc`, `userScreen.goc`,
  `userUtils.goc`, `UI/uiMain.goc` after `userMain.asm`,
  `userScreen.asm`, `userUtils.asm`, `uiMain.ui`): `ui.geo` is an
  application, a library and a process (`UserClass`, a
  `GenProcessClass`), as in DOS16:
  - the attach (`UserAttach`): the UI's priority, the flow object
    (`uiFlowObj`) with the input manager's and the window system's
    events, the specific UI, the system object, the screens
    (`UserMakeScreens`: `[ui] numberOfScreens`, one at most as in the
    asm, on the extended video driver of `[screen 0]`
    (`UserLoadExtendedDriver`), the default video driver; the specific
    UI registers the screen's root window (`UserScreenRegister`), the
    pointer goes on it), the input map; then the UI's application
    `UIApp` opens below the default screen with a field of its own (its
    notifications to the UI's process), the mouse driver of `[mouse]`
    and `[secondMouse]`, the system field `SystemField0`
    (`UserMakeScreenFields`), the default field, and the applications
    of `[ui] execOnStartup` and `execOnStartupBG`;
  - pen mode: with `SysGetPenMode`, the UI loads the handwriting
    recognition library of `[ui] hwr` (`palm.geo`, `palmec.geo` in EC)
    from `SP_SYSTEM` and calls `ImStartPenMode`. Without that library,
    GEOS runs on with ink and no recognition;
  - loading applications: `UserLoadApplication` (the AppLaunchBlock
    prepared and given to the UI, the field told first, the file as a
    full path or in `SP_APPLICATION`, then `SP_SYS_APPLICATION`, the
    desk accessory flag, the acknowledgement; or left to the UI's
    process with `ALF_SEND_LAUNCH_REQUEST_TO_UI_TO_HANDLE`),
    `UserAllocObjBlock`;
  - the exit of an application's process: the UI, its parent, tells
    the fields and `GCNSLT_APPLICATION` (`UserNotifyProcessExit`);
  - the detach (`UserDetach`, from `SysShutdown`): the system object
    detaches the fields with their applications, then the UI's process
    as an application (`UIApp` detached, its final detach acks the
    system); the system's ack ends the UI (`UserAck`: the screens, the
    input grabs and the specific UI let go, `ProcessClass` ends the
    process and acks the caller);
  - Port32: `ui.geo` is the system's UI when the kernel loads it
    (`BootLoadUI`, `SGIT_UI_PROCESS`). Loaded as a library of another
    geode, as the tests of its parts do, its process ends at once and
    it is a library only. Without a field in the AppLaunchBlock an
    application goes on the system's default field (the asm asked the
    specific UI's system). The acknowledgement of a load has the
    parameters of `MSG_GEN_FIELD_RESTORE_APP_ACK` (geode, error: 0 when
    loaded, ID). Screen 0 without a driver in the init file takes the
    default video driver, else the host's display driver
    (`hostvid.geo`), for the loader's detected "simple graphics mode".
    `UserClass`'s messages have the asm's parameters
    (`CInclude/Internal/uProcC.goh`, `@ifdef GEOS_PORT32`); the
    `GLE_OK` of the kernel and `ALF_NO_ACTIVATION_DIALOG` are in
    `uiInt.goh`;
  - fixed with it: `GenCheckIfFullyUsable` and `GenCheckIfFullyEnabled`
    stop at the system object, as in the asm (the screens and fields
    are usable below it).
- **The UI's application** (`Gen/genAppMisc.goc`, `UIApplicationClass`
  after `genAppMisc.asm` and `genAppCommonIACP.asm`): `UIApp`'s geode
  has the system object as its parent object, so a system modal dialog
  of the UI (the dialog of a full disk) gets the system's focus through
  the UI's application, and its first trigger the focus ring; a focus
  below the application gets its focus; keys that come up to it are
  eaten but F1; with no focus below it any more it lets go of its own
  and the system finds one. Not yet: the hard icon bar's keyboard,
  the mouse and ink messages ignored after the specific UI is freed
  on a shutdown. ctest `library.ui.boot` (step 208) checks the focus
  path system, UI application, dialog, trigger.
- **The sounds** (`User/userUtils.goc` and `User/userMain.goc`, after
  their asm files): the UI loads `sound.geo` from SYSTEM at its attach
  (`MSG_USER_UPDATE_SOUND_PARAMS`, sent again when `[ui] sound` or
  `[ui] soundMask` change) and calls its routines by their entry
  numbers (`sound32.gp`), as the UI does not import it.
  `UserStandardSound` plays the seven standard sounds (error, warning,
  notify, no input, key click, alarm, no help: the asm's songs, one
  voice each, allocated on first use and owned by the UI) and the
  custom ones (`SST_CUSTOM_SOUND`, `SST_CUSTOM_NOTE`,
  `SST_CUSTOM_BUFFER`, the buffer copied into a block of the UI that
  goes when played); it returns the count of a standard sound, which
  `UserStopStandardSound` takes to stop just that one.
  `MSG_USER_FREE_SOUND_HANDLE` frees a finished sound with
  `EOSF_DESTROY` by its type (the sound library sends it). The callers
  of the asm beep again: input nobody takes (`FlowClass`, the
  application's unwanted keys, the view's unused key presses at most
  every two seconds), a disabled button's mnemonic and accelerator,
  the standard dialogs' errors and warnings, the dialog of a full
  disk, the key click. Port32: `UserStandardSound` is a C routine with
  the type's arguments after it (`ui.goh`: the asm's register routine
  and its C stub in one); the library stays loaded while `[ui] sound`
  is false, so that `SST_IGNORE_SOUND_OFF` is heard (the asm freed it
  and called it anyway); the UI frees the standard sounds and the
  library when it ends, as the kernel does not free what a geode used
  while it ran; an enabled button's accelerator is left to `GenClass`
  as in the asm (the C button said it handled it). ctest
  `library.ui.boot` (step 300 of `uiboot`) plays them on the sound
  library's test driver;
- **Interactions, displays, primaries** (`Gen/genInteraction.goc`,
  `genDisplay.goc`, `genPrimary.goc` after `genInteraction.asm`,
  `genDisplay.asm`, `genPrimary.asm`): `GenInteractionClass` (type and
  visibility at their defaults when made at run time, attributes, a
  modal and system modal one is a fatal error
  `INTERACTION_CANNOT_BE_MODAL_AND_SYS_MODAL`, discarding disabled by
  `TEMP_INTERACTION_DISCARD_INFO`, `GenInteractionDiscardInfo` in
  `gInterC.h`); `GenDisplayClass` (user dismissable and targetable,
  on the application's `GAGCNLT_WINDOWS` list when usable, minimized as
  `ATTR_GEN_DISPLAY_MINIMIZED_STATE`, maximized by its display group;
  full sized and overlapping passed to the specific part);
  `GenPrimaryClass` (maximized as `ATTR_GEN_DISPLAY_MAXIMIZED_STATE`,
  the long term moniker kept until the specific part takes it;
  `MSG_GEN_PRIMARY_REPLACE_LONG_TERM_MONIKER` takes a
  `VisMonikerSource`); `GenDisplayGroupClass` (`genDisplayControl.goc`
  after `genDisplayControl.asm`: targetable, resolves to
  `SPIR_BUILD_DISPLAY_CONTROL`; full sized unless
  `HINT_DISPLAY_GROUP_NO_FULL_SIZED`, the overlapping state kept as
  vardata; full sized, overlapping and tiling passed to the specific
  part when it is built and usable). Each resolves to its specific UI's
  build routine.
- **Item groups** (`Gen/genItemGroup.goc`, `genItem.goc`,
  `genBooleanGroup.goc`, `genBoolean.goc` after the asm of the same
  names): `GenItemGroupClass` (none, one or several selected, several
  in a chunk that `GIGI_selection` names; indeterminate and modified;
  a set message clears modified and tells the specific UI of the items
  whose state changed; set item state, the extended selection of a
  drag, the unique identifier, the moniker selection, the options as an
  integer or `ATTR_GEN_ITEM_GROUP_INIT_FILE_BOOLEAN`), `GenItemClass`,
  `GenBooleanGroupClass` (each boolean a bit of the words of selected,
  indeterminate and modified booleans) and `GenBooleanClass`. The apply
  and status messages go out through `MSG_GEN_OUTPUT_ACTION` with the
  prototype's parameters (`GEN_ITEM_GROUP_APPLY_MSG`: selection, count,
  state flags; `GEN_BOOLEAN_GROUP_APPLY_MSG`: selected, indeterminate,
  modified or changed). Port32 forms in `CInclude/Internal/specC.goh`:
  - `MSG_SPEC_P32_UPDATE_SPECIFIC_OBJECT(changedBooleans, numItems,
    items)`: the asm passed a block of identifiers (an item group) or
    the changed booleans in cx (a boolean group); the identifiers are
    good for the call;
  - `MSG_GEN_ITEM_GROUP_P32_SCAN_ITEMS` and
    `MSG_GEN_BOOLEAN_GROUP_P32_SCAN_BOOLEANS(GenScanItemsReturn *,
    flags, initialItem, scanAmount)`: TRUE (the asm's carry) if a
    usable and enabled item was found, the item (a dynamic list: the
    position, the first and last items) in the structure; the caller
    sets `GSIR_flags`, a dynamic list turns `GSIF_FORWARD` round there
    at an end of the list (the asm returned it in cl);
  - `MSG_GEN_ITEM_GROUP_UPDATE_EXTENDED_SELECTION`: `ExtSelFlags`
    (`ESF_*`) in the low byte of its flags, the flags passed to the set
    message in the high byte; the set message takes the identifier and
    a word (the passed flags, the high byte non-zero to select),
    `GEN_ITEM_GROUP_SET_EXT_SEL_MSG`;
  - the parameter `message` of `MSG_GEN_ITEM_GROUP_SET_APPLY_MSG` and
    `MSG_GEN_BOOLEAN_GROUP_SET_APPLY_MSG` is `applyMsg` (a method's
    `message` is the message).
- **The dynamic list** (`Gen/genDynamicList.goc` after
  `genDynamicList.asm`): `GenDynamicListClass` makes its items itself
  (the item class, not dirty, not saved), as many as the specific UI
  shows (`MSG_GEN_DYNAMIC_LIST_NUM_VISIBLE_ITEMS_CHANGED`; all of them
  for a list that does not scroll); an item past `GDLI_numItems` is
  not usable. A new item is not interactable until the application
  answers `GDLI_queryMsg` (sent through `MSG_GEN_OUTPUT_ACTION`, after
  the queue) with `MSG_GEN_DYNAMIC_LIST_REPLACE_ITEM_MONIKER` (`_TEXT`,
  `_MONIKER_OPTR`). Scrolling (`MSG_GEN_DYNAMIC_LIST_TOP_ITEM_CHANGED`)
  moves the monikers and enabled states of the items still shown and
  renumbers the items, only the new ones are asked for; items added or
  removed move the monikers after them and the selections. The scan
  goes on past the items shown in the whole list and makes the item
  found visible; the extended selection runs over all the numbers.
  Port32: `MSG_GEN_DYNAMIC_LIST_NUM_VISIBLE_ITEMS_CHANGED` takes
  `noInit` (dx in the asm: the caller validates the new items), the
  source of `MSG_GEN_DYNAMIC_LIST_REPLACE_ITEM_MONIKER` is a
  `VisMonikerSource` (`gDListC.goh`).
- **The text** (`Gen/genTextEdit.goc` after `genTextEdit.asm`):
  `GenTextClass` is a `VisText` once built (`SPIR_BUILD_TEXT`); its
  text chunk, maximum length and attributes are the generic ones. It
  keeps the indeterminate and modified state, sends its status message
  (`ATTR_GEN_TEXT_STATUS_MSG`) when asked and its apply message on
  `MSG_GEN_APPLY` when modified, both with the state flags
  (`GEN_TEXT_APPLY_MSG`), reads and writes its text as an option, and
  copies its text with `MSG_GEN_COPY_TREE`. A generic object only takes
  the target if it is `GA_TARGETABLE`, so a plain text field has the
  focus (and its cursor) but not the target. Port32:
  `MSG_GEN_TEXT_SET_APPLY_MSG`'s parameter is `applyMsg` in
  `gTextC.goh` (`message` is every method's own).
  Motif's `OLTextClass` (`CGadget/copenTextBuild.goc`,
  `copenTextCommon.goc`, `CSpec/cspecText.goc`,
  `Internal/SpecUI/olTextClass.goh`) is a subclass of `VisTextClass`,
  so `motif.geo` imports the text library (`library text` in
  `motif32.gp`; a program that registers Motif's image registers the
  text library's too). Growing, it takes over the generic text chunk,
  the character and paragraph attributes
  (`ATTR_GEN_TEXT_DEFAULT_CHAR_ATTR` and the others) and the text's
  variable data; a text that is not read-only is editable and
  selectable, in an inset frame on the light color with a margin of
  two. Building, it reads its hints (the filter classes, the wash
  color, the frame, the cursor's place, `HINT_DEFAULT_FOCUS`); with a
  moniker it goes into a `GenInteraction` made for it
  (`OpenCreateNewParentObject`), which shows the moniker beside the
  text, lined up with its first line (`MSG_GET_FIRST_MKR_POS`), and is
  enabled with it. Its size: one line is as high as its line, an
  editable one 220 wide (200 on a narrow screen) unless it expands, one
  to show as wide as its text; several lines expand to their parent's
  width and are as high as their text, an editable one four lines at
  least, always whole lines; the size hints count the margins in
  (`MSG_SPEC_GET_EXTRA_SIZE`). A height that changes with the text
  asks for the geometry again. Keys: Enter in one line activates it
  (the status message, then the apply message by the queue unless its
  dialog is delayed) and goes on to the parent with Tab
  (`GTA_USE_TAB_FOR_NAVIGATION`), as every key of a text that is not
  editable. The first change by the user makes the generic object
  modified and so applyable; not enabled, it gives up the focus and is
  neither editable nor selectable. `MSG_VIS_TEXT_UPDATE_GENERIC` writes
  the text's state back to the generic object.
  A text of several lines that gets less height than its text needs
  (or has `GTA_INIT_SCROLLING`) goes into a `GenView` of its own:
  `MSG_OL_PLACE_IN_VIEW` (by the queue, from
  `MSG_VIS_NOTIFY_GEOMETRY_VALID`) takes it out of its visual parent
  and builds it again; `CreateView` makes the view with a `GenContent`
  (`OpenBuildNewParentObject`, as a scrolling list), the text in the
  content with the margins of a text in a view, the view with the
  text's wash color, its line as increment, at most the text's old
  size and at least one line (`SetMinMaxSizeHints`), scrolling to the
  end unless `GTA_DONT_SCROLL_TO_CHANGES`. The view takes the focus and
  target for the text; page up and down scroll it. A text under a
  `GenView` cannot go into one: it takes the height of its text from
  then on (`TDSS_STAY_OUT_OF_VIEW`). uiboot steps 447 to 449.
  A one line text scrolls sideways (section 13z). Not yet: the pen's larger margins (the floating keyboard: section 13ar), the
  item group a text runs (`ATTR_GEN_TEXT_RUNS_ITEM_GROUP`). The font of
  editable text (`editableTextFontID`) is set by the font and size
  messages.
- **The gadget** (`Gen/genGadget.goc` after `genGadget.asm`):
  `GenGadgetClass` is the generic stand-in for an application's own
  visible object (`SPIR_BUILD_GADGET`). Motif's `OLGadgetClass` and,
  with `GGA_COMPOSITE`, `OLGadgetCompClass` (`CGadget/copenGadget.goc`,
  `CSpec/cspecGadget.goc`, `Internal/SpecUI/olGadgetClass.goh`) answer
  the display scheme (`VUQ_DISPLAY_SCHEME`); the composite is the
  visible parent of its generic children (`SGQT_BUILD_INFO`, unless a
  menu takes them), passes keys, the build flags and the applyable
  messages on and looks for the default focus among its children.
- **Dialogs a caller waits for** (`User/userDialog.goc` after
  `userDialog.asm`): `UserDoDialog` brings up a modal dialog
  (`GIA_INITIATED_VIA_USER_DO_DIALOG`) and returns its response.
  A thread with an event queue does not block: it dispatches its queue
  itself until the dialog is complete, letting through what belongs to
  the dialog (its block, the application object, the flow and system
  objects on the UI thread, objects the application calls always
  interactable, and a few messages to the thread itself) and keeping
  the rest in a queue of its own that goes back to the front
  afterwards; `MSG_META_DETACH` ends the dialog. A thread without a
  queue blocks on a semaphore. Motif's side is in `CWin/cwinPopup.goc`
  (`MSG_GEN_INTERACTION_INITIATE_BLOCKING_THREAD_ON_RESPONSE`,
  `..._RELEASE_BLOCKED_THREAD_WITH_RESPONSE`, the list
  `GAGCNLT_USER_DO_DIALOGS`) and `cwinDialog.goc`: every interaction
  command but help is the response (a dismiss that completes an
  interaction is not), or goes to the action of
  `TEMP_GEN_INTERACTION_WITH_ACTION_RESPONSE`. `UserCreateDialog`
  copies a template's block (`MSG_GEN_APPLICATION_BUILD_DIALOG_FROM_
  TEMPLATE`: the copy the application's child, usable),
  `UserDestroyDialog` frees it. Port32: an event that waits is posted
  as it is (events hold their parameters);
  `MSG_GEN_INTERACTION_RELEASE_BLOCKED_THREAD_WITH_RESPONSE` takes a
  pointer to the response. `UserStandardDialog` and
  `UserStandardDialogOptr` have the application build one of the
  specific UI's standard dialogs
  (`MSG_GEN_APPLICATION_BUILD_STANDARD_DIALOG`), wait for it and destroy
  it. Motif's side is `CUtils/copenAppMisc.goc` (after
  `copenAppMisc.asm`, with `cspecFile.ui`): the template `StandardDialogUI` (uic -g of `cspecFile.ui`, by way of
  `cspecCUAS.ui`) copied per
  dialog, the picture of its type (the monikers of `cspecCUAS.ui`'s
  picture resources, by uic -g: `cspecCUAS.goh`), the interaction type, the response triggers
  of a `GIT_MULTIPLE_RESPONSE` dialog, the text with its two arguments;
  and the dialogs nobody waits for
  (`MSG_GEN_APPLICATION_DO_STANDARD_DIALOG`, `..._TIMED_DIALOG`: the
  response is sent to an object). Port32: the C message to build has
  no help context, so who builds adds `ATTR_GEN_HELP_CONTEXT`; a
  trigger table holds optrs and so cannot be constant data. Not yet:
  the transparent launch model.
- **The glyph** (`Gen/genGlyphDisplay.goc` after `genGlyphDisplay.asm`):
  `GenGlyphClass` only shows its moniker; the specific UI builds it
  (`SPIR_BUILD_GLYPH_DISPLAY`). Motif's `OLGlyphDisplayClass`
  (`CGadget/copenGlyphDisplay.goc`, `CSpec/cspecGlyphDisplay.goc`,
  `Internal/SpecUI/olGlyphDisplayClass.goh`) is as large as the moniker,
  larger or smaller where the gadget hints allow
  (`HINT_EXPAND_WIDTH_TO_FIT_PARENT`, `HINT_EXPAND_HEIGHT_TO_FIT_PARENT`,
  `HINT_CAN_CLIP_MONIKER_WIDTH`, `HINT_CAN_CLIP_MONIKER_HEIGHT`), with
  the size hints applied; the moniker is drawn in black at the top left
  or centered (`HINT_CENTER_MONIKER`), not enabled on the light color
  in a 50% pattern. `HINT_GLYPH_SEPARATOR` makes it a line, black with a
  white one beside it, along the side it expands to, at least two
  pixels across.
- **Views** (`Gen/genView.goc`, `genContent.goc` after the asm of the
  same names): `GenViewClass` keeps the generic data of a view (origin,
  document bounds, increment, scale factor, background color, the
  attributes of the view and of each dimension, ink type, content);
  once built the specific part (`SPIR_BUILD_VIEW`, Motif's `OLPane`)
  scrolls and scales. Linked views (`GVI_horizLink`, `GVI_vertLink`: a
  circle) get a change as an event recorded with `@record`, sent round
  with `MSG_GEN_VIEW_SEND_TO_LINKS` (or only the vertical or horizontal
  link) and handled by each view with `MSG_GEN_VIEW_CALL_WITHOUT_LINKS`
  (dispatched with `MF_DISPATCH_DONT_FREE`) until it is back at the
  originator. `GenContentClass` resolves to `SPIR_BUILD_CONTENT` and
  gives its attributes to the specific part as
  `MSG_VIS_CONTENT_SET_ATTRS`. `gViewC.goh` relocates
  `ATTR_GEN_VIEW_INK_DESTINATION_INFO` by the field name (`IDIP_dest`).
  Not yet: the tracking of a `GVA_TRACK_SCROLLING` content
  (`GenSetupTrackingArgs`, `GenReturnTrackingArgs`), the specific part's
  `MSG_GEN_ADD_CHILD`/`_REMOVE_CHILD` before GenClass.
- **The value** (`Gen/genValue.goc` after `genValue.asm`):
  `GenValueClass`, a WWFixed between the minimum and the maximum less
  the range length (`HINT_VALUE_DISPLAYS_RANGE`: a scroller's visible
  part), stepped by the increment (metric formats by
  `ATTR_GEN_VALUE_METRIC_INCREMENT` or the nearest metric step;
  `HINT_VALUE_WRAP` goes round), as a ratio of the range, as text (an
  integer, a decimal, a percentage or a distance through
  `LocalFixedToAscii`/`LocalDistanceToAscii` and back), the options as
  text. The apply message (`GEN_VALUE_APPLY_MSG`: value, state flags)
  goes out on `MSG_GEN_APPLY` when modified, the status message
  (`ATTR_GEN_VALUE_STATUS_MSG`) when asked, both through
  `MSG_GEN_OUTPUT_ACTION`; what it looks like is the specific UI's
  (`SPIR_BUILD_VALUE`). `GVT_VALUE_AS_RATIO_OF_AVAILABLE_RANGE` is
  misspelled `GVI_...` in `gValueC.goh` and kept so. Not yet:
  `MSG_GEN_FIND_VIEW_RANGES`, `MSG_GEN_QUERY_VIEW_AREA` (the scrollers'
  place in a view).
- **Size specifications** (`Vis/visSpec.goc`, after
  `visSpecUtils.asm`): `VisConvertSpecVisSize` (pixels, percent of the
  field's or the screen's size, average and widest characters and
  lines of the font in the GState), `VisApplySizeHints` and its steps
  `VisSetupSizeArgs` (`SpecSizeArgs`: `HINT_MINIMUM_SIZE`, `_MAXIMUM_`,
  `_INITIAL_`, `_FIXED_` in pixels by
  `MSG_SPEC_CONVERT_DESIRED_SIZE_HINT`; `VGA_NO_SIZE_HINTS` remembers
  none), `VisApplyInitialSizeArgs`, `VisApplySizeArgsToWidth` and
  `_Height` (`visC.goh`); `VisClass` answers
  `MSG_SPEC_GET_EXTRA_SIZE`, `MSG_SPEC_CONVERT_SIZE` and
  `MSG_SPEC_CONVERT_DESIRED_SIZE_HINT`. `VisIfFlagSetCallGenChildren`
  is exported for the specific UI.
- **The paths of a generic object** (`Gen/genPathUtils.goc`, after
  `genPathUtils.asm`): `MSG_GEN_PATH_SET`, `_GET`, `_GET_DISK_HANDLE`
  and the `GenPath...` routines for paths under vardata types of the
  object's own (`genC.goh`; they take the optr and the two vardata
  types).
  - A path is a `GenFilePath` (disk handle or `StandardPath`, and the
    path from there). The disk is kept beside it as `DiskSave` wrote
    it; an unrelocated path has its disk restored when it is next used.
  - `MSG_GEN_PATH_GET` returns a `MemHandle` under Port32, because the
    reply buffer is the sender's and a handle is wider than a Boolean:
    non-zero for an error with a buffer, the new block without one
    (`MSG_GEN_PATH_GET_BLOCK`).
  - `DiskRestore`'s callback has no context, so the saved disk is
    restored from a copy on the stack with the object before it. The
    object is asked for the disk
    (`MSG_META_GEN_PATH_RESTORE_DISK_PROMPT`); `GenClass` puts up a
    standard dialog. `UserDiskRestore(savedData, &disk)` does the same
    without an object (its second parameter is a `DiskHandle *`).
  - The strings are the UI library's `Strings` resource.
- **`GenFileSelectorClass`** (`Gen/genFileSelector.goc`): criteria,
  attributes, the match attributes in the vardata (mask, token,
  creator, file and geode attributes), the selection, the full
  selection path and the destination path. The listing is the
  specific UI's.
  - A token's four characters are the bytes of the dword in memory
    order (`SET_TOKEN_CHARS`).
  - A getter of an attribute that is not there returns zeroes (the asm:
    whatever was on the stack), but for the file attributes, which
    default to no system and no hidden files.
  - A disk handle fits the high word of the dword
    `MSG_GEN_FILE_SELECTOR_GET_FULL_SELECTION_PATH` returns: disk
    handles are small numbers (section 13f).
  - `MSG_GEN_FILE_SELECTOR_GET_DESTINATION_PATH` does not write past a
    buffer that is one byte short (the asm did).
  - `library.ui.boot` step 67 checks both on an object that is not
    built.
- **`GenControlClass`** (`Gen/genControl.goc`): the base of the
  controllers. A subclass describes itself in
  `MSG_GEN_CONTROL_GET_INFO`; the class copies the resource of the
  normal UI when it is built and the one of the tools on
  `MSG_GEN_CONTROL_GENERATE_TOOLBOX_UI`, destroys the objects of the
  features that are off and adds the children listed. The features are
  the defaults changed by the user (`HINT_GEN_CONTROL_USER_MODIFIED_UI`,
  in the .ini file under `GCBI_initFileKey`) and the application
  (required, prohibited, scalable UI). A controller is on its GCN
  lists while a part of it is interactable; a notification of one of
  its types enables it (a data block) or disables it and has it update
  its UI (`MSG_GEN_CONTROL_UPDATE_UI`).
  - The tables of `GenControlBuildInfo` are pointers with counts, as
    in the C header of DOS16; the tool lists are fields of their own
    (the asm indexes them by a fixed offset from the normal ones).
  - `MSG_GEN_CONTROL_GET_NORMAL_FEATURES` and
    `..._GET_TOOLBOX_FEATURES` fill the `GenControlGetFeaturesReturn`
    passed (DOS16: four registers).
  - `GenControlSendToOutput(controller, msg, params, size, class)` and
    `GenControlOutputAction(...)` replace the four routines
    `GenControlSendToOutputRegs`, `...Stack`,
    `GenControlOutputActionRegs`, `...Stack`: the parameters are a
    structure as for `CObjMessageP`; class 0 is no class.
    `GenControlOutputActionEvent(controller, event)` takes an action
    the caller recorded (`@record class::MSG(...)`, which packs the
    parameters as the handler takes them, as a structure of the
    declaration's parameters would need to be written by hand).
  - The category of the options is asked with
    `MSG_META_GET_INI_CATEGORY` (`UserGetInitFileCategory` is its
    short cut for applications with one category).
  - `[ui] unbuildControllers` is not read:
    `MSG_GEN_CONTROL_UNBUILD_NORMAL_UI_IF_POSSIBLE` does nothing, as
    with the default of DOS16.
  - Scalable UI (`HINT_GEN_CONTROL_SCALABLE_UI_DATA`) asks the
    application for its features, which it does not answer yet
    (`MSG_GEN_APPLICATION_GET_APP_FEATURES`).
  - `library.ui.boot` steps 74 to 78: a controller with two features
    and a tool in a dialog (built, notified, a feature removed and
    added, the tools, the output, unbuilt).
- **`GenToolGroupClass`** (`Gen/genToolGroup.goc`): the place of a
  controller's tools: built, it has `GTGI_controller` generate them
  below it; `MSG_GEN_TOOL_GROUP_SET_HIGHLIGHT` outlines it and makes a
  press on it select the group (for the tool control, not yet ported).
  As the asm. A controller removes all the children of the object its
  tools are in, so a tool group holds nothing else. `library.ui.boot`
  step 79.
- **The generic document classes** (`Gen/genUIDocumentControl.goc`:
  `GenDocumentControlClass`; `Gen/genAppDocumentControl.goc`:
  `GenDocumentGroupClass`; `Gen/genDocument.goc`: `GenDocumentClass`):
  the variant superclass (`SPIR_BUILD_UI_DOCUMENT_CONTROL`,
  `..._APP_DOCUMENT_CONTROL`, `..._DOCUMENT`), a path that starts as
  the document directory, the list of the removable disks. As the asm;
  all the rest is the specific UI's: the control's is ported (below),
  the group's and the document's not yet.
- **`OLDocumentControlClass`** (`CMain/cmainUIDocumentControl.goc`,
  after `cmainUIDocumentControl.asm`; the objects are the `.ui`'s
  `OLDocumentControlUI`, `OLDocumentControlToolboxUI`, `ControlStrings`
  and tool pictures, through `uic -g`, section 6.2): Motif's
  part of a `GenDocumentControl`, a controller whose normal UI is the
  File menu's entries (New/Open, Close, Save, Save As, the Backup and
  Other sub menus) and whose tools are the buttons for them. They are
  enabled by the target document's state (`GWNT_DOCUMENT_CHANGE`,
  `GenerateEnabledFlags`). The control has the model exclusive and
  passes what is for the model on to `GDCI_documentGroup` (attach,
  detach, shutdown and quit with their acknowledgements too);
  `[ui] docControlOptions`, `docControlFSLevel` and `backupDir` are
  read with the field's options. The parameter of the Close entry is
  the connection alone. `library.ui.boot` steps 80 and 81; comparison
  variant 11 (the File menu) is equal to the original.
  - **Its dialogs** (`CMain/cmainUIDocOperations.goc`, after
    `cmainUIDocOperations.asm`; the `.ui`'s `DocumentDialogUI`,
    `DocumentOpenUI`, `DocumentUseTemplateUI`, `DocumentSaveAsUI`,
    `DocumentCopyToUI`, `DocumentMoveToUI`, `DocumentTypeUI`,
    `DocumentPasswordUI` and `DocumentStringsUI`): the main dialog
    (New, Open, Template ...), open, use template, save as, copy to,
    move to, the document's type and password. A dialog is a copy of
    its resource (`OLDCBringUpSummons`), set up for the user's level
    and the control's attributes, with the control as its block's
    output; the application's group for the task is put into it; the
    next dialog or `OLDCRemoveSummons` destroys it. The file selector
    shows the control's kind of document (`SetupFileSelector`), in its
    simple or full form (`MSG_OLDC_*_SIMPLE`, `..._ADVANCED`); a file
    taken goes to the document group (`..._OPEN_DOC`), a name entered
    to the target document (`MSG_GEN_DOCUMENT_SAVE_AS`, `..._COPY_TO`,
    `..._MOVE_TO`, `..._CHANGE_TYPE`, `..._CHANGE_PASSWORD`).
    - The asm addressed every dialog by the chunk of `FileNewSummons`
      (the first chunk of each resource); here the instance has the
      chunk of the dialog that is up (`OLDCI_summonsChunk`).
    - The messages of the file selectors are declared with the
      selector's prototype, `MSG_OLDC_TYPE_USER_CHANGE` with the
      selection.
    - `library.ui.boot` steps 82 to 90 bring each up in turn.
    - Not yet: the note that a read-only document is saved under
      another name (its strings come with `OLDocumentClass`); the
      variants that are not Motif's (`_DUI`, a custom document path,
      the design assistant).
- **`OLDocumentGroupClass`** (`CMain/cmainAppDocumentControl.goc`,
  after `cmainAppDocumentControl.asm`; `OLBuildAppDocumentControl`):
  Motif's part of a `GenDocumentGroup`, in the application's thread.
  It makes a document object for `..._NEW_DOC` and `..._OPEN_DOC`
  (`CreateDocObject`: of `GDGI_documentClass`, or a copy of the
  resource of `GDGI_genDocument`), unless a document has the file open
  already (`..._SEARCH_FOR_DOC`, by the id of the file), and frees it
  again (`MSG_OLDG_REMOVE_DOC`). It is the model node of the documents
  (`OLDGI_modelExcl`; classed events `TO_MODEL` go to the document that
  has it), passes attach, detach and shutdown on to them, and closes
  them one after the other when the application quits
  (`MSG_META_QUIT`; the control gets `MSG_META_QUIT_ACK`). What it is
  asked about the control (token, creator, attributes, template
  directory) it asks `GDGI_documentControl`.
  - While quitting `OLDGI_quitObj` is the group itself once no document
    is left (the asm kept the link to the parent there).
  - `MSG_PRINT_GET_DOC_NAME` answers with
    `MSG_PRINT_CONTROL_SET_DOC_NAME` (the asm's message came in `bp`,
    which the C prototype has not).
  - `library.ui.boot` step 91.
- **`OLDocumentClass`** (`CMain/cmainDocumentCommon.goc`,
  `cmainDocDialog.goc`, `cmainDocPhysical.goc`, `cmainDocumentNew.goc`,
  `cmainDocumentMisc.goc`, beside the asm of the same names;
  `OLBuildDocument`; shared declarations in `cmainDocument.goh`):
  Motif's part of a `GenDocument`: the document with its file. So far
  new, open, save, update, auto save, close, attach from state, detach,
  shutdown, the connections of IACP clients; save as (and as a
  template), revert (to the last save, to the last auto save), import
  and export (`cmainDocumentMisc.goc`); user notes, rename, type,
  password, quick backup and its recovery, the empty and the default
  document, copy to and move to (`cmainDocObscure.goc`); the dialog
  of a full disk (`cmainDocLowDisk.goc`, below).
  - `MSG_OL_DOCUMENT_CONTINUE_RENAME(newName)`,
    `..._CONTINUE_CHANGE_TYPE(type)` and `..._CONTINUE_MOVE_TO(params)`
    have their parameters in `olDocumentClass.goh` (the asm passed them
    in `cx` and on the stack without a C prototype).
  - `FileCopy(NULL, dest, (DiskHandle) fileHandle, destDisk)` copies an
    open file from its start, as the asm's `FileCopy` with `ds` = 0 and
    the handle in `si` (quick backup, copy to, the empty document).
  - The path of the document for a move or a recovery is relative
    within a standard path and from the root on a disk (`FullPath`);
    the asm always put a backslash in front.
  - `MSG_META_DOC_OUTPUT_IMPORT_FILE` and `..._EXPORT_FILE` carry the
    `ImpexTranslationParams` (the structure; the asm sent its address
    on the stack of the sender).
  - `MSG_GEN_DOCUMENT_SAVE_AS` leaves the error in `*fileOrError` when
    it fails.
  - `DocFileOrError` (`gDocC.goh`): what the `fileOrError` of the
    document's messages points to: a `dword` in Port32 (a file handle
    has 32 bits), a `word` in the 16-bit build.
  - `OLDI_autoSaveTimer` and `OLDI_changeTimer` are `TimerHandle`s; the
    new `OLDI_physOpen` says that `..._PHYSICAL_OPEN` (not
    `..._PHYSICAL_CREATE`) opened the file.
  - The undo context of a document is `(handle << 12) ^ chunk` of the
    document object, a `dword`
    (`MSG_GEN_PROCESS_UNDO_SET_CONTEXT`).
  - `MSG_GEN_DOCUMENT_INITIATE_TEMPLATE_WIZARD(params)` is in
    `gDocC.goh` now (the asm had it in `gDocC.def` alone).
  - `MSG_GEN_DOCUMENT_PHYSICAL_REVERT` takes a `NULL` error pointer
    (the document queues the message to itself).
  - `MSG_GEN_DOCUMENT_ENABLE_AUTO_SAVE` clears `GDA_PREVENT_AUTO_SAVE`
    and `..._DISABLE_AUTO_SAVE` sets it; the asm had the two the wrong
    way round.
  - `MSG_GEN_DOCUMENT_PHYSICAL_DELETE` pops the directory it pushed
    (the asm left it pushed).
  - The dialog of a full disk (`cmainDocLowDisk.goc`): a save that
    fails for want of room at close (the user's, connection 0) or at
    detach brings up a copy of `LowDiskUI` (`cmainLowDisk.ui`), owned
    and then run by the UI's application thread (`UIApp`, found with
    `GeodeFind("ui      ")`), the document's name in place of the
    `\1` of the text and of two monikers, the application's name as
    its moniker; the document is on `GCNSLT_FILE_SYSTEM` meanwhile and
    saves again after each delete it hears of; once that works the
    close goes on (`MSG_OL_DOCUMENT_CONTINUE_CLOSE_AFTER_DISK_FULL`) or
    the detach is acknowledged, and the dialog goes. Discard changes,
    delete the document, move it (a save as into the directory of the
    selector) and delete other files as in the asm.
    `MSG_OL_DOCUMENT_MOVE_AFTER_ERROR_FEEDBACK` and
    `..._DELETE_FILES_FS_NOTIFY` are
    `GEN_FILE_SELECTOR_NOTIFICATION_MSG`s (the asm read the flags from
    `bp`). The file to delete is taken relative to the selector's disk
    (a standard path: in it; the asm set `\` for both, the top for a
    standard path). The error beeps are there (`UserStandardSound`).
    `HANDLE_DISK_FULL_ON_SAVE_AS` is FALSE in Motif.
    After the save that made it the close asks again whether to save
    (the save kept the document dirty, as `OLDocumentSaveOrUpdate`
    does). The triggers with the name are as wide as their text: the
    16-bit build kept the moniker's width hinted for the template
    (`VM_width`, reset only for Nike), and that width was the 16-bit
    uic's misreading of `\xd2` as an octal escape (a table read out of
    bounds), so its triggers are wider and the reply bar wraps.
  - `OLDCCopyPathCommon` and `OLDCSetDirText`
    (`cmainUIDocOperations.goc`) are shared with the document.
  - The standard dialogs (`StandardDialogBoxType`, `cmainDocDialog.goc`)
    are a `switch` generated once from the table of
    `cmainDocDialog.asm`; `OLDocStandardDialogArg` passes the second
    string (an error code, a drive name).
  - `UserStoreDocFileName` (`Library/User/User/userDocumentSave.goc`)
    keeps the last ten documents in `recntDoc.vm` of `SP_PRIVATE_DATA`
    in the layout of the 16-bit build (a count byte, ten slots of
    `FileLongName`, a `word` disk, `PathName`).
    `UserEncryptPassword` (`userMain.goc`) as the asm: eight hex digits
    of the hash, zeroes for no password.
  - `uic -g`: a chunk that is one structure (`<Type> <values>`) is
    written `@chunk Type Name = GOC_Type(values);`, the macro being in
    the header of the type (`GOC_VisTextCharAttr`, `tCommon.h`); a
    `word` that names a chunk is `OptrToChunk(@Name)`.
  - `library.ui.boot` steps 95 to 98: an untitled document is made and
    closed (object and file go); one with a name is made, marked dirty,
    saved, closed, opened again (a second open finds it open), closed.
    Steps 98 to 100: save as (the document is the new file, the old
    one stays), changed and reverted, closed.
    Steps 200 to 204 (101 to 113 are the reference mode's): copy to,
    move to, the type read only and normal again, no password, closed.
    Steps 207 to 209 (210 counts the documents while the test waits):
    a document whose save fails as on a full disk (`UBDocClass`) is
    closed: the dialog comes up, the close waits; a file deleted, the
    document is saved and closed.
- **IACP** (`Library/User/IACP/iacpMain.goc`, `iacpConnect.goc`, beside
  `iacpMain.asm`, `iacpUtils.asm`, `iacpConnect.asm`): the C API of
  `iacp.goh` (plus `IACPShutdownConnection`), as the asm, except:
  - the block of the lists (an array of lists: token, servers,
    connections; an array of open documents) is made when the library
    is loaded, not a resource; it is locked exclusively to change it
    and shared to read it, as in the asm;
  - an `IACPConnection` is the chunk of the connection in that block;
  - `MSG_META_IACP_PROCESS_MESSAGE` carries `(msgToSend, topt,
    completionMsg)`; an object that gets it calls
    `IACPProcessMessage`. The completion message goes behind the
    message as a `MSG_META_DISPATCH_EVENT` with a third parameter
    `0xadeb` (the asm's `bp`), which the kernel's
    `MSG_META_SEND_CLASSED_EVENT` and `FlowDestroyMessage` dispatch
    where they would free an event nobody takes;
  - a message held up until `IACPFinishConnect` waits on the
    connection's queue as a `MSG_META_DUMMY` event whose parameters
    are the message, the completion message, the travel option and
    the completion message's owner (the asm: the registers, taken out
    by `MessageProcess`);
  - a client that launched a server waits on a semaphore which a
    registering server releases once per waiting client (the asm: a
    thread queue);
  - `IACPConnect` returns the error in `*numServersPtr` when it
    returns `IACP_NO_CONNECTION`, as the C stub did; where the asm
    went on with a freed launch block after a launch the user asked
    for had failed, the running server is used;
  - the two questions about a running application are strings of the
    code; the mailbox notifications are sent (`SST_MAILBOX`;
    `MSN_APP_NOT_LOADED` added to `mailbox.goh`, which lacked it);
  - `IACPGetDocumentID`: the id of a document's file and its disk, of
    the target for a link;
  - `library.ui.boot` steps 92 to 94: servers, a connection, messages
    both ways with a completion message, a document's server, a held
    connection, shutdown from the client and the server's answer.
    `library.ui.app` steps 7 to 9: `IACPConnect` with a launch block
    launches `uiapp`, whose application object is the server; a
    message over the connection, the client leaves, the application
    follows.
- **`FEA_DISK`** by `FileGetPathExtAttributes` and
  `FileGetHandleExtAttributes`, alone or among `FEA_MULTIPLE`, is
  answered by the kernel (`Library/Kernel/File/fileEA.c`); the asm's
  file system drivers did that from the disk they were passed.
- **`FEA_PATH_INFO`** by `FileGetPathExtAttributes` is answered by the
  kernel too: where the path was found (`FileLocateInfo` of
  `filePath.c`), `DPI_EXISTS_LOCALLY` at the first directory of a
  standard path, else that directory's number. The asm's DOS driver had
  it from the current path of the path operation
  (`DOSAllocFileGetExtAttrData`) and set `DPI_EXISTS_LOCALLY` the same
  way (`DOSVirtGetExtAttrsProcessLoop`). The standard path in it is
  only known for a name in a current path that is a standard path
  itself. By handle it stays the driver's (the asm had no path info
  there). Without it GeoManager took a file it had just made for a
  remote one and asked whether to treat it as read-only.
- `ObjLockObjBlock` takes any block, as the asm (its error check looks
  at object blocks alone): the text library locks the lmem block of a
  string so (`MSG_VIS_TEXT_REPLACE_ALL_OPTR` with a chunk of a strings
  resource).
- `ATTR_GEN_DESTINATION_CLASS` has no relocation here: its class is a
  pointer the linker resolves (as an optr it was misread, and too short
  for one on the 32-bit hosts).
- A class default written `@default GI_states = @default | GS_ENABLED`
  made an object's `@default & ~GS_USABLE` clear nothing (the
  expansion is not put in parentheses): the four headers that had it
  (`gDocCtrl.goh`, `gDCtrlC.goh`, `gToolCC.goh`, `game.goh`) now have
  the parentheses.
- **Not yet:**
  - in `GenClass`: `MSG_META_BRING_UP_HELP`, the GenView's content in
    `GenSpecShrinkBranch`, `UserSendToApplicationViaProcess`;
    `MSG_GEN_MAKE_APPLYABLE`/`_NOT_APPLYABLE` up the visual tree (goc
    gives `VisClass` no Gen messages);
  - in `UserClass`: state files (the delete state files dialog,
    `UserCreateNewStateFile`), undo, overstrike, the activation dialog
    and keyboard accelerator modes, sound, the busy timer, the screen
    blanker, the spooler
    and mailbox loaded at the start, the help objects, graphical setup
    (`[system] continueSetup`), the clipboard file, the task driver,
    passwords, `MSG_META_INVAL_TREE`, the log, the error box of a launch
    that fails (`LoadApplicationWithErrorMessage`), the default
    launcher replaced on a restart, more than one screen (the screen
    monitor), the mouse released by the flow object at an
    application's close;
  - in `GenProcessClass` and `GenApplicationClass`: transparent
    detach, the activation dialog, the save options query on quit, the floating
    keyboard, the removable disk list; the busy and input messages of
    `genAppMisc.asm`;
  - in `GenFieldClass`: the system's help objects, the activation dialog,
    exit to DOS, the express menu; the hard icon bars of `GenScreen`;
  - `MSG_VIS_CALL_ROUTINE`, `MSG_VIS_QUERY_IF_OBJECT_HANDLES_INK`;
  - `UserGetDefaultMonikerFont`: Berkeley 10 for now;
  - `MSG_VIS_VUP_QUERY` only goes up the tree.
- **State files** (`Proc/procClass.goc`, `Gen/genAppAttDet.goc`,
  `Gen/genField.goc`, as `procClass.asm`, `genAppAttDet.asm`,
  `genField.asm`): a detach that is not a quit makes a state file in
  `SP_STATE` (`MSG_GEN_PROCESS_CREATE_NEW_STATE_FILE` under the UI's
  `uiAttachSem`: the permanent name stretched with `_` to eight
  characters, the last two a number `00` to `99`, `.sta`; a name held by
  a file that is not a VM file is freed; out of disk space or no file:
  `SysNotify`), the kernel saves the application's blocks and its extra
  state block (from `MSG_GEN_PROCESS_CLOSE_APPLICATION`, kept until
  the shutdown in `TEMP_GEN_APPLICATION_EXTRA_STATE_BLOCK`) to it, and
  the application's `AppInstanceReference` (with its disk, `DiskSave`)
  goes to the field's restart list `GFI_apps`, in the place a
  shutdown of the field made for it
  (`MSG_GEN_FIELD_ADD_APP_INSTANCE_REFERENCE_HOLDER`). A launch with
  `MSG_GEN_PROCESS_RESTORE_FROM_STATE` attaches to the state file of
  the `AppLaunchBlock` (an error: deleted, `OPEN_APPLICATION`), the
  application opens in its saved mode with `AAF_RESTORING_FROM_STATE`
  and the extra block. A quit deletes the state file. Saved, the
  application forgets its specific UI and the states of its detach
  (`GenApplicationClass`'s relocation method), and the Vis part of
  every generic object is discarded as in the asm: `VisClass` is
  `discardOnSave` (`CLASSF_DISCARD_ON_SAVE`; goc takes `discardOnSave`
  in `@classdecl` now, as the same token as `neverSaved`, so the
  grammar's tables stay). Classes of objects that go to a state file
  must be exported by their geode, as in DOS16. `MSG_GEN_FIELD_RESTORE_APPS`
  restarts the applications of the restart list one after the other
  (`MSG_GEN_FIELD_RESTORE_NEXT_APP`, `MSG_GEN_FIELD_RESTORE_APP`; in
  Port32 the element's number and the `AppLaunchBlock` are parameters
  of these messages): the disk of each comes back by `DiskRestore` (an
  error: `UserStandardDialog`, the next one), a missing state file is
  skipped, the others are launched in the back
  (`ALF_SEND_LAUNCH_REQUEST_TO_UI_TO_HANDLE`), the first one on top;
  each launch acks with `MSG_GEN_FIELD_RESTORE_APP_ACK`, and when none
  came up `MSG_GEN_FIELD_NO_APPS_RESTORED`; an empty list loads the
  default launcher when no application runs.
- **Default launcher** (`Gen/genField.goc`, as `genField.asm`):
  `MSG_GEN_FIELD_LOAD_DEFAULT_LAUNCHER` starts the application of
  `[<category>] defaultLauncher` on the field (when it has
  `GFF_HAS_DEFAULT_LAUNCHER`, is not detaching and no launcher is being
  loaded, `TEMP_GEN_FIELD_LOADING_DEFAULT_LAUNCHER`, until the launcher
  has the focus). In Port32 the message takes the asm's `cx`, whether
  to ignore an error. Too little heap or a launcher that runs already
  waits for the next process exit
  (`GFF_LOAD_DEFAULT_LAUNCHER_WHEN_NEXT_PROCESS_EXITS`); another error
  is shown in a system modal box of the UI's application
  (`ReportLoadAppError`, the texts of `userStrings.asm`) and told to
  the field's notification destination, and a field without one goes
  down (not in the transparent launch model).
- **Branch replace** (`Gen/genClassBuild.goc` and the classes with an
  output): `MSG_GEN_BRANCH_REPLACE_PARAMS` goes to all generic children;
  `GenItemGroupClass`, `GenBooleanGroupClass`, `GenValueClass`,
  `GenViewClass` (its content), `GenTriggerClass`, `GenTextClass` and
  `GenFileSelectorClass` replace their destination if it is the one
  searched for (`BRPT_OUTPUT_OPTR`).
  `MSG_GEN_BRANCH_REPLACE_OUTPUT_OPTR_CONSTANT` replaces the outputs that
  are a constant (an optr of handle 0), as a copied .ui template has
  them. Port32: the parameters of `MSG_GEN_BRANCH_REPLACE_PARAMS` are
  optrs (`genC.goh`), an optr does not fit a dword.
- **Test.** ctest `library.ui.vis`: the process geode
  `Port32/Tests/Geode/uivis.goc` has a win group window with two
  rectangles on a fake video driver. The test opens it, draws it,
  invalidates one child (only that one is drawn again, at its place),
  sends mouse events to the child under the point, takes and releases
  the gadget exclusive, removes and adds a child, and closes the
  window. A second tree checks the geometry manager against sizes and
  positions worked out by hand: horizontal and vertical lines, the
  justifications along and across, expanding, spacing and margins,
  wrapping, unmanaged children, a child that takes the extra length,
  a composite in a composite. A node object with two leaves checks the
  Flow routines: who gets which message as grabs are asked for, forced
  and released, and as the node gains and loses its exclusives.
  A `VisContentClass` with two gadgets and a stand-in for its view
  (goc's `@uses GenViewClass` lets a class handle the view's messages)
  is opened in a window: its geometry, the document bounds and target
  information the view gets, mouse events to implied, active and
  passive grabs with a replay, large and window coordinates, keys to
  focus and keyboard grab, classed events, and input held up and let go
  again (pointer events combined).
- **Test.** ctest `library.ui.flow`: the process geode
  `Port32/Tests/Geode/uiflow.goc` makes the flow object and opens two
  windows, A its own and B the ui library's, with an input object each.
  The test sends the input manager pointer moves, buttons, keys and the
  wheel: the implied geode as the pointer moves, a drag from A into B
  (still A's), the functions of all three buttons with modifiers, a
  double press, the keyboard grab with the thread's priority, `<Shift>`
  constraining, a system modal geode, input held up and let go, the
  bump, notifications, no-ink windows and an ended function.
- **Test.** ctest `library.ui.gen`: the process geode
  `Port32/Tests/Geode/uigen.goc` has a GenApplication with a display
  and its triggers; the specific UI is the test's library
  `Port32/Tests/Geode/tspui.goc` (`[ui] specific = tspui`), whose build
  routines count their calls and give a window class for the display
  and a rectangle class for a trigger. Without a specific part: the
  tree, usable and enabled, monikers (found by their text), size
  hints, the accelerator's search path, upward queries and classed
  events (one to the display itself resolves its variant and loads the
  specific UI, as in the asm). Made usable, the display is built into
  its window with its triggers, which are drawn (black when enabled,
  grey not); enabling, disabling the display and a new moniker tell the
  built objects; a trigger added and made usable is built and drawn,
  not usable unbuilt; the display not usable closes the window; at the
  end the specific parts are shrunk and the library freed. A
  GenInteraction and a GenPrimary made at run time (not usable): their
  types, attributes, minimized and maximized states and the long term
  moniker; `HINT_MINIMUM_SIZE` applied to a built trigger.
- **Test.** ctest `library.ui.system`: the process geode
  `Port32/Tests/Geode/uisys.goc` makes the system object in its block;
  `tspui` builds the system, screen and fields into counting classes,
  and the memory video driver `vidmem` is the default video driver. A
  screen as the system's screen child and default screen, its driver
  and the display type (`tvMode`, `xScreenSize`); two fields attached
  (one made at run time, one static with its own category and a
  notification object): their options, the system's children in their
  order, built with the system (the first field twice, as the system
  that adds it is not built yet), the categories,
  `MSG_GEN_SYSTEM_FOREACH_FIELD` past another child; applications
  starting on a field, its lists as they are added, moved and removed,
  the process the UI's for that time, exited; no focus in the field;
  `MSG_GEN_CALL_SYSTEM`, `UserCallSystem` and `TO_SYS_FOCUS`; the
  system detached (the fields' part of it, their notification, the ack
  to the caller); at the end the specific parts are shrunk and the
  library freed.
- **Test.** ctest `library.ui.app`: the test boots the UI as the kernel
  does (`BootLoadUI`; before that, `tspui` loads the UI as a library
  and its process ends at once). The UI's process starts the system
  with the specific UI `tspui` (which opens and registers the screen's
  root window), a screen on the memory video driver `vidmem` of
  `[screen 0]`, its own application and field, the system field, and
  the application `Port32/Tests/Geode/uiapp.goc` (a `GenProcessClass`
  process with an object on its active and startup lists each) of
  `[ui] execOnStartup`. The process geode
  `Port32/Tests/Geode/uahost.goc` checks the system (two fields, the
  default field and screen, the UI's application below the screen, its
  field's notifications to the UI's process), quits the startup
  application (the UI, its parent, tells the field and
  `GCNSLT_APPLICATION`), and launches uiapp through the UI
  (`UserLoadApplication`, its acknowledgement); uiapp reports each step
  of its process to uahost, `tspui` counts what the applications tell
  their specific parts. Quit by the user, uiapp goes through the five
  quit levels, the detach with its active list, the close, the
  shutdown with its startup list and the final detach. Launched again,
  its process is detached without a quit: CLOSE_APPLICATION leaves a
  value in an object of its active list and gives an extra state block,
  and both are in the state file `uiapp_00.sta` (in `PRIVDATA/STATE`
  of a top beside the test); launched with RESTORE_FROM_STATE it gets
  both back with `AAF_RESTORING_FROM_STATE`, and its quit deletes the
  file. Launched once more and detached after the default field made a
  place for it in its restart list, its reference is in `GFI_apps`;
  `MSG_GEN_FIELD_RESTORE_APPS` brings it back from the state file and
  empties the list. With `[uiFeatures] defaultLauncher` the field
  starts uiapp as its default launcher (an application that is not
  there first, its error ignored). Launched again (not on top), it goes down with the UI's detach (a detach, no quit),
  the system, the fields and the UI's own application with it; the UI's
  process ends and acks uahost, the library stays.
- **Build.** goc runs again when a `.goh` or `.h` beside a `.goc`, or in
  its `INCLUDES`, changes (`cmake/GeosGoc.cmake`).

### 13y. The specific UI (`Library/SpecUI`, Motif)

`motif.geo` in C beside the asm of `Library/SpecUI/CommonUI` and
`Library/SpecUI/Motif`, built from `Library/SpecUI/Motif/motif32.gp`
(the 16-bit build keeps `motif.gp`) and `Library/SpecUI/CMakeLists.txt`.
CommonUI is built for Motif only: `CommonUI/cGeode.goh` has the build's
configuration (`_MOTIF`, `_CUA_STYLE`; the other specific UIs' branches
are left out), the constants, the variables and the routines.

- **Exports.** The UI calls the first exports by number
  (`SpecificUIRoutine`, `CInclude/Internal/specUI.h`), so `motif32.gp`
  keeps `motif.gp`'s order; a build routine not ported yet is a `skip`
  (an object of that type cannot be built yet: its
  `MSG_META_RESOLVE_VARIANT_SUPERCLASS` gets NULL, a fatal error). So
  far: `OLBuildApplication`, `OLBuildField`, `OLBuildScreen`,
  `OLBuildSystem`, `SpecGetDisplayScheme`, `SpecGetWindowOptions`,
  `SpecGetTextKbdBindings`, `SpecDrawTextCursor` (section 13z),
  `OLBuildText`, `OLBuildGadget`, and
  the classes `OLSystemClass`, `OLScreenClass`, `OLFieldClass`,
  `OLApplicationClass` (`CInclude/Internal/SpecUI/ol*Class.goh`).
- **Ported.**
  - `CMain/cmainCode.goc`, `cmainVariable.goc`: the options the field
    reads (`[ui]`, `[motif options]`), the color scheme (the monochrome
    table on a black and white display), the display scheme, the
    system attributes, the UI's moniker font
    (`UserSetDefaultMonikerFont`).
  - `CUtils/copenUtils.goc`: line bounds, the CGA and black and white
    checks, the screen's size. `CUtils/cutilsPtrImages.goc` (the 15
    pointer images and `OpenGetPtrImage`) is made from
    `cutilsVariable.def` and `copenUtils.asm` by
    `Port32/tools/ptrimg2c.py`.
  - `CUtils/copenSystem.goc` (`OLSystemClass`): the system as a node of
    the focus, target, model and full screen hierarchies, the system
    modal geode, raising and lowering geodes (`WinChangePriority`), the
    search for the best focus and target windows
    (`EnsureActiveFTCommon`, shared with the field), the busy pointer.
    No focus left in the system shuts it down (`SysShutdown`), as in
    the asm.
  - `CWin/cwinScreen.goc` (`OLScreenClass`): a visual child of the
    system of the driver's page; its root window, plain and
    transparent, is registered with the UI (`UserScreenRegister`); the
    host display's size changes (`GWNT_HOST_DISPLAY_SIZE_CHANGE`).
  - `CWin/cwinField.goc` (`OLFieldClass`): the field reads the options
    as the generic field loads its own, is a visual child of its screen
    of its size, opens its window in the background color
    (`[ui] backgroundcolor`, `backgroundDisabledOnField`), is a node of
    the focus, target and full screen hierarchies (the last non-modal
    focus kept while a system modal geode is within), hands out the
    stagger slots of windows and icons, raises and lowers itself and
    orders its applications by their windows.
  - `CUtils/copenAppAttDet.goc`, `copenAppCommon.goc`,
    `copenAppMisc.goc` (`OLApplicationClass`): the geode's input
    object and its `GeodeWinFlags`, built on the field (its window and
    size as an upward link, the geode's parent object), opening and
    closing, detach; the vis parents of its windows, the build info;
    the implied window and the pointer image (busy, modal); the focus,
    target and model exclusives below and above it, the modal window,
    the field's focus application; raising and lowering (the desk
    accessory layer); busy, held up and ignored input (the screen
    saver kept off while busy); the keyboard (the accelerators,
    `Alt-Esc`, `Alt-F6`, `F3`), the navigation to the next application,
    one gadget timer (`MSG_OL_APP_START_TIMER`, `MSG_TIMER_EXPIRED`),
    the measurement type, the host's field size changes. Methods
    outside the file with the `@classdecl` are `@extern method` there
    (as goc wants).
  - `CComp/copenCtrlClass.goc`, `copenCtrlGeometry.goc`,
    `copenCtrlCommon.goc` (`OLCtrlClass`, the superclass of the window
    classes, `CInclude/Internal/SpecUI/olCtrlClass.goh`): the build
    flags (a menu's vis parent from `MAP_GROUP_DATA`, toolbox, title
    bar, reply bar, delayed mode), the geometry hints (orientation,
    justification, expanding, wrapping, the moniker's place, a frame),
    the build info query (a menu or reply bar object offered to the
    parent), the centering of children on their monikers (the largest
    moniker space of a centering node), the child spacing (controls,
    toolboxes, CGA and narrow screens, the custom spacing hints), the
    margins (the moniker, a frame, a reply bar,
    `HINT_CUSTOM_EXTRA_MARGINS`), the recalculation with the size hints
    and the spacing passed to the geometry manager
    (`OpenPassMarginInfo`), the extra, desired and minimum sizes, the
    wrap count, apply and reset to the generic children, the etched
    frame with its top line around the moniker (`HINT_RAISED_FRAME`:
    white and black lines) and the moniker drawn at its place (50% if
    disabled), the reply bar query.
  - `CUtils/copenUtils.goc` also has the TV, narrow, vertical screen
    and limited length checks, GStates with the display scheme
    (`ViewCreateGState`, `ViewCreateCalcGState`, `VupCreateGState`),
    the conditional hints (`HINT_IF_SYSTEM_ATTRS`, `HINT_ELSE`,
    `HINT_ENDIF`: `RemoveConditionalHintsIfNeeded`, `OpenScanVarData`),
    the flags of a parent OLCtrl, the visibility notification
    (`VisOpenNotifyCommon`) and the size of a generic moniker
    (`SpecGetGenMonikerSize`, with the UI font's height).
  - `CItem/` (`citemItemGroupClass.goc`, `citemItemGroupVeryCommon.goc`,
    `citemItemGroupCommon.goc`, `citemBooleanGroup.goc`: `OLItemGroupClass`,
    `CInclude/Internal/SpecUI/olItemGroupClass.goh`; `citemItemClass.goc`,
    `citemItemCommon.goc`, `citemItemColor.goc`, `citemCheckedItem.goc`:
    `OLItemClass`, `OLCheckedItemClass`, `olItemClass.goh`;
    `CSpec/cspecItem.goc`: `OLBuildItemGroup`, `OLBuildBooleanGroup`,
    `OLBuildDynamicList`, `OLBuildItem`, `OLBuildBoolean`): a GenItemGroup,
    GenBooleanGroup or GenDynamicList is an OLItemGroup, an item of a non
    exclusive group (a boolean) an OLCheckedItem (a check box), else an
    OLItem (a diamond; a tool in a toolbox). The group keeps the focus
    item, the anchor and extent of an extended selection and the
    selection saved while an item is pressed (the intermediate mode:
    given back if the release is outside); the user's changes are
    modified, the status message sent and applied through the queue
    unless in delayed mode. The keyboard: arrows, Home and End move the
    selection (in a list in add mode the focus), space toggles,
    Shift-F8 add mode, Ctrl-backslash deselects all; in a menu up and
    down move the pressed item, return and space select. The mouse:
    press and release select, a boolean toggles on the press, a non
    exclusive or extended list extends over the items dragged across.
    Drawn in color: the diamond's regions (`citemItemColor.asm`), the
    raised or sunken check box, the menu item's etched border; a
    changed cursor or enabled state draws only what shows it.
    Port32 forms: the messages of `olItemGroupClass.goh` and
    `olItemClass.goh` take C arguments (`OLItemUpdateFlags` in the low
    byte of a flags word, the state or selection in the high byte, as
    the asm's dl and dh); `MSG_OL_ITEM_REDRAW` creates its own GState.
    Popup lists: a group with `HINT_ITEM_GROUP_MINIMIZE_SIZE` (on a
    vertical screen also `..._IF_VERTICAL_SCREEN`) is put into a new
    popup GenInteraction (`MakePopupListIfNeeded`, after
    `OpenCreateNewParentObject` and `OpenBuildNewParentObject`: its
    moniker, generic hints, keyboard accelerator, enabled and
    targetable state, `HINT_IS_POPUP_LIST`; added to the generic tree
    after the group, built, then linked upward only). Its menu button
    has `OLMBSS_OPENS_POPUP_LIST`: the down mark, not menu related;
    space and Alt-down open the list, the arrows, Home and End go to
    the list; with `HINT_ITEM_GROUP_DISPLAY_CURRENT_SELECTION` it shows
    the selection's moniker (`SetPopupListMonikerIfNeeded`, again when
    the list closes) and is as wide as the list. An item released in
    the list closes it. Port32: the new interaction is
    `ObjInstantiate`d (no `GenInstantiateIgnoreDirty`), its place found
    with `MSG_GEN_FIND_CHILD`.
    `HINT_ITEM_GROUP_TAB_STYLE` (`CheckForTabs`, `CheckIfTabItem`):
    the items are tabs on top, left with
    `HINT_ORIENT_CHILDREN_VERTICALLY` (right with
    `HINT_RIGHT_JUSTIFY_CHILDREN`), at the bottom with
    `HINT_BOTTOM_JUSTIFY_CHILDREN`; drawn as tools, always in full, by
    the white, black and dark regions of `citemItemColor.asm` (the
    selected one open to the group), the moniker centered with room
    around it; `HINT_ITEM_GROUP_DONT_CENTER_TABBED_CHILDREN` stops the
    centering. A press takes the window's focus only if it is not on a
    text object (`OpenTestIfFocusOnTextEditObject`: Motif has
    `TAKE_FOCUS_FROM_TEXT_OBJECT` FALSE; also for triggers, panes with
    `OLPF_DONT_TAKE_FOCUS_FROM_TEXT_OBJECTS` and menu buttons, whose
    focus then is menu related even for a popup list, so it goes back
    to the text). `SVQT_QUERY_WIN_GROUP_FOR_FOCUS_EXCL` gives the focus
    flags in `GRP_ax` (`MAEF_OD_IS_WINDOW`).
    A dynamic popup list whose selection's moniker comes later shows
    it then (`MSG_GEN_DYNAMIC_LIST_REPLACE_ITEM_MONIKER`); a popup
    list set usable updates its button's window.
    Not yet: popup lists in a view, the black and white look, the stay
    up menus released by a selection (`MSG_SPEC_POPUP_LIST_CANCEL` and
    the selection box are not Motif's).
  - **The scrollbar** (`CView/cviewScrollbar.goc`,
    `cviewScrollbarSelect.goc`, Motif `View/viewScrollbarDraw.goc`,
    `CSpec/cspecValue.goc`; `Internal/SpecUI/olScrollbarClass.goh`):
    `OLBuildValue` makes a GenValue an `OLScrollbarClass` (a VisClass
    with the GenValue's data): vertical with `HINT_VALUE_Y_SCROLLER`, as
    wide as an arrow (`olArrowSize`) plus two, as long as it is given
    (at least two arrows; a vertical bar no longer than its arrows is
    twisted: both arrows side by side). The thumb's place is the value's
    ratio of the available range times the scroll area (the bar between
    the arrows), its length the range length's share
    (`HINT_VALUE_DISPLAYS_RANGE`), at least an arrow; both figured when
    drawn (`OLSS_INVALID_OFFSETS`). A press finds the part (arrows, page
    areas, thumb, a little leeway around the bar), takes the gadget
    exclusive and the mouse; arrows step by the increment, page areas by
    the range length, repeated by the application's gadget timer while
    held; the thumb is dragged as an xor outline and sets the value from
    its ratio on the release (at once with
    `HINT_VALUE_IMMEDIATE_DRAG_NOTIFICATION`). Each change sets the value
    modified and applies it; the apply message is the GenValue's plus
    the part less one (a view's `MSG_GEN_VIEW_SCROLL_TOP` ... `_BOTTOM`).
    Drawing is Motif's table interpreter: the parts (up arrow, thumb,
    page areas, down arrow; the sliders' and gauges' tables too) are a
    routine and its words, coordinates as numbers or parameters
    (`P_ARROW_WIDTH` ... `P_END_MINUS_ARROW`) plus an offset; the arrow
    bitmaps of 8, 10, 12 and 14 pixels are C data. As in the asm the xor
    color is `C_WHITE` (Motif's `C_LIGHT_GREY` is overwritten).
    Not yet: `OLSliderClass`, floating scrollers, CGA's wider bar.
  - **The spin gadget** (`CGadget/copenSpinGadget.goc`,
    `copenValue.goc`, `CSpec/cspecValue.goc`;
    `Internal/SpecUI/olSpinGadgetClass.goh`, `olValueClass.goh`): a
    `GenValue` without a scroller hint is an `OLValue`, an
    `OLSpinGadget` (an `OLCtrl`) whose item is the value as text in a
    chunk. The gadget draws the item in a frame (dark at the left and
    top, white at the right and bottom, filled in the light color) and
    has a "stupid" vertical scrollbar of two arrows that sends
    `MSG_SPEC_SPIN_MINIMUM` plus the part pressed; an arrow steps the
    value (`MSG_SPEC_SPIN_INCREMENT`, `..._DECREMENT`) and a one-shot
    timer repeats the press (first after 25 ticks, then at the gadgets'
    repeat rate). When the gadget gains the focus it makes a one line
    `VisText` on the item's chunk (not managed, placed by the gadget,
    its output the gadget, the value's filter and longest length) and
    hands the focus on to it through the queue, all text selected; when
    the text loses the focus it is destroyed again, the chunk stays.
    Typed text makes the value out of date and modified
    (`MSG_META_TEXT_USER_MODIFIED`) and becomes the value when it is
    asked for, stepped, applied, on Enter or when the focus goes
    (`SetValueIfUserDirtied`); a change by the user sends the status
    message and, unless delayed, `MSG_GEN_APPLY` through the queue.
    The arrow keys step, Shift with up or down goes to the maximum or
    minimum. Hints: `HINT_VALUE_NOT_INCREMENTABLE`,
    `..._NOT_DIGITALLY_EDITABLE`, `..._CUSTOM_RETURN_PRESS`,
    `..._NAVIGATE_TO_NEXT_FIELD_ON_RETURN_PRESS`, `..._FRAME`,
    `ATTR_GEN_PROPERTY`. The C generic messages return no carry, so
    "changed" is the value compared before and after;
    `MSG_GEN_VALUE_GET_MAX_TEXT_LEN` is not asked, the longest text's
    length is taken. `OLCtrlDoHints` (the control's geometry hints) is
    exported for the subclass. In a toolbox the gadget grows to the
    height the toolbar passes, by less than
    `TOOLBAR_EXPAND_HEIGHT_THRESHOLD` (12) only, to line up with the
    other tools (GeoWrite's page number, `gwref-cmp.sh`). Not yet: a
    value that runs an item group, the toolbox's pre-passive button,
    ink.
  - **The slider** (`CGadget/copenSlider.goc`,
    `Internal/SpecUI/olSliderClass.goh`; the slider's side of the spin
    gadget and the value): `OLSliderClass` is an `OLScrollbar` without
    arrows (`OLSA_SLIDER`, the value told during drags) that draws hash
    marks beside itself, a long one where a major interval falls
    (`MSG_SPEC_SLIDER_SET_NUM_INTERVALS`). A `GenValue` with
    `HINT_VALUE_ANALOG_DISPLAY` is an `OLValue` with `OLSGA_SLIDER`: no
    frame, 200 pixels wide (100 high with
    `HINT_VALUE_ORIENT_VERTICALLY`), its scrollbar an `OLSlider`
    (`HINT_SPEC_SLIDER`) below the text, or beside it when vertical.
    The slider's range is 0 to 1 and its value the value's place in the
    range; a drag comes back as `MSG_SPEC_SPIN_VALUE_CHANGED` and sets
    the value from the ratio as a change by the user, a press beside
    the thumb steps by the increment. The text floats: it is drawn
    centered on the thumb, kept within the scrollbar, cleared along all
    of it before it is drawn again, and never becomes a text object. A
    read-only value is a gauge: no thumb, its text at the left.
    `HINT_VALUE_SHOW_MIN_AND_MAX` (after the analog hint) draws the
    minimum and maximum centered on the ends of the slider and adds the
    margins for them; `HINT_VALUE_DISPLAY_INTERVALS` gives the hash
    marks. With `HINT_VALUE_MERGE_ANALOG_AND_DIGITAL_DISPLAYS` as well
    the `GenValue` is the `OLSlider` itself, its text in the bar
    (`OLSA_TEXT_TOO`). Port32: a slider whose parent is no spin gadget
    shows no hash marks (the asm reads what the unanswered
    `MSG_SPEC_SPIN_GET_ATTRS` leaves in `cx`); a text gauge's empty
    part is drawn not selected (the asm's flag is not initialized
    there). Checked by `library.ui.boot` (step 66) and against the
    original (`uiref-cmp.sh 1`: the same pixels).
  - **The file selector** (`CUtils/copenFileSelector.goc`, the icons
    in `copenFileSelectorIcons.h`,
    `Internal/SpecUI/olFileSelectorClass.goh`; after
    `copenFileSelectorHigh.asm`, `...Middle.asm`, `...Low.asm`, the
    `FileSelectorUI` template of `cspecFile.ui` and
    `cspecFileSelector.asm`): `OLFileSelectorClass` is the specific
    part of a `GenFileSelector`. Its gadgets are a copy of the
    `FileSelectorUI` resource (uic -g of `cspecFile.ui`, by way of
    `cspecCUAS.ui`, with `StringsUI`) made when it is built, below it by an
    upward link only, their output the selector: the popup list of the
    path's elements, the button to the document directory, the popup
    list of the drives and the list of the files
    (`OLFSDynamicListClass`, a dynamic list on which the space bar is a
    double press), which asks the selector for the monikers: a graphics
    string of an icon and the name. The directory is read with
    `FileEnum` when the selector comes on screen and whenever the path
    or a criterion changes: directories first, by name
    (`HINT_FILE_SELECTOR_DONT_SORT`, `..._REVERSE_SORT`); with
    directories shown the first entry is the current directory, a
    double press on it goes up. Every change of the selection is told
    to the destination.
    - `FileEnum`'s callback gets the parameters, which start a
      structure with the selector and a copy of what is matched (no
      pointers into the object block). The index of the sorted list
      holds the entries' numbers, not their offsets.
    - A filter routine (`MSG_GEN_FILE_SELECTOR_GET_FILTER_ROUTINE`,
      `ATTR_GEN_FILE_SELECTOR_FILE_ENUM_FILTER`) is a C routine.
    - An empty mask matches no file (as the original): a mask is
      removed by deleting `ATTR_GEN_FILE_SELECTOR_NAME_MASK` or set to
      `*`.
    - For it the item group sends the message of
      `ATTR_GEN_ITEM_GROUP_CUSTOM_DOUBLE_PRESS` on a double press, and
      a popup list passes `MSG_GEN_ACTIVATE` to its window.
    - Not: the `_DUI` and Wizard variants, the fake file system,
      `FSEL_DISABLES_FILTERED_FILES` (not in Motif). Not yet:
      `MSG_GEN_APPLICATION_GET_APP_FEATURES` for
      `HINT_FILE_SELECTOR_SCALABLE_UI_DATA`.
    - `library.ui.boot` steps 68 to 73: a selector in a dialog on
      `DOCUMENT\FSTEST`: the list, a selection by name, a directory
      opened, up again, a mask, suspension. Compared with the original
      (`uiref-cmp.sh 10`).
    - Found with it: `MSG_VIS_OPEN` did not give a portal whose
      children are outside its window (a view) the window passed as
      its own, so a scrollbar of a view could only draw on an
      exposure.
  - **The view** (`CView/cviewPane.goc`, `cviewPaneGeometry.goc`,
    `cviewPaneScroll.goc`, `cviewPaneWindow.goc`,
    `CSpec/cspecPane.goc`; `Internal/SpecUI/olPaneClass.goh`):
    `OLBuildPane` makes a GenView an `OLPaneClass` (an OLCtrl with a
    window of its own). Its generic children and the scrollbars it makes
    for scrollable dimensions (`OpenAddScrollbar`: a GenValue with
    `HINT_VALUE_X_SCROLLER` or `_Y_`, its values document coordinates,
    its range length the page) go into the areas left, above, right of
    and below the window (`MSG_GEN_FIND_VIEW_RANGES`,
    `MSG_GEN_QUERY_VIEW_AREA`, `HINT_SEEK_*_OF_VIEW`; a second object in
    an area puts both into an OLCtrl). The window gets what the view is
    given less the areas (a scrollbar margin apart; the window and areas
    sized in turns, at most 8 passes), within the size hints and the
    dimension attributes; the page is its size in document units. Every
    scroll comes to `OLPaneScroll` as a change of the origin: kept in
    the document, asked of a tracking content first
    (`MSG_META_CONTENT_TRACK_SCROLLING`, answered with
    `MSG_GEN_VIEW_TRACKING_COMPLETE`), then the window scrolled
    (`WinScroll`, a large move as a new translation), the content told
    (`MSG_META_CONTENT_VIEW_ORIGIN_CHANGED`, queued) and the scrollbars
    set; a tail oriented dimension at its end stays there. The window is
    opened suspended (input to the pane, exposures to the content) until
    the content has its origin. Mouse events in the window go to the
    content (queued, in document coordinates unless
    `GVA_WINDOW_COORDINATE_MOUSE_EVENTS`; pointer events combined), the
    mouse held from a press to the release; the keys page and scroll.
    A quick transfer wandering into the window (the move/copy button
    down, nobody's press) has the pane take the mouse (a wandering
    grab); it lets go when the pointer leaves the window (not while
    constrained with drag scrolling) and sets the transfer's cursor to
    none's (ctest `library.ui.boot` steps 365 and 366). The pointer
    leaving the window without one leaves the gadget exclusive alone,
    as in the asm. GenView passes `MSG_GEN_ADD_CHILD` and `MSG_GEN_REMOVE_CHILD` to the
    specific UI before GenClass (as the asm). Scaling
    (`CView/cviewPaneScale.goc`): `MSG_GEN_VIEW_SET_SCALE_FACTOR` scales
    the window around the upper left corner, the center or a point that
    keeps its place on the screen (the window suspended until the
    geometry is done); scale to fit (both dimensions, on x, or the
    smaller of the two, `ATTR_GEN_VIEW_PAGE_SIZE`) and the aspect ratio
    (the screen's driver resolution) change the factor asked for; a
    view scaling to fit scales again when its size changes. A controlled
    view takes a GenViewControl's attributes and scale
    (`MSG_GEN_VIEW_SET_CONTROLLED_ATTRS`) and sends it its state
    (`MSG_GEN_VIEW_SEND_NOTIFICATION`, which now takes the asm's "losing
    the target" in cx). Drag scrolling: with the mouse held by the
    view (select and `GVA_DRAG_SCROLLING`, or any button after
    `MSG_GEN_VIEW_INITIATE_DRAG_SCROLL`) and the pointer out of its
    window, the view scrolls toward the pointer by its increment (at
    most 4000), within the drag bounds if set, again after each update
    once the application timer has run out. A button event is the
    pane's own (in its window) when the application's active or
    implied window is the pane's (`MSG_VIS_CONTENT_TEST_IF_ACTIVE_OR_IMPLIED_WIN`
    returns TRUE, the carry, when it is not). `library.ui.boot` steps
    438 to 440. A scroll of a view with links (`GVI_horizLink`,
    `GVI_vertLink`) goes round them as `MSG_GEN_VIEW_SET_ORIGIN_LOW`,
    the horizontal part along the vertical links, the vertical part
    along the horizontal ones (`GenViewSendToLinksIfNeededDirection`;
    GeoWrite's ruler views, `app.geowrite` step 9). A new scale
    (`MSG_GEN_VIEW_SCALE_LOW`) goes round all the links the same way, so
    each linked view scales (a `RulerViewClass` only along its ruler;
    `app.geowrite` steps 31 to 34). Not yet: panning, ink, floating
    scrollers.
  - **The content** (`CComp/copenContent.goc`, `CSpec/cspecContent.goc`;
    `Internal/SpecUI/olContentClass.goh`): `OLBuildContent` makes a
    GenContent an `OLContentClass` (a VisContent whose visual parent is
    the view, as big as its window); the navigation keys navigate in it,
    the focus is kept in it and, with `HINT_CONTENT_KEEP_FOCUS_VISIBLE`,
    in view; generic objects below are built in it. Its default focus
    broadcast asks its visual children only.
  - **The scrolling list** (`CItem/citemScrollList.goc`,
    `citemScrollableItem.goc`; `Internal/SpecUI/olScrollListClass.goh`):
    with `HINT_ITEM_GROUP_SCROLLABLE` (`HINT_BOOLEAN_GROUP_SCROLLABLE`)
    `OLBuildItemGroup` (`OLBuildBooleanGroup`) makes the group an
    `OLScrollListClass`, its items `OLScrollableItemClass`
    (`OLIGS_SCROLLABLE`). When built the list makes a GenView of its own
    in its place (`OpenCreateNewParentObject`, `OpenBuildNewParentObject`
    in `CUtils/copenUtils.goc`, shared with the popup lists; the view
    gets the list's moniker and its GenContent the list as the only
    visual child): generic contents, track and drag scrolling, all keys.
    The list's size hints go to the view; without them it is as wide as
    the widest item and five items long (halved while longer than 400
    points). The view scrolls by an item along the list and its size is
    a multiple of one; `MSG_META_CONTENT_TRACK_SCROLLING` puts the
    origin on an item's edge (`GenSetupTrackingArgs`,
    `GenReturnTrackingArgs`, now in the UI) and gives the top item. The
    items are as wide as the content and an item length high
    (`MSG_OL_SLIST_RECALC_ITEM_SIZE`), drawn as rows with the moniker at
    the left; the selected one in the selection's colors. The page keys
    move a view's worth less one (`OLItemGroupSetUserCommon` with an
    amount). A dynamic list (`OLIGS_DYNAMIC`) is told how many items
    are shown when the view's size is known, its document is as long as
    all its items, scrolling tells it the top item; items not yet
    interactable are drawn blank and counted, the update completes and
    they are redrawn (`MSG_GEN_ITEM_GROUP_REDRAW_ITEMS`) once all are;
    the items go when the list is unbuilt. A dynamic list that does not
    scroll shows all its items. Not yet: popup scrolling lists.
- **Port32 changes in the C API.**
  - `WinOpen` and `WinChangePriority` take the layer as a `Handle` (a
    word cut 32-bit handles); `WinOpen`'s colorFlags is the
    `WinColorFlags` byte, the index or red goes separately.
  - `GenReturnParams` has dwords (`genC.goh`, `GEOS_PORT32`): an optr
    answer is `ConstructOptr(GRP_cx, GRP_dx)`.
  - `MSG_GEN_SYSTEM_GET_MODAL_GEODE`, `MSG_GEN_SYSTEM_BRING_GEODE_TO_TOP`
    and `MSG_GEN_SYSTEM_LOWER_GEODE_TO_BOTTOM` pass geodes and layers
    as handles (`gSysC.goh`).
  - `MSG_VIS_VUP_QUERY` goes up with its query:
    `MSG_VIS_P32_VUP_QUERY(GenReturnParams *retValue,
    VisUpwardQueryType queryType, dword data1, dword data2)`
    (`Internal/specC.goh`, with `VUQ_*` and `SPEC_VIS_QUERY_START`);
    `VUQ_DISPLAY_SCHEME` answers the scheme's bytes in `GRP_ax`, the
    font in `GRP_cx`, the size in `GRP_dx`; `VUQ_VIDEO_DRIVER` the
    driver in `GRP_ax`; the stagger slot queries the slot in `GRP_bp`
    and its position in `GRP_cx`, `GRP_dx` (an icon's position is
    passed as `x | y << 16` in data2).
  - `SpecQueryVisParentType` and the `SQT_*` values (`specC.goh`),
    `UIEO_DOCUMENTS_LIST` (`ui.goh`), `GCNSLT_HOST_NOTIFICATIONS`
    (`gcnlist.goh`).
  - The UI exports `UserGetFlowObject`, `UserGetSystemObject`,
    `UserSetDefaultMonikerFont`, `UserGetDefaultMonikerFont`,
    `UserSendToApplicationViaProcess` and `UserGetKbdAcceleratorMode`
    (`genC.goh`), and `VisGetSpecificVisObject` (`visC.goh`).
  - `MSG_GEN_FIND_VIEW_RANGES(GenFindViewRangesParams *params)` passes
    the areas and ranges found so far in and out in the structure
    (`genC.goh`); `MSG_GEN_VIEW_CALC_WIN_SIZE` returns the size it is
    given; `SF_KBD_RELATED_SCROLL` is in `gViewC.goh`.
  - `MSG_TIMER_EXPIRED(dword tick, word timerID)` is a MetaUI message
    (`olApplicationClass.goh`) with the parameters every event timer
    sends; `MSG_OL_APP_GET_IMPLIED_WIN` answers a `MouseGrab`;
    `MSG_OL_FIELD_NAVIGATE_TO_NEXT_APP(optr currentApp, EventHandle
    event)`.
  - `GenApplicationClass` handles `MSG_META_INITIALIZE` (targetable)
    and passes a change of `GA_TARGETABLE` to the specific UI, as the
    asm.
  - `VisClass` handles `MSG_META_GRAB_FOCUS_EXCL` and the other grab
    and release messages of the exclusives with `MetaGrabFocusExclLow`
    and the others, as the asm's VisClass.
  - The VisSpecMessages the specific UI imports
    (`@importMessage VisSpecMessages`) get their numbers in the order of
    the imports, so they are all imported in `olCtrlClass.goh` (and
    the window class headers that include it); the build info query
    passes the `OLBuildFlags` in `GRP_bp`;
    `MSG_SPEC_GET_TYPICAL_CHILD_EXTRA_SIZE` answers a word (x in the
    low byte, y in the high); `SVQT_QUERY_FOR_REPLY_BAR` in
    `cGeode.goh`.
  - An OLCtrl's moniker is drawn by the UI's `VisDrawMoniker` at the
    asm's insets and justification until `OpenDrawMoniker` (keyboard
    accelerators, mnemonics) is in C.
  - `OLWinClass` (`CWin/cwinClassCommon*.goc`, `cwinExcl.goc`,
    `cwinClassOther.goc`, `cwinGeometry.goc`, Motif's
    `Win/winDraw.goc`; `Internal/SpecUI/olWinClass.goh`): the hints,
    the position and size (staggered in a slot the vis parent asks the
    field for, centered, tiled, at the mouse, as desired, ratios of the
    field through the UI's new `VisConvertRatioToCoords`), the build
    on the application, the window opened with `WinOpen` on the
    parent's (its colors and priorities from `GetCoreWinOpenParams`),
    kept on the field, the header and title bar geometry, the frame,
    resize border and title drawn, the focus, target and default
    exclusives, the window list (`GAGCNLT_WINDOWS`), closed with its
    slot given back. `MSG_SPEC_VUP_GET_WIN_SIZE_INFO` and the window
    queries go through `MSG_VIS_P32_VUP_QUERY`; `WinOpen`'s parameters
    are a `WinOpenParams` struct (`cGeode.goh`); `GenSaveWindowInfo`
    has no C typedef yet (`OLGenSaveWindowInfo` locally). The UI
    exports `VisSpecBuildSetEnabledState`, `VisGetVisParent`,
    `VisConvertRatioToCoords`, `VisConvertCoordsToRatio`,
    `VisSetNotRealized` and `VisSendSpecBuild` (`visC.goh`;
    the pixels as ratios of the win group's or field's size, the largest
    ratio for an empty size where the asm divided by zero).
  - The field changing size (`GWNT_HOST_SCREEN_FIELD_SIZE_CHANGE` to the
    application, `cwinClassMisc.goc`): a window not moved or resized
    keeps its bounds as ratios (`MSG_OL_WIN_PREPARE_FIELD_SIZE_CHANGE`,
    `ConvertPixelBoundsToSpecWinSizePairs`), and if the application's
    size changed is placed and sized again from them
    (`MSG_OL_WIN_FIELD_SIZE_CHANGED`). The same keeping happens before a
    window opens again (`OpenWinPrepForReOpen`); made realizable
    (`MSG_SPEC_SET_ATTRS`) or its geometry updated, ratios left in the
    bounds are pixels again first (upstream #1237). Port32 fixes the
    asm: with the position a ratio and the size none, the asm left the
    absolute right and bottom where a size belongs, and the window grew
    by its position at each reopen; Port32 keeps the width and height
    (ctest `library.ui.boot` step 397). A window class scans its
    geometry hints in `MSG_META_INITIALIZE`, as `cwinDialog`. Modal
    popups as in the asm: `WIN_PRIO_MODAL` with a save under, a system
    modal one in `LAYER_PRIO_MODAL` on the screen's window in a layer
    of its block (`GetCoreWinOpenParams`); they ask for the focus with
    `MAEF_MODAL` (else the application's non-modal cache takes the
    request); `OpenWinUpdateModalStatus` tells the system
    (`MSG_GEN_SYSTEM_NOTIFY_SYS_MODAL_WIN_CHANGE`) and the application
    (`MSG_GEN_APPLICATION_NOTIFY_MODAL_WIN_CHANGE`) when one comes to
    the top, goes behind or closes.
  - `OLMenuedWinClass` (`CWin/cwinMenuedWin.goc`,
    `Internal/SpecUI/olMenuedWinClass.goh`), `OLBaseWinClass`
    (`CWin/cwinBase.goc`, `olBaseWinClass.goh`), `OLGadgetAreaClass`
    and `OLTitleGroupClass` (`CComp/copenGadgetArea.goc`,
    `copenTitleGroup.goc`, `olGadgetAreaClass.goh`) and the build
    routine `OLBuildPrimary` (`CSpec/cspecPrimary.goc`, the twelfth
    export of `motif32.gp`): a GenPrimary is a primary window on its
    application, its generic children in the gadget area, those seeking
    the title bar in a title bar group; minimized, maximized and
    restored as the GenDisplay's state says; Motif's primary attributes
    and display hints, maximized on startup, closing (the application
    quits). The build adds a help trigger to the title bar
    (`ATTR_GEN_HELP_CONTEXT`, `GDMT_HELP_PRIMARY`) and a File menu for
    Exit to a primary without one (`HINT_PRIMARY_NO_FILE_MENU` keeps
    it out), both linked upward only and destroyed on unbuild, as the
    asm (a File menu brought up stays on the window list then: only an
    unbuild takes it off). `MSG_OL_WIN_GET_OR_CREATE_TITLE_GROUP` takes a
    `TitleGroupType` (`TGT_LEFT_GROUP`, `TGT_RIGHT_GROUP`: the asm's
    offsets); `MSG_OL_MW_SET_ICON_POS(x, y, slot)`;
    `MSG_SPEC_CHECK_IF_NEEDS_MARGINS(word *margin)` returns Boolean (its
    VisSpecMessages and `MSG_SPEC_VUP_NUKE_GADGET_AREA_MARGINS` are
    imported after those of `olWinClass.goh`). The C
    `MSG_GEN_GUP_CALL_OBJECT_OF_CLASS` has no reply, so the tool area's
    size is asked of the field found by
    `MSG_GEN_GUP_FIND_OBJECT_OF_CLASS`. The UI's
    `MSG_GEN_FIND_MONIKER` finds the moniker of the object or (by
    `MSG_GEN_APPLICATION_FIND_MONIKER`) of the application; of a moniker
    list it takes the entry that fits the search flags and the display
    type best (`VisFindMoniker`, `Vis/visUtilsClass.goc`, exported, in
    `visC.goh`: the score of `VisTestMoniker`, the display type limited
    to standard size and not squished) and copies it as asked
    (`VMSF_COPY_CHUNK`, `VMSF_REPLACE_LIST`): a primary without a
    moniker gets the application's for its title.
  - `OLPopupWinClass` (`CWin/cwinPopup.goc`), `OLDialogWinClass`
    (`CWin/cwinDialog.goc`), `OLReplyBarClass` (`CComp/copenReplyBar.goc`,
    all three in `Internal/SpecUI/olPopupWinClass.goh`) and the build
    routine `OLBuildInteraction` (`CSpec/cspecInteraction.goc`, the
    eighth export of `motif32.gp`): a GenInteraction is a dialog, a
    reply bar or a group by its visibility and the build info its
    generic parents give (OLMapGroup); a dialog is built twice (window
    and button), centered, a command window or (modal) a notice,
    brought up by `MSG_GEN_INTERACTION_INITIATE` and taken down by
    `IC_DISMISS` (also on `IC_INTERACTION_COMPLETE` if single usage or
    modal), its children in a gadget area, title bar groups and the
    reply bar (its own `HINT_MAKE_REPLY_BAR` child, or one it makes for
    a child with `HINT_SEEK_REPLY_BAR`: `OpenCreateChildObject`).
    `OLPWI_udds` is a pointer; the response's ActionDescriptor is
    `OLDWI_responseOD` and `OLDWI_responseMsg` (C has no type for it).
    `MSG_OL_DIALOG_WIN_FIND_STANDARD_TRIGGER(command)` returns the optr.
    A trigger with `ATTR_GEN_DEFAULT_MONIKER` gets the standard moniker
    of the type (the user levels' icons of `cspecLevels.ui`, the help
    monikers) when built; a list given to an object already built is
    resolved to the moniker fitting the display
    (`VisClass` `MSG_SPEC_RESOLVE_MONIKER_LIST`).
    `MSG_GEN_INTERACTION_ACTIVATE_COMMAND` sends the action of the
    command's standard trigger. As the modal window a popup lets the
    mouse into its own window, its child windows and menus not pinned
    (`MSG_META_TEST_WIN_INTERACTIBILITY`; without it no click reached a
    modal dialog). A popup whose button is in a menu (a sub menu)
    updates the menu's separators when it changes usable; a button
    asks its generic object (the popup's, for its button) whether it is
    usable in `MSG_SPEC_MENU_SEP_QUERY`.
    A popup of `HINT_INTERACTION_DISCARD_WHEN_CLOSED` (its own block,
    a link up only) has the block discarded when it is dismissed, once
    the input queue is through and nothing of it is on the active list
    (`MSG_OL_POPUP_DISCARD_BLOCK`, then `MSG_PROCESS_OBJ_BLOCK_DISCARD`
    to the thread at the front of its queue, the block's objects off
    the window list); its next initiate locks the resource as the
    geode holds it (section 8).
    Like the asm, an interaction no generic parent answers the build
    info for becomes a dialog window; a GIV_CONTROL_GROUP in a menu too.
    A reply bar's standard trigger is known by
    `ATTR_GEN_TRIGGER_INTERACTION_COMMAND` alone. A dialog with
    `ATTR_GEN_HELP_CONTEXT` gets the help trigger (`IC_HELP`, last in
    the reply bar, `StandardHelpMoniker` of `cspecHelp.ui`) unless the
    `.ini` hides help buttons; not yet: the help it brings up
    (`MSG_META_BRING_UP_HELP`, the help library).
  - The UI's `GenTriggerClass` (`Library/User/Gen/genTrigger.goc`):
    `MSG_GEN_TRIGGER_SEND_ACTION` sends the action message (with
    `ATTR_GEN_TRIGGER_ACTION_DATA` or the trigger's optr) through
    `MSG_GEN_OUTPUT_ACTION`, or without a destination the
    `ATTR_GEN_TRIGGER_INTERACTION_COMMAND` up the tree, with the generic
    attributes before and after; get and set of the action message and
    destination. The parameter of `MSG_GEN_TRIGGER_SET_ACTION_MSG` is
    `actionMsg` (`message` clashes with goc's own). Built by
    `OLBuildTrigger` (`CSpec/cspecTrigger.goc`, the first export of
    `motif32.gp`) as an `OLButtonClass` (`Internal/SpecUI/
    olButtonClass.goh`, `CButton/copenButton{Build,Class,Common,Color}.goc`):
    its hints (brings up a window, immediate action, default, system
    icon, shortcut placement, expand and clip), its vis parent (a
    title bar, a reply bar or the group the build info gives), the
    Motif double bordered color button drawn from regions (with their
    bounds, as `GrDrawRegionAtCP` takes them), the size from the
    moniker and the insets of its kind, the press, pointer and release
    with the mouse grab, the default and focus exclusives, enabled and
    not, keyboard activation (space, return in a menu), mnemonics and
    accelerators. The moniker code (`CUtils/copenMoniker.goc`:
    `OpenGetMonikerSize`, `OpenGetMonikerPos`, `OpenDrawMoniker` with
    the window mark, the mnemonic underline and the selection cursor)
    and the colors (`OpenGetBackgroundColor` gives both colors in one
    word) are shared with the other gadgets. Methods outside the file
    with `@classdecl` are declared there with `@extern method`, else
    goc puts no entry in the class's table.
  - The standard triggers (`HandleDialogResponses` in
    `CWin/cwinDialog.goc`): by its type a dialog adds GenTriggers for
    OK, Yes and No, Stop, Close, or Apply, Reset and Close (delayed
    properties) to its reply bar unless it has a trigger for the
    command, with the standard moniker if the trigger has none
    (Cancel or Close, OK or Apply by modality and usage). The
    `StandardMonikers` resource of `cspecCUAS.ui` is in goc (uic -g of
    `cspecCUAS.ui` in the Motif build, a resource of `motif32.gp`).
  - The button of a popup the user brings up (`PopupBuildButton` in
    `CWin/cwinPopup.goc`, the popup's non win group build): an
    `OLButton` in the popup's block with the popup as its generic part,
    a master default with `HINT_DEFAULT_DEFAULT_ACTION`, added beside
    the popup's generic siblings (`VisAddChildRelativeToGen`, now
    exported by the UI) in the vis parent the popup gives for its
    button part (`VisGetVisParent` of the popup, as the asm: the
    button has no generic parent of its own); activated it initiates
    the popup. The popup's window type and fixed attributes go to the
    button with `MSG_OL_BUTTON_SETUP(genChunk, winTypeAttrs,
    buildFlags)` (low byte the type, high byte the attributes; the asm
    passed them in dx).
  - Menus (`Internal/SpecUI/olMenuWinClass.goh`,
    `olMenuButtonClass.goh`, `olMenuBarClass.goh`):
    `OLMenuBarClass` (`CComp/copenMenuBar.goc`, an `OLPopout` that
    pops out with `UIWO_POPOUT_MENU_BAR`) is made by a menued
    window when a menu asks for the build info, first among its
    children, horizontal and wrapping, the menus' build info (top
    menus). With `UIWO_COMBINE_HEADER_AND_MENU_IN_MAXIMIZED_WINDOWS`
    (`OpenCheckMenusInHeaderOnMax`) the bar of a maximized window is in
    its header between the icons, instead of the title
    (`OpenWinCheckMenusInHeader`; ctest `library.ui.boot.menuhdr`,
    uiref variant 14: identical to the original). The original does
    not redo the bar's geometry when a window is maximized while it is
    up (`REDO_GEOMETRY_FOR_EXPRESS_MENU` is FALSE) and leaves the
    header empty then; the port's geometry update puts the bar there.
    `OLBuildInteraction` builds a `GIV_POPUP` there as an
    `OLMenuWinClass` (`CWin/cwinMenu.goc`): a menu or sub menu window,
    its items vertical without spacing (sub menu build info for them),
    the group type's standard moniker; brought up by its button at the
    button's corner (`MSG_OL_POPUP_ACTIVATE`, screen coordinates), stay
    up mode with the pre-passive grab (a press outside completes it and
    is replayed), complete on a release outside stay up mode
    (post-passive), dismissed it tells its button. Its button is an
    `OLMenuButtonClass` (`CButton/copenMenuButton.goc`): pressed it
    takes the gadget exclusive and the mouse and opens the menu (the
    parent's other menus closed), released on it the menu stays up,
    pressed again it closes it; activated the menu comes up in stay up
    mode. `OLButtonUseQueryResults`, `OLButtonSetToolboxBasedOnParent`,
    `OLButtonEnsureMouseGrab`, `OLButtonSaveBorderedAndDepressed` and
    `OLButtonDrawNowIfNewState` are shared with it. The menu marks of
    a button (down and right) are drawn from `copenData.asm`'s Motif
    bitmaps, a dark and a light part (swapped when depressed).
  - The mouse in a window (`CWin/cwinPtr.goc`, after `cwinPtr.asm`):
    a press starts the window's grab (`MSG_OL_WIN_STARTUP_GRAB`: the
    post-passive grab; all buttons up `MSG_OL_WIN_END_GRAB` ends it,
    not for a menu in stay up mode) and goes to the child under the
    pointer; a press no child takes on the resize border (the corners
    an icon's size) or the title starts a resize or move, dragged the
    xor frame follows (`ImStartMoveResize`, the frame region in the
    `ResizeRegions` resource: the video driver locks it by handle and
    offset), released the window moves (`MSG_VIS_MOVE_RESIZE_WIN`) or
    its geometry is done again. The pointer image shows what a press
    would start. The pre-passive grab while the pointer is in a window
    (`MSG_META_RAW_UNIV_ENTER`) brings it to the top on a press; key
    presses go to the window's focus. Menus start the grab when they
    come up, as the asm.
  - Keyboard navigation (`Vis/visSpec.goc`, after `visSpecUtils.asm`):
    `VisNavigateCommon` (exported by `ui.geo`, prototype in `visC.goh`)
    answers `MSG_SPEC_NAVIGATION_QUERY` for leaves, composites
    (`NCF_IS_COMPOSITE`) and the root of a window
    (`NCF_IS_ROOT_NODE`), forwards and backwards, menu related or not;
    `VisClass` `MSG_SPEC_NAVIGATE` runs the query round and tells the
    object found (`MSG_SPEC_NOTIFY_NAVIGATION_COMPLETE`). Not yet:
    `HINT_NAVIGATION_NEXT_ID`. In the specific UI
    (`CWin/cwinClassMisc.goc`, after `cwinClassMisc.asm`) the window is
    the root; its `MSG_META_FUP_KBD_CHAR` toggles the menu bar on Alt
    pressed and released alone (the first menu button gets the focus,
    menu related) and leaves it on Escape, moves along the bar with
    left and right and opens a menu with up or down, Tab and the
    arrows navigate the window, Enter activates the default; the rest
    goes up to the window's parent (a menu not pinned: through its
    button, `OpenWinCallParentOfWindow`). Buttons and menu buttons
    answer the query (focusable with a keyboard, drawable and
    enabled; in the menu bar menu related). A menu (`cwinMenu.goc`)
    in stay up mode gives its first item the focus; up and down move
    through the items, left and right go to the neighbouring menu of
    the bar (its button gets the focus and is activated), in a sub
    menu left closes it back to its button and right goes on along
    the bar, Escape completes it; a menu not pinned asks for the
    focus through its button, so the primary's focus is the menu
    while it is up; it holds the remote gadget exclusive while in
    stay up mode. A menu button (`copenMenuButton.goc`) activated by
    the keyboard takes the focus and gadget exclusive first; with the
    focus it is drawn cursored (bordered); right on a sub menu's
    button opens the sub menu. `FlowCheckKbdShortcut` without a
    keyboard driver (the tests) matches by character set, character
    and the modifiers held; a `KS_PHYSICAL` entry only a key of the
    control set (a function key is one key whatever the layout). It
    returns the entry's offset in the table, as the asm.
  - Mnemonics: `VisCheckMnemonic` (`Vis/visSpec.goc`, exported, in
    `visC.goh`) compares the character with the mnemonic of a generic
    object's text moniker without case (`VMO_CANCEL`: the
    application's `MSG_GEN_APPLICATION_TEST_FOR_CANCEL_MNEMONIC`);
    `VisClass` `MSG_SPEC_ACTIVATE_OBJECT_WITH_MNEMONIC` activates an
    enabled generic object that is not a win group and matches, else
    asks its visual children in turn. For Port32 the flags of
    `MSG_SPEC_ACTIVATE_OBJECT_WITH_MNEMONIC` and
    `MSG_SPEC_CHECK_MNEMONIC` are a word (CharFlags and ShiftState), as
    the asm's `dx`: the goc `byte` lost the ShiftState. A window looks
    for a mnemonic with no menu in stay up mode, no Ctrl and the
    system's focus; the menu bar only with Alt or while it has the
    focus; a button or menu button matching is activated as by the
    keyboard (a menu comes up with its first item focused). A menu
    dismissed in stay up mode leaves it (`SVQT_NO_MENU_IN_STAY_UP_MODE`
    to its window): the asm kept the window's
    `OLWMS_HAS_MENU_IN_STAY_UP_MODE` until the next mouse press, so no
    mnemonic worked after a menu closed by the keyboard.
    A key no mnemonic takes may be an accelerator of the window's
    system menu (Alt+F5 Restore, Alt+F10 Maximize, …; Ctrl in a
    display's); uic -g sets `GA_KBD_SEARCH_PATH` on the objects with
    accelerators, as uic did (goc never sets it). An accelerator, a key activation of a button,
    the space in a list, a display's Ctrl+F4/F6 release the menus in
    stay up mode (`OLReleaseAllStayUpModeMenus`, `copenUtils.goc`:
    `MSG_META_ENSURE_NO_MENUS_IN_STAY_UP_MODE` to the application's
    `GAGCNLT_WINDOWS`, a menu passes it to its sub menus; counted by
    `OLCountStayUpModeMenus`: no ink while one is up).
  - The next window (`MSG_OL_APP_NAVIGATE_TO_NEXT_WINDOW`): unless a
    modal window is up, the dialog, icon or base window after the focus
    window on `GAGCNLT_WINDOWS` that may be one
    (`MSG_OL_WIN_CHECK_IF_POTENTIAL_NEXT_WINDOW`: focusable, not "no
    disturb", realized) comes up; the old one goes behind and to the
    end of the list. `GenApplicationClass` keeps the list's order
    (`MSG_GEN_APPLICATION_BRING_WINDOW_TO_TOP`, `_LOWER_WINDOW_TO_
    BOTTOM`). `MSG_GEN_APPLICATION_TOGGLE_CURRENT_MENU_BAR` goes to the
    target's base window, which toggles its menu bar if it is a popout.
  - The popout: `OLPopoutClass` (`CComp/copenPopout.goc`,
    `Internal/SpecUI/olPopoutClass.goh`), a `GIV_POPOUT` GenInteraction
    or a menu bar. Popped out (`MSG_GEN_INTERACTION_POP_OUT`, or an
    unused double click) it is in the group of a dialog of its own, a
    copy of `PopoutDialogTemplate` (`cspecFile.ui`'s `PopoutUI`, its
    output the popout for the pop in trigger) under its generic parent
    (a menu bar's: its display, the display's moniker), where the
    popout was; Motif's toggle hides the dialog and shows it again;
    popped in (`MSG_GEN_INTERACTION_POP_IN`) the dialog is dismissed
    and the popout built again in its place. The state for the state
    file (`ATTR_GEN_INTERACTION_POPPED_OUT`, `..._POPOUT_HIDDEN`, the
    dialog's place through `TEMP_OL_WIN_SAVE_INFO_OBJECT`) is on the
    interaction or a menu bar's display; unbuilt the dialog is
    destroyed. ctest `library.ui.motif` steps 30 to 32.
  - On a tiny screen (`CSF_TINY`) an organizational dialog with a
    window menu does without a reply bar that holds only its dismiss
    trigger (`RemoveReplyBarIfPossible`).
  - The window icon: `OLWinIconClass` (`CWin/cwinWinIcon.goc`, a
    GenPrimary with `HINT_WIN_ICON`: `OLBuildPrimary` builds it so) and
    `OLWinGlyphDisplayClass` (`CWin/cwinGlyphDisplay.goc`, its caption
    in a window of its own; both in `olWinIconClass.goh`). A primary
    minimized makes it the first time under the application (linked
    up only, not saved) with its icon position, state and monikers (the
    icon and abbreviated text the window found when initialized, else
    the application's); the icon is made realizable, takes the focus,
    and the application is lowered (queued). The icon shows its
    picture, opens on top, stays on the field with its caption below,
    tells the primary its place (`MSG_OL_MW_SET_ICON_POS`), and is on
    the application's lists of windows always interactable; a double
    press, Enter or Alt+F5 restores the primary (queued: it takes the
    icon down), the caption is drawn inverted while the icon has the
    focus. Where the geode names no application object (the test) the
    application is the primary's generic parent. Each time a primary
    is minimized its icon gets its monikers again, the caption being
    the document title (the long term moniker, if text and not empty,
    copied before the hiding releases it; not with
    `HINT_DISPLAY_USE_APPLICATION_MONIKER_WHEN_MINIMIZED`), and the
    window list entry shows the document title too, the usual name
    again when it is removed (upstream #1237; step 312). A primary built again
    finds the text that replaced its moniker list, as in the asm: its
    icon then comes from the application's list.
  - The document windows: `OLDisplayGroupClass`
    (`CWin/cwinDisplayControl.goc`, built by `OLBuildDisplayControl`)
    and `OLDisplayWinClass` (`CWin/cwinDisplay.goc`, an
    `OLMenuedWinClass` built by `OLBuildDisplay` on the group, the vis
    parent its `SQT_VIS_PARENT_FOR_DISPLAY` query finds; both in
    `olDisplayGroupClass.goh`, `olDisplayWinClass.goh`). The group has
    a window of its own inside its frame (dark grey, a dither in black
    and white), keeps the focus and target of its displays (target
    level `TL_GEN_DISPLAY_CTRL`), their stagger slots (as the field
    does) and navigation, accelerators and mnemonics. Full sized, its
    displays are maximized in it (no header, the frame outside the
    group's window, the group sized as the first display wants);
    overlapping, they are staggered with their headers; tiled, they
    are placed in columns of about the square root of their number
    (`MSG_GEN_SET_WIN_POSITION` and `_SIZE` as ratios of the parent,
    in pixels; a ratio position lands one pixel up and left as in
    `ConvertSpecWinSizePairsToPixels`); a display selected or brought
    to the top is first among the group's children and takes the
    target. A display in a group has no header, title or system menu
    when maximized; with the target it shows the buttons of its menus
    (`MSG_SHOW_MENU_BUTTON`, adopted by the primary's menu bar) and
    tells the application's `GAGCNLT_APP_TARGET_NOTIFY_DISPLAY_CHANGE`
    list (`NotifyDisplayChange`: its number, name and overlapping) and
    the group's list change; losing it, it hides them. Ctrl+F4 closes a
    display, Ctrl+F6 lowers it and brings up the next. The display of a
    document gets it and its name from the document control
    (`MSG_GEN_DISPLAY_UPDATE_FROM_DOCUMENT`, its
    `DocumentFileChangedParams` as the asm's parameter: `@ifdef
    GEOS_PORT32` in `gDispC.goh`), grabs the model for it while it has
    the target (up to the application) and closes the document instead
    of itself. `OLWinClass`
    has `MSG_GEN_SET_WIN_POSITION`, `_SIZE` and `_CONSTRAIN` now
    (`cwinClassMisc.goc`: the previous bounds and flags while
    maximized). `NotifyDisplayChange` names the display by its number,
    as the asm's `gDCtrlC.def` (`NDC_displayNum`, not an optr).
  - Menu separators: `OLMenuItemGroupClass` (`CComp/copenMenuItemGroup.goc`,
    `olMenuItemGroupClass.goh`), what `OLBuildInteraction` makes of a
    `GIV_SUB_GROUP` in a menu. `MSG_SPEC_MENU_SEP_QUERY` walks the
    menu's visible tree in order (`OLMenuWinClass` starts it after its
    build and on `MSG_SPEC_UPDATE_MENU_SEPARATORS`; `OLCtrl`s pass it
    through their children, items (`OLButton`) ask for a separator
    after them and before the next group): a group with a usable child
    gets a separator above it if something usable is above, and below
    it if something usable follows; its margins make room for them (two
    lines in color, etched; one in black and white; half on CGA), its
    drawing draws them. `HINT_SAME_CATEGORY_AS_PARENT` draws none. An
    item or group made usable or not usable updates the menu's
    separators. In C the query returns the new `MenuSepFlags`; the
    asm's carry (handled) is the existence of the next sibling or first
    child, which the forwarding checks itself.
  - The File menu's Exit: a menu of `GIGT_FILE_MENU` gets a
    `GenTrigger` with `ATTR_GEN_TRIGGER_INTERACTION_COMMAND` `IC_EXIT`
    (linked up only, kept last among its visual children), named "Exit"
    and the application's name with the mnemonic of "Exit", F3 as its
    shortcut, unless the launch model is transparent (without
    `UILO_CLOSABLE_APPS`) and the application is not a desk accessory.
  - The system menu (`CWin/cwinClassCUAS.goc`): a window with
    `OWA_HAS_SYS_MENU` gets a copy of `StandardWindowMenuResource` (a
    display: `DisplayWindowMenuResource`, with Next; uic -g of `cspecCUAS.ui`)
    owned by the window's owner, its output the window. The menu (without
    `UIWO_WINDOW_MENU` only the button that closes the window) is linked
    up to the window and built as a tree; its items get Alt (a display's
    Ctrl, a menu's none) as their shortcuts' modifier; its button,
    unmanaged, goes into the title bar's left end (under the gadget area
    of a primary, as in the asm). Unless there is only a keyboard, the
    minimize, maximize and restore icons of the block are linked up and
    built too. Each time the title bar's geometry is worked out the
    title bar is narrowed by the button, the icons the window wants
    (minimize; maximize, or restore when maximized) and the title bar
    groups, they are sized and placed, the icons not wanted hidden, and
    the items enabled as their icons are (Move and Size as the window
    and `olExtWinAttrs` allow). Unbuilt or destroyed, the window frees
    the block; enabled or not, it tells the button, the menu and the
    icons. The asm used the chunks of the standard block in the display
    one (the same offsets); C looks them up for the block
    (`OpenWinSysMenuObject`). `HINT_SYS_ICON` and
    `ATTR_SYSTEM_MENU_CLOSE` are `OLButtonClass` vardata goc does not take
    on a `GenTrigger`: they are added to the copy (uic -N leaves them out
    of its output: `geos_uic OMIT_VARDATA`). Its pictures and those of
    the user levels, the help triggers and the standard dialogs come
    from the `mkr*.ui` and `bmPin.ui` files by uic -g of `cspecCUAS.ui`
    (the CArt ones made by cvtpcx at build time). uic -g writes a
    gstring's `X label byte` as the number of bytes before it (the size
    of `GSFillBitmapAtCP <(End-Start)>`), decides Esp's `if`/`else` in
    it (its constants given as `DEFINITIONS`, from `cConstant.def`),
    binary numbers in hex, `BM_MASK` as `BMT_MASK`.
  - Moniker lists are reduced to one moniker (an icon if there is one,
    else a gstring, else the text) when a generic object is built
    (`VisSpecBuild`) and before a popup's button is made, as in the asm;
    the moniker copied may come from a data block (`CopyMoniker`,
    `GenCopyChunk` lock it with `MemLock`).
  - The pushpin (`CWin/cwinMenu.goc`, `OpenWinUpdatePinnedMenu` in
    `cwinClassCUAS.goc`): a menu is pinnable unless the user wants the
    specific UI's look only (`UIBF_SPECIFIC_UI_COMPATIBLE`), there is
    only a keyboard, the window options say no, it is
    `HINT_INFREQUENTLY_USED` (the system menu) or a popup list. Built as
    a win group, it gets its pin once: a group linked up to the menu and
    first in it, holding a trigger with `PinMoniker` (generated from
    `cspecCUAS.ui`; the bitmap the asm's gstring pointed to with
    `GR_DRAW_BITMAP_OPTR` is drawn inline, as goc writes no optr in a
    gstring) and `ATTR_GEN_TRIGGER_IMMEDIATE_ACTION`, sending
    `MSG_OL_POPUP_TOGGLE_PUSHPIN` to the menu. Pinned: a command window
    with the focus, movable and titled with its system menu (a menu's,
    without shortcuts), kept partly visible, the pin hidden, its button
    told the menu is down, no grabs, out of stay up mode. Opened by its
    button it is unpinned for the while (its pinned state swapped into
    the previous one, `OMWSS_WAS_PINNED`); dismissed then it is pinned
    again where it was. Dismissed (its system menu's Close) when pinned:
    unpinned and down, the pin back. Port32: the pin group is moved
    first again after the menu's children are built (they went in
    before it); a pinned menu opened by its button is updated at once
    (the asm passed `VUM_NOW` on through a register).
  - The scrollers (`MenuWinScrollerClass` in `CWin/cwinMenu.goc`): a
    menu not pinned that reaches above or below its parent window gets
    an up or a down scroller, each a window of its own (the menu's
    priority and color, 23 pixels high, as wide as the menu inside its
    border) over that end of the parent window with an arrow drawn in
    it; checked when the menu opens, moves or closes (closed then; not
    while the button is down). A press on a scroller moves the menu a
    step (23 pixels) and again after the gadget repeat delay while the
    button stays down; entering it with the button down does the same.
    Moving the focus (or `MSG_OL_MENU_WIN_UPDATE_SCROLLABLE_MENU`)
    scrolls the menu until the focused item is clear of the scrollers.
    The step moves the window past `OLWinClass`'s keeping it visible,
    as the asm called the superclass of `OLWinClass`. Port32: one
    repeat timer per step (the asm started a second one whose
    expiry it then ignored); the item groups' request to scroll comes
    when they are ported.
- **The window list** (`CWin/cwinBase.goc`, `cwinFieldCommon.goc`,
  `cwinFieldInit.goc`, `cwinFieldOther.goc`, `cwinFieldUncommon.goc`,
  `WindowListResource` of `cspecCUAS.ui`): a field with a workspace menu
  copies the window list dialog (`WinListDialog`, Ctrl+Alt+Esc, outside
  any application: `WindowListDialogClass` dismisses itself when it
  loses the target, Escape closes it, Delete closes the selected
  window, the mouse's state is the flow object's) into its block, its
  list's destination the field (`OLTPT_FIELD`). Each usable primary gets
  an entry (`OLWindowListItemClass`, made by
  `MSG_OL_FIELD_CREATE_WINDOW_LIST_ENTRY`), its moniker the window's text
  moniker behind the application's tool icon (a gstring that draws the
  text right of the icon), selected while the primary has the target;
  selected or entered, it brings the primary's geode to the top and the
  window up; `MSG_OL_FIELD_NAVIGATE_TO_NEXT_APP` selects the next entry.
  Unbuilt or detached, the primary's entry goes. ctest
  `library.ui.motif` step 12 checks the entry and opens and dismisses
  the dialog.
- **Not yet.** In `OLWinClass`: the popups, the task
  bar adjustments, the state saved on detach, menus kept beside their buttons and the
  dialog and menu checks in the spacing. In `OLMenuedWinClass` and
  `OLBaseWinClass`: the icon's private data and its window list entry
  (the task bar), the trigger bar, the help trigger and file menu a primary adds,
  the express tool area,
  moniker lists, a double click on the title (the pointer code of
  `cwinPtr.asm`). In the display classes:
  `MSG_GEN_DISPLAY_GROUP_SET_MONIKER`,
  the number of items for the display control, the document
  control's options. In `OLPopupWinClass` and
  `OLDialogWinClass`: the file menu's place, the help
  trigger (its moniker is a picture), pinning a dialog (OPEN LOOK only)
  (done: discarding the block of `HINT_INTERACTION_DISCARD_WHEN_CLOSED`;
  a dialog run by the UI thread takes the UI application's focus with
  its own, `MSG_META_MUP_ALTER_FTVMC_EXCL`). In `OLButtonClass`: the black and white
  buttons (`copenButtonBW`), the menu marks and menu items, the
  keyboard accelerator text, the stay up menus released on activation,
  `MSG_GEN_TRIGGER_REPLACE_PARAMS`. In `cwinPtr.goc`: ink. In `OLMenuWinClass`: a pinned menu restored from
  state (`HINT_INITIATED`: no state yet), cascading sub menus, the express menu, the menu centers,
  `OLMenuItemGroupClass` passing on
  `MSG_META_ENSURE_NO_MENUS_IN_STAY_UP_MODE`. In `OLMenuButtonClass`: the system menu icon, the default
  function (popup lists, their keys and the focus on a text object
  are done; the selection box is not Motif's). In `OLGadgetAreaClass`:
  the display controls its margins look for. In `OLCtrlClass`:
  an OLCtrl in a menu window, the reply bar's extra line when not under
  a dialog, the menu center, mnemonics, the default
  focus broadcast. The other window and gadget classes (and so the windows of
  an application, its standard dialogs, the navigation between its
  windows, the menu bar); the beep of an unwanted key (no sound driver
  in C); the
  options of a field's own category (the specific UI reads `[ui]`);
  the document control's variables.
- **Test.** ctest `library.ui.motif`: the process geode
  `Port32/Tests/Geode/uimotif.goc` makes the system object with
  `[ui] specific = motif`, a screen on the host video driver
  `hostvid` (on Xvfb where the display is X11) and a field, as the UI
  makes them. Checked: the classes; the screen of the driver's page
  and its root window; the field's window on it, the system's focus
  and target and default field; the queries (screen, field, video
  driver, display scheme, vis parents); the stagger slots (taken,
  reassigned, freed); the field's window read back from the display
  in `[ui] backgroundcolor` (blue), then green after
  `MSG_GEN_FIELD_RESET_BG`; lowered, the field gets the system's focus
  and target back. Then an application on the field: an
  `OLApplication`, the geode's input object with its `GeodeWinFlags`,
  built on the field (window, size, parent object); its queries
  (vis parents, display scheme, build info, measurement type); on top
  the field's focus and target; busy, held up and ignored input; the
  gadget timer reaching the process; no longer targetable, the target
  leaves it. The geode has no application object of its own: the
  specific UI asks it for its size while the field comes up. Last,
  generic groups built as OLCtrls (a test class resolves to
  `OLCtrlClass`, there is no build routine for interactions yet): a
  framed group with its moniker above (the flags its hints set, the
  custom spacing, the margins of the frame, the desired and minimum
  sizes, the build info, no spacing between oversized children, drawn
  into a GState) and a delayed toolbox centering its children on their
  monikers (orientation, build flags, spacing, the delayed operation
  query, the centering it asks of its children). Then an `OLWin`
  command window (a test class resolves to an `OLWinClass` subclass)
  under the application: its defaults (type, attributes, stagger and
  as-desired flags); usable with the application realized on the
  field's window, it is built on the application, takes a stagger
  slot at the field's position for it, gets at least its minimum size
  inside the field, a title bar and the margins of a titled resizable
  window, its window opened on the field's; brought to the top it has
  the application's focus; closed, the focus leaves and the slot is
  free again. Last a GenPrimary under the application, built as an
  `OLBaseWin` by `OLBuildPrimary`: its primary attributes (resizable
  only with a mouse; the test has none) and position flags, its icon's
  stagger slot; usable, its window on the field's, staggered and
  extended to the field's right, its gadget area (an
  `OLGadgetArea`, the window's children vertical) holding a generic
  group and a right title bar group (an `OLTitleGroup`, a toolbox)
  holding a group with `HINT_SEEK_TITLE_BAR_RIGHT`; maximized it
  covers the field from -1, -1 (the frame off it) and is neither
  movable nor resizable, restored it has its size again; minimized it
  is closed (the branch minimized), restored it opens again; not usable
  it closes and frees its slot. Then dialogs (`OLBuildInteraction`): a
  command dialog under the application, built twice, centered on the
  field, closed until initiated, its group in the gadget area, a
  toolbox in the left title bar group and its own reply bar last (an
  `OLReplyBar` under the dialog holding a group); dismissed it closes
  and is not realizable, initiated it opens again and stays when
  complete; a modal notification is a notice (not closable, not
  minimizable, single usage) with a reply bar it made for a group
  seeking one, and closes when complete. Then GenTriggers in a
  dialog (`OLBuildTrigger`): `OLButton`s in the gadget area, bordered
  and enabled, sized from moniker and insets, the window mark for
  `HINT_TRIGGER_BRINGS_UP_WINDOW`; a dismiss trigger seeking the reply
  bar is there and the dialog's standard trigger; pressed it is
  depressed with the mouse grab, moved out it comes up, released in it
  it sends its action (the test waits for it at the process, the
  optr as parameter or the action data); disabled it sends none; the
  action message and destination got and set; the immediate dismiss
  trigger closes the dialog. Last the standard triggers: a command
  dialog's Close (last in its reply bar, gone when not usable), a
  notice's OK, an affirmation's Yes (the default, completing it) and
  No, delayed complex properties' Apply (first), Reset (both disabled)
  and Close, each with its standard moniker. And a dialog the user
  brings up inside a dialog: its `OLButton` (window mark, enabled) in
  the host's gadget area, activated it opens the dialog; the host not
  usable, the button goes. Then menus: a primary with two menus gets
  its menu bar (first among its children) holding their
  `OLMenuButton`s (one menu named by its group type); pressed, a menu
  comes up with its item (an `OLButton` in a menu), released on the
  button it stays up; the other button pressed closes it and opens its
  own; a press outside a menu in stay up mode closes it and is
  replayed; activated, the menu is up in stay up mode; complete it
  goes and the button looks as before. Then the mouse in a window
  (made resizable: the test has no mouse, so the UI is keyboard only):
  a click on the title moves nothing, a drag moves the window by the
  pointer's way, a drag at the bottom right corner resizes it, all
  buttons up end the grab; a sub menu's button in an open menu has its
  right mark, whose pixels the test checks on the screen (it finds the
  mark's row within one of the button's center). The test loads no fonts, so monikers have no height
  there.
- **Test.** ctest `library.ui.boot` (`test_ui_boot.c`, the process
  geode `Port32/Tests/Geode/uiboot.goc`): the UI booted with `[ui]
  specific = motif` and the host display starts `uiboot`
  (`execOnStartup`); its application and primary are built by Motif
  and realized. The primary holds a display group with two displays
  (the first with a menu), all on the application's windows list.
  Checked: full sized, both displays maximized in the group's window
  (in the primary's), the first with the target, the notice naming it,
  its menu's button shown; overlapping, staggered with headers; the
  second selected takes the target and is on top, the first's menu
  button hidden; tiled, side by side at half the group's width and its
  full height; full sized again; Ctrl+F6 brings the first back on top;
  the first not usable, the second has the target. A Tools menu: a
  group between two items has separators above and below it and room
  for them, a group with `HINT_SAME_CATEGORY_AS_PARENT` none; the items
  around it not usable, its separators go, one back, its one comes
  back (and the geometry after it). A File menu gets Exit last ("Exit
  Boot", F3, `IC_EXIT`, not a generic child). The primary's system menu:
  a copy whose output is the primary, its menu linked up only, its moniker
  list reduced to a picture, six items with Alt, Restore and (keyboard
  only: no icons) Maximize off, Close on; its button in the title bar's
  left end, the title bar starting after it. With a mouse
  (`[input] keyboardOnly = false`): the minimize and maximize icons at
  the title bar's right end; maximized by its icon the restore icon
  shows instead, restored by that one. The File menu's pin: first,
  shown, its moniker reduced to the picture; pressed, the menu stays up
  pinned, titled, with its system menu, the pin hidden; opened by its
  button it is not pinned and has no system menu button shown, closed
  it is pinned again; closed by `MSG_OL_WIN_CLOSE` it goes down
  unpinned, the pin back. The Tools menu is `HINT_INFREQUENTLY_USED`
  (no pin). A Long menu, 1000 pixels of it a group with `HINT_FIXED_SIZE`:
  below the screen's bottom it has the down scroller over the bottom of
  the field and no up one; pressed, it goes up a step and gets the up
  scroller too; its last item focused, it scrolls up till that item is
  clear; down, the scrollers' windows are closed. Detached, `uiboot`
  and the UI's process go and Motif is unloaded. New blocks (and
  semaphores) belong to the current thread's process
  (`KernelOwnerNow`), not to the geode last loaded.
  Doc 2 holds a radio group and two check boxes: OLItemGroups, OLItems
  and OLCheckedItems, the initial selections shown, at least a diamond
  high; the second radio item activated is selected (the first not),
  down selects the third, the second check box activated is selected;
  the radio group's two changes are applied once (the second apply
  finds it no longer modified), the check boxes' once; the items drawn
  with their state. Doc 2's popup list (minimize size, display current
  selection) is in a menu window outside Doc 2's generic children; its
  button opens a popup list, has the down mark, shows "Small" and is as
  wide as the list; down on the button selects "Very large" (applied,
  shown); space opens the list, its first item activated and the list
  closed: "Small" again, applied a second time.
  The test boots from a GEOS top of its own (`GUBTOP` beside the
  program: `geos.ini`, Berkeley in `USERDATA/FONT`, `vidmem.geo`)
  through `KernelBoot`, so the monikers have their text and the
  geometry its sizes; Doc 2 fits a screen of 640 x 480 (the scrollbar
  and the lists side by side) as well as the 1024 x 768 of ctest.
  Doc 2's glyph is an `OLGlyphDisplay` as large as its text, wider with
  a longer moniker, not enabled; the separator below it two pixels high
  and as wide as the display.
  Doc 1, usable again (step 46), has two `GenText`s (steps 47 to 50):
  one line to edit with a moniker (an `OLText` in a frame, in its
  composite, as wide as its hint with the margins) and several lines to
  show (no frame, wrapped at its width). The first takes the focus,
  text is typed up to its maximum length, the generic object is
  modified; Enter sends the status and then the apply message; not
  enabled and enabled again; the second grows with more text. With
  more text than fits (step 51) the one line scrolls: the cursor at
  the right edge, Home and End, text deleted at the end.
  Two `GenGadget`s (step 52): one of the test's own class, sized and
  drawn by it, and a composite with a trigger in it; the window's
  default focus is the text with `HINT_DEFAULT_FOCUS`, found through
  the controls (`MSG_SPEC_BROADCAST_FOR_DEFAULT_FOCUS`), not the
  trigger before it. A dialog from a template (steps 53 and 54):
  `UserCreateDialog`, `UserDoDialog` answered by a timer that presses
  "Yes" while a message to the process waits, `UserDestroyDialog`.
  Standard dialogs (steps 55 to 58): a question with two triggers of
  its own and both arguments in its text, answered "no"; an error
  nobody waits for, its response sent to the process.
  A spin gadget (steps 59 to 65): a `GenValue` of 0 to 20 is an
  `OLValue` with its text area left of a scrollbar of two arrows; a
  press on the first arrow steps the value, modified and applied by the
  queue; a press in the text gives it a text object on the item's
  chunk with the cursor there, a typed digit goes in (no letters, no
  more than two characters) and is the value when asked for; the up
  key steps, Shift with it goes to the maximum; a value set by the
  application is shown and not modified; the focus elsewhere, the text
  object is gone; the focus by the keyboard selects all the text, a
  typed digit replaces it and is applied when the focus goes.

  **Compared with the original** (`Port32/tools/uiref-cmp.sh`): the
  objects of `uiboot.goc` are also built as a plain 16-bit application
  (`uiref-gen.py`: the same resources, with the original goc and pmake)
  and run in the original GEOS on DOS (`geosrun.sh`); the port shows the
  same variant (`UIBOOT_REF`, `uiboot-shot.sh -ref`: the product's font
  and `[motif options]`, steps 101 to 109) and both screens land side by
  side in `Local/shots/cmp<v>.png`.  Variants: the two documents
  maximized, the standard dialog, the popup list open, the File, Tools
  and Long menus opened by a click on their buttons, the down arrow on
  the closed popup list.  What it found and what was fixed: the File
  menu goes first in the menu bar; `[motif options]` `lightColor`,
  `darkColor`, `selectColor` and the title bar colors are read; a new
  text object has the system's font and size
  (`TextGetSystemCharAttrRun`, `UserGetLoadedSpecificUI`); the gadget
  area has no margins beside a display group or menu bar
  (`CheckForDispControls`); a system icon is a child of the window, not
  of its gadget area; an `OLCtrl` in a menu is `OLCOF_IN_MENU` (no
  moniker, border or minimum size, the menu's orientation), so a popup
  list's items stand below each other without the list's moniker and
  arrows on the closed list only move the focus item; menu items are as
  wide as the menu's widest moniker and keyboard accelerator
  (`MSG_SPEC_GET_MENU_CENTER`, `OLMenuCalcCenters`) and show the
  accelerator ("F3"); the Exit trigger is built enabled
  (`VisSendSpecBuild`).  A second round: the two halves of a click on
  a menu button are queued (`@send, forceQueue`), else a pointer event
  of the real mouse comes between them and the button loses its grab
  (the original then cursors the first item just as the port does); a
  menu kept on the screen is moved off its button
  (`OpenWinCheckMenuWinVisibilityConstraints`, `AvoidMenuOverlap`);
  `windowOptions`, `expressOptions` and `helpOptions` are read from the
  field's category (`GOP_category`, `[uiFeatures]` in the product's
  ini: no window menu, only the close button), not from `[ui]`; system
  icons and toolbox buttons have the single border (`SystemCBR`); a
  scrollbar is built without an xor'ed elevator
  (`OLSBI_xorElevOff = NO_XOR_ELEVATOR`; a twisted one showed a dotted
  line below its arrows).  With that the windows of the variants are
  the same pixel for pixel but for the mouse pointer and one thing kept
  different on purpose: a trigger inside a `GenGadget` composite.  The
  asm (`copenButtonBuild.asm`) reads `OLCI_buildFlags` of the generic
  parent without checking its class; an `OLGadgetCompClass` object has
  no such field, so the read lands in its Gen part (`GI_link`) and a
  chunk handle decides whether the button counts as in a toolbox
  (`OLBF_TOOLBOX`).  The port asks only an `OLCtrlClass` parent and
  draws the normal button.

## 13z. The text library (`Library/Text`, P6)

`text.geo` in C, beside the asm (`text32.gp`; the files next to the asm
they follow). `VisTextClass` is declared in `Objects/vTextC.goh` as in
DOS16; the internals are in `Library/Text/textInt.goh`. The port goes by
the modules of the asm; what is there:

- **Storage** (`TextStorage/tsExternal.goc`, `tsParams.goc`,
  `tsReference.goc`): the text of a small object is a chunk of the
  object's block, null terminated (`VTI_text`), in bytes. An object of
  a resource that names no text gets its empty chunk on first use. A
  **text reference** (`TextReference`) names text to read or a buffer
  to write: a pointer, a chunk (`TRT_OPTR`) or a block (`TRT_BLOCK`).
  A chunk or block written to is made as large as the text with its
  null (always, not only with `VTGTRF_RESIZE_DEST`); a chunk of the
  object's own block is fine either way.
- **The replacement** (`Text/textMethodSet.goc`: `VisTextReplace`,
  `MSG_VIS_TEXT_REPLACE_TEXT`): every change replaces a range by the
  text of a reference (`VisTextReplaceParameters`); a range starting at
  `VIS_TEXT_RANGE_SELECTION` is the selection, `TEXT_ADDRESS_PAST_END`
  the end of the text (`TextAttr/taRange.goc`), a count with
  `INSERT_COMPUTE_TEXT_LENGTH` in its high word the reference's length.
  A change that would pass `VTI_maxLength` is refused (the message
  returns TRUE), or the insertion cut with `VTRF_TRUNCATE`. The
  selection follows (`VTIF_ADJUST_TYPE`: normal, a paste, a quick
  transfer). `VTRF_USER_MODIFICATION` marks the object modified by the
  user, a replacement without it not modified; the object tells itself
  when that changes (`MSG_META_TEXT_USER_MODIFIED`,
  `MSG_META_TEXT_NOT_USER_MODIFIED`) and when it becomes empty or no
  longer is (`MSG_META_TEXT_EMPTY_STATUS_CHANGED`). Replacing all, the
  selection, appending (`..._PTR`, `..._OPTR`, `..._BLOCK`) and deleting
  (`MSG_VIS_TEXT_DELETE_ALL`, `MSG_VIS_TEXT_DELETE_SELECTION`,
  `MSG_META_DELETE`, `MSG_META_DELETE_RANGE_OF_CHARS`) set one up; the
  same text set again by `MSG_VIS_TEXT_REPLACE_ALL_PTR` only clears the
  modified state.
- **Reading** (`Text/textMethodGet.goc`): `MSG_VIS_TEXT_GET_TEXT_RANGE`
  (the range cut to the text), all the text into a buffer, a chunk or
  a block (allocated where none is given), the selection into a buffer.
- **The selection** (`TextSelect/tslMain.goc`) as offsets:
  `MSG_VIS_TEXT_SELECT_RANGE` (`_SMALL`, `_ALL`, `_START`, `_END`),
  kept within the text and in order; `MSG_VIS_TEXT_GET_SELECTION_RANGE`,
  `MSG_VIS_TEXT_GET_RANGE`.
- **The object** (`Text/textInstance.goc`, `textMethodInstance.goc`): a
  new object is editable and selectable, empty, with the default
  attributes and no limit; the maximum length (a shorter one cuts the
  text and keeps the selection in it), features, state, filter, output,
  margins.
- **The character attribute** (`TextAttr/taCharAttr.goc`): one for the
  whole object so far. `VTI_charAttrRuns` is a default record
  (`VisTextDefaultCharAttr`: font, size, bold, italic, underline, one
  of 16 colors; `VTSF_DEFAULT_CHAR_ATTR`) or the chunk of a
  `VisTextCharAttr`; an attribute a record can say is kept as one and
  its chunk freed. `MSG_VIS_TEXT_SET_CHAR_ATTR_BY_DEFAULT`,
  `MSG_VIS_TEXT_SET_CHAR_ATTR`, one field (`MSG_VIS_TEXT_SET_FONT_ID`,
  `..._POINT_SIZE`, `..._FONT_WEIGHT`, `..._FONT_WIDTH`, `..._COLOR`,
  `..._GRAY_SCREEN`, `MSG_VIS_TEXT_SET_TEXT_STYLE`: the same bits to set
  and to clear toggle them, superscript and subscript exclude each
  other); `MSG_VIS_TEXT_GET_CHAR_ATTR`, with `VTGAF_MERGE_WITH_PASSED`
  compared with the passed attribute (`VisTextCharAttrDiffs`). For an
  object with a single attribute the range of these messages is not
  looked at; with runs it is (below). A default record with a font
  number beyond the table is Berkeley (the asm read past its table).
  After a change the lines are made again and drawn, the object is
  user modified and gets `MSG_VIS_TEXT_ATTRIBUTE_CHANGE`, a generic
  one `MSG_VIS_TEXT_UPDATE_GENERIC` (ReflectChangeUpdateGeneric); the
  notifications of the change are not sent yet.
- **Character attribute runs** (`TextAttr/taRunLow.goc`,
  `taRunManip.goc`, `taElement.goc`, `taStorage.goc`, `taRunQuery.goc`,
  each beside its asm file):
  `MSG_VIS_TEXT_CREATE_STORAGE` with `VTSF_MULTIPLE_CHAR_ATTRS` makes
  `VTI_charAttrRuns` a run array (a chunk array of
  `TextRunArrayElement`: position, token; the last one at
  `TEXT_ADDRESS_PAST_END`) and an element array of `VisTextCharAttr`
  (`TRAH_elementArray`), chunks of the object's block; the object's
  attribute becomes the one run's (its chunk is freed). Objects of a
  resource with `@RUN_ARRAY_HEADER` and their elements work as they
  are. Text has the attribute of the last run that starts at or
  before it; an element counts the runs (and the insertion token) that
  use it. A change of a range splits the runs at its ends, changes or
  replaces each run's element and joins equal neighbours
  (ModifyRunWithoutUndo, CoalesceRun); at a cursor inside the text it
  sets the **insertion token** (`ATTR_VIS_TEXT_CHAR_ATTR_INSERTION_TOKEN`)
  that the text typed there gets; a new selection drops it. Before
  every replacement the runs move (UpdateRun: deleted runs go, later
  ones shift, a carriage return after a deletion and a paragraph's
  start keep theirs; a replacement takes the attribute of the replaced
  text). `MSG_VIS_TEXT_GET_CHAR_ATTR` gives the attribute at a cursor
  (the insertion token, else to the right at a paragraph's start and at
  the end of the text, else to the left) or of the run at a range's
  start, with the differences of all runs in the range and
  `CA_NULL_ELEMENT` for more than one. `MSG_VIS_TEXT_SET_CHAR_ATTR_BY_TOKEN`,
  `MSG_VIS_TEXT_ADD_CHAR_ATTR` (it returns the token: the C header said
  `void`), `MSG_VIS_TEXT_REMOVE_CHAR_ATTR`, `MSG_VIS_TEXT_GET_RUN_BOUNDS`.
  Lines are calculated and drawn run by run, the cursor with the
  attribute typing would get. **Paragraph attribute runs**
  (`VTSF_MULTIPLE_PARA_ATTRS`) start at paragraphs: a change widens its
  range to whole paragraphs (`TA_GetTextRange` with
  `VTRC_PARAGRAPH_CHANGE`; `VTRC_CHAR_ATTR_CHANGE` takes the carriage
  return at a paragraph's end), joined paragraphs keep the first one's
  attribute, each line is calculated with its paragraph's
  (`T_EnsureCorrectParaAttr`). Their elements have their tabs, so they
  are of variable size: the kernel exports `ElementArrayAddElementSized`
  (`chunkarr.h`, Port32 only; `Tools/kexports`). The runs of a large
  object are a huge array of `TextRunArrayElement` in its VM file whose
  directory is a `TextLargeRunArrayHeader`; their elements are in an
  LMem VM block of the file (`TLRAH_elementVMBlock`, the array at
  `VM_ELEMENT_ARRAY_CHUNK`), as are a small object's whose
  `TRAH_elementVMBlock` is set. `TextRuns` in `taRunLow.goc` names
  either kind of run array; the `TA_Runs*` routines work on it. Not
  yet: type and graphic runs.
  ctest `library.text` (steps 13 and 14).
- **Port32 changes in the C API.** The block of
  `MSG_VIS_TEXT_REPLACE_ALL_BLOCK`, `MSG_VIS_TEXT_REPLACE_SELECTION_BLOCK`,
  `MSG_VIS_TEXT_APPEND_BLOCK` and `MSG_VIS_TEXT_GET_ALL_BLOCK` is a
  `MemHandle` (a word cut 32-bit handles). There are no segments, so no
  `TRT_SEGMENT_CHUNK`. `MSG_VIS_TEXT_GET_TEXT_RANGE` takes its reference
  by value: a chunk or block it allocates is not seen by the caller
  (use `MSG_VIS_TEXT_GET_ALL_OPTR`, `MSG_VIS_TEXT_GET_ALL_BLOCK`).
- **The paragraph attribute** (`TextAttr/taParaAttr.goc`): one for the
  whole object so far, a default record (`VisTextDefaultParaAttr`,
  `VTSF_DEFAULT_PARA_ATTR`) or the chunk of a `VisTextParaAttr` with
  its tabs. For a calculation it is made physical: margins and tabs in
  pixels from the left edge of the text (inside `VTI_lrMargin`), the
  right margin a position; the text is never narrower than
  `VIS_TEXT_MIN_TEXT_FIELD_WIDTH`, a one line object as wide as a
  paragraph may be. The messages of `taParaAttr.asm` and `taAttr.asm`
  change it: the whole attribute (`MSG_VIS_TEXT_SET_PARA_ATTR`,
  `..._BY_DEFAULT`, `..._BY_TOKEN`), margins, line spacing, leading,
  space on top and bottom, default tabs, tabs (`MSG_VIS_TEXT_SET_TAB`,
  `..._CLEAR_TAB`, `..._MOVE_TAB`, `..._CLEAR_ALL_TABS`), attributes
  (justification), background, border, hyphenation, drop cap, keep,
  prepend characters, paragraph number; `MSG_VIS_TEXT_GET_PARA_ATTR`
  with the differences (`VisTextParaAttrDiffs`). A single attribute is
  kept as a default record while one says it (as the asm, a right
  margin of `VIS_TEXT_MAX_PARA_WIDTH * 8` counts as the record's 0).
  The bits of `MSG_VIS_TEXT_SET_HYPHENATION_PARAMS`,
  `..._DROP_CAP_PARAMS` and `..._KEEP_PARAMS` are taken by their names
  in the C prototype (the asm's frame has set and clear the other way
  round). Borders are not drawn yet.
- **Measuring in the kernel** (`Library/Kernel/Graphics/
  graphicsTextObject.c`, `graphics.h`): `GrTextObjCalc(gstate,
  TOC_vars *)` fits a field (the text up to a tab or the end of the
  line) into `TOCE_areaToFill` and says where it breaks: at a tab, the
  null, a carriage return, else at the last word start that fits, a
  hyphen, or the character that overflowed; with the line's height and
  baseline. `GrTextPosition` finds the character nearest a pixel
  position. The structures are C ones; the callbacks are C functions
  that get the structure: style (`TextMetricStyles *`, offset,
  `const char **text`, returns the count), graphic, hyphen, tab
  (returns TRUE for no tab stop), height. Not yet: kinsoku, DBCS,
  character justification.
- **Lines** (`TextLine/tlSmallStorage.goc`, `tlCommonCalc.goc`): the
  chunk array `VTI_lines` of `LineInfo`, each with one `FieldInfo` per
  tab and one more. A line is calculated field by field; fields are
  placed by their tab (ruler tabs, the default tabs, a tab's own
  width; left, center, right, anchored); the height adjusted for
  leading, line spacing, the space around paragraphs, a one line
  object; the line justified (`LI_adjustment`, `LI_spacePad`). A line
  is named by its number; `TL_LineCalculate(LICL_vars *, flags)`.
- **Calculation** (`Text/textCalc.goc`): the lines exist once the
  geometry is valid (`MSG_VIS_NOTIFY_GEOMETRY_VALID`, or
  `MSG_VIS_OPEN` for an object placed by hand whose geometry is not
  invalid). Every replacement calculates them again
  (`TextRecalc(o, start, inserted, deleted)`): all lines of the small
  object, not only those from the change on; a line is marked
  `LF_NEEDS_DRAW` if it changed, the change touches it, a line above
  changed height or other text came to stand in it. `VTI_height` is
  the sum. `MSG_VIS_TEXT_GET_LINE_INFO`, `..._GET_LINE_FROM_OFFSET`,
  `..._GET_LINE_OFFSET_AND_FLAGS`, `MSG_VIS_TEXT_RECALC_AND_DRAW`.
- **Drawing** (`Text/textGState.goc`, `textMethodDraw.goc`): the
  cached gstate (`VTI_gstate`, counted; of the window when realized).
  `MSG_VIS_DRAW` draws the lines in the mask with the gstate passed,
  moved inside the margins and clipped there: each line on the wash
  color (unless `VTF_TRANSPARENT`), field by field with
  `GrDrawTextField`. After a calculation the marked lines are drawn at
  once (`TextScreenUpdate`).
- **The selection on the screen** (`TextSelect/tslInvert.goc`,
  `tslCursor.goc`, `TextLine/tlCommonPosition.goc`): a range is
  inverted line by line if the object is the system's target or has
  the focus; a cursor stands at `VTI_cursorPos` and is drawn by the
  specific UI (`SPIR_DRAW_TEXT_CURSOR`:
  `void SpecDrawTextCursor(optr, GStateHandle)`, the gstate at the
  baseline with the font there; Motif inverts a line one pixel wide).
  Every change of the text or the selection takes the selection off
  the screen and shows it again (`EditUnHilite`, `EditHilite`,
  `VTIF_HILITED`); `MSG_VIS_DRAW` draws it over the lines. The cursor
  flashes by one-shot timers (`MSG_VIS_TEXT_FLASH_CURSOR_ON`/`_OFF`,
  40 ticks each) if the UI wants that (`UIBF_BLINKING_CURSOR`).
- **Focus and target** (`TextSelect/tslMethodFocus.goc`): with
  `MSG_META_GAINED_SYS_FOCUS_EXCL` the object keeps its gstate, shows
  its cursor and grabs the keyboard, till it loses the focus;
  `MSG_META_GAINED`/`LOST_TARGET_EXCL` and `..._SYS_TARGET_EXCL`
  (`TEMP_VIS_TEXT_SYS_TARGET`) show or hide the range. The output is
  told (`MSG_META_TEXT_GAINED_FOCUS` and the others).
- **Keys** (`Text/textMethodInput.goc`, `TextSelect/
  tslKbdShortcuts.goc`): `MSG_META_KBD_CHAR` inserts text in place of
  the selection as the user's change, or does the function the
  specific UI binds the key to. `SPIR_GET_TEXT_KBD_BINDINGS` is
  `const KeyboardShortcut *SpecGetTextKbdBindings(word *count, const
  word **functions)`: the shortcuts for `FlowCheckKbdShortcut` and the
  `VisTextKeyFunction` of each (not the asm's one table of both).
  `UserCheckAcceleratorChar` and `UserCheckInsertableCtrlChar`
  (character, flags, state; the UI library) tell text from shortcuts.
  The functions: moves by character, word, line and paragraph, to the
  ends of the line and the text, the same adjusting the selection,
  deleting backward and forward by the same units, select word,
  deselect; `MSG_VIS_TEXT_DO_KEY_FUNCTION`. A cursor is placed by its
  offset, so at the end of a wrapped line it would be at the start of
  the next: End and the moves up and down stop one character before.
  What is not for the object goes up (`MSG_META_FUP_KBD_CHAR`); a one
  line object reports Enter, one without tabs Tab.
- **Mouse** (`TextSelect/tslMethodMouse.goc`): the small messages are
  made large. A press puts the cursor at the nearest valid position
  (or grows the selection to it with adjust or extend), takes the
  gadget exclusive and the large mouse, the focus (click to type) and
  the target (`VTS_TARGETABLE`). A double press goes on to the next
  selection type: word, line, paragraph, then all the text. After
  `MSG_META_(LARGE_)DRAG_SELECT` the pointer events select by the
  selection type, never less than the press selected (a line
  selection without a section or page break at its end); a one line
  object scrolls and bumps the mouse along. The release sets the goal
  position, tells the controllers and stops an active search or spell
  check. Over a selectable object the pointer is the specific UI's
  (`SpecGetTextPointerImage`, exported by Motif now). Port32: the small
  `MSG_META_DRAG_SELECT` and `MSG_META_END_SELECT` are handled like
  the large ones (the asm had only the large ones, after its large
  grab); the selection is redrawn as a whole (`UpdateSelectedArea`
  inverted the difference); no ink (no pen), no handwriting macros,
  no right to left.
- **Quick transfer** (`TextTrans/ttQuick.goc`): a press of the
  move/copy button in the selection starts one (copy only from an
  object that is not editable) and lets the mouse wander; over a text
  object the feedback is nothing over the transfer's own selection or
  where the item cannot be pasted, a move in its own object, else a
  copy (the move and copy functions force one); the release pastes
  the item there as one undo chain ("Quick Move", "Quick Copy"), the
  window and the application brought to the top, and ends the
  transfer. A move deletes the original: in its own object just before
  the paste replaces (`QuickMoveSpecial` from `ttReplace.goc`, also
  `MSG_VIS_TEXT_PREP_FOR_QUICK_TRANSFER`), in another by a classed
  `MSG_VIS_TEXT_DELETE_SELECTION` to the source. Port32: the paste's
  `pasteFrame` (a word, the asm's stack frame) is
  `TT_QUICK_PASTE_FRAME` for a release's paste, whose parameters
  `ttQuick.goc` keeps meanwhile (on that thread); a refused replacement
  is not told, so the old selection is not selected again then.
- **Filters** (`Text/textFilter.goc`): a replacement with
  `VTRF_FILTER` (what the user types or deletes) is checked character
  by character against `VTI_filters`: no spaces, no tabs
  (`MSG_META_TEXT_TAB_FILTERED`), a Return in a one line object
  (`MSG_META_TEXT_CR_FILTERED`), upper case, and the filter class
  (`VTFC_ALPHA` to `VTFC_DOS_CHARACTER_SET`, the asm's groups of
  characters; dates, times, numbers and DOS characters by the kernel's
  `LocalIs...Char`); then against the ranges of
  `ATTR_VIS_TEXT_CUSTOM_FILTER`. With `ATTR_VIS_TEXT_EXTENDED_FILTER`
  the object decides: `MSG_VIS_TEXT_FILTER_VIA_REPLACE_PARAMS`,
  `..._VIA_CHARACTER` (0 refuses, another character replaces) or
  `..._VIA_BEFORE_AFTER` (the replacement made in a copy of the text
  chunk). One character refused refuses the whole replacement. As in
  the asm only text passed by a pointer is filtered, and upper case
  (or a replaced character) is written into the caller's text.
  `C_GRAPHIC` is always refused (no graphics yet).
- **A one line object scrolls** (`Text/textScrollOneLine.goc`):
  `VTI_leftOffset` moves the line so that the cursor (the end of the
  selection that moves) is inside the object, after a replacement, a
  change of the selection and when the geometry is valid. Text that
  fits lies where its justification puts it; wider text leaves no room
  after its end. `MSG_VIS_TEXT_SCROLL_ONE_LINE` does it for a position.
  Port32: the line is drawn again (the asm moves the bits with
  `GrBitBlt`); the left offset is 0 from the start (the asm's
  `INITIAL_LEFT_OFFSET` 0x8000 only tells "never on the screen").
- **Geometry** (`Text/textMethodGeometry.goc`): what the specific UI
  asks: `MSG_VIS_TEXT_GET_LINE_HEIGHT`, `..._GET_MIN_WIDTH`,
  `..._GET_SIMPLE_MIN_WIDTH`, `..._GET_AVERAGE_CHAR_WIDTH` (of the
  font of the character attribute), `..._GET_ONE_LINE_WIDTH`, and
  `MSG_VIS_TEXT_CALC_HEIGHT`: the height the text needs at a width,
  with the top and bottom margins. With `cacheResult` the object is to
  become that wide: height and width are kept (`VTI_height`,
  `VTI_lastWidth`), lines of another height are thrown away and made
  again when the geometry is valid. Port32 calculates all lines into a
  line storage of its own for it. After a change on the screen a
  height other than before is told to the object itself
  (`MSG_VIS_TEXT_HEIGHT_NOTIFY`, with the margins).
  `MSG_VIS_TEXT_SET_WASH_COLOR` and `..._GET_WASH_COLOR` set and read
  the background.
- **The selection shown** (`Text/textOutput.goc`):
  `TextCallShowSelection` puts the cursor's or the offset's place in
  view unless it is in the window already: a one line object scrolls
  itself, the others send `MSG_VIS_TEXT_SHOW_SELECTION`, which asks the
  view (`MSG_GEN_VIEW_MAKE_RECT_VISIBLE`). The key functions, the
  selection of a range, a replacement and gaining the target show it.
- **The notifications** (`TextAttr/taNotify.goc`): `TA_SendNotification`
  builds a block per kind (`MSG_VIS_TEXT_GENERATE_NOTIFY`) and sets it
  as the status of the application's GCN list, as the asm's table
  orders them; only the target (or with
  `ATTR_VIS_TEXT_NOTIFY_EVEN_IF_NOT_TARGETED`); losing the target sends
  the null status. `MSG_META_UI_FORCE_CONTROLLER_UPDATE` too.
  `MemIncRefCount`/`MemDecRefCount` take a zero handle as the asm does.
- **Overstrike mode and smart quotes** (`Text/textMethodManip.goc`,
  `textMethodInput.goc`): in overstrike mode a typed character replaces
  the one after a cursor; the key function toggles it only when the UI
  allows it (`UserGetOverstrikeMode`, `[ui] overstrikeMode`, read when
  the UI attaches). Smart quotes (`VTF_ALLOW_SMART_QUOTES`, `[text]
  smartQuotes`) open after a space or bracket and at the start, else
  close; the quotes come from `[localization] quotes` (the text
  library's entry, `Text/textEntry.goc`).
- **Scrolling a view on whole lines** (`Text/textScroll.goc`):
  `MSG_VIS_TEXT_GET_SCROLL_AMOUNT` takes the `TrackScrollingParams`
  (the C header said dx and cx, which the asm never read), asked by
  `OLTextClass`'s `MSG_META_CONTENT_TRACK_SCROLLING`.
- **Paragraph borders and backgrounds** (`TextLine/tlBorder.goc`,
  `Text/textBGBorder.goc`, `TextLine/tlCommonDraw.goc`): a border's
  room is taken off the margins and added to the height of the
  paragraph's first and last line; no top or bottom between two
  paragraphs with the same border unless the inner lines are drawn;
  shadows and double lines as the asm.  The paragraph's own background
  fills the inside of its border when its gray screen is not SDM_0.
  In a calculation the border below a line is that of the text after
  it (the asm kept what a line drawn before left there).
- **Tab lines and leaders** (`TextLine/tlTabLine.goc`,
  `tlTabLeader.goc`): a tab with a line width has a line in the
  border's color beside it (before a left, center or anchored tab,
  after a right one); a tab with a leader fills the room before its
  field on the baseline with a line, dots or bullets in the tab
  character's attributes.  Both are moved by the text's scrolling
  (`VTI_leftOffset`) like the fields; the asm moved the tab line by the
  object's left edge and margin, which the gstate already holds, and
  left the scrolling out of the leader.
- **Large objects.** A `VisLargeTextClass` object
  (`TextRegion/trVariables.goc`, `trLargeText.goc`) is made large by
  `MSG_VIS_LARGE_TEXT_CREATE_DATA_STRUCTURES`: its text chunk is freed,
  and the text is a huge array of characters ending in a null
  (`TextStorage/tsLarge*.goc`). The array is in `VTI_vmFile`
  (`MSG_VIS_TEXT_SET_VM_FILE`), or else in the file its block belongs to
  (`T_GetVMFile`). The `TS_*` routines go to the large variant on
  `VTSF_LARGE`. A pointer from `TS_LockTextPtr` is given back with
  `TS_UnlockTextPtr`. The kernel's style callbacks (calc, position,
  draw) keep the text they last locked in a `TextLockState` and release
  it at the next callback and when done. Unlike the asm, the characters
  "after" a large pointer leave out the null, as a small object's do.
  The runs of a large object are huge arrays too (`taRunTrans.goc`).
- **Lines and regions of large objects.** A large object's lines are a
  huge array of variable-size elements (`LineInfo` and its fields;
  `TextLine/tlLarge*.goc`). A line is reached by `TL_LineLock`, which
  returns a pointer to it, and given back by `TL_LineUnlock`.
  `TL_LineRelock` refreshes that pointer after something that can move
  the block, and `TL_LineDirty` marks the line changed. A line's top and
  its text count from the first line of its region. The regions are
  `VLTI_regionArray`, a chunk array of
  `VisLargeTextRegionArrayElement` with each region's line and
  character counts and its height (`TextRegion/trLarge*.goc`). Their
  positions depend on the display mode. In page mode a region sits at
  its own spatial position. Condensed mode stacks the regions by their
  size; galley and draft mode stack them by their calculated height and
  `VLTI_regionSpacing`. In the draft modes the regions are
  `VLTI_draftRegionSize`. A region may have a path (`VLTRAE_region`, a
  DB item: its rectangle, then the region relative to that rectangle's
  top); a line is as wide as the path beside it (GeoWrite's text wrap,
  13by), not in the draft modes. The calculation
  (`Text/textCalcObject.goc`) fills the regions one after another. A line that does not fit below
  the lines before it starts the next region, and so does a paragraph
  with `VTPAA_COLUMN_BREAK_BEFORE`. The lines that are to stay with it
  go along, as in the asm's `HandleGroupedLines`: the last lines of a
  paragraph (`VTKI_BOTTOM_LINES`), its first lines (`VTKI_TOP_LINES`
  with `VTPAA_KEEP_LINES`), a whole paragraph
  (`VTPAA_KEEP_PARA_TOGETHER`), and the last line of a paragraph kept
  with the next (`VTPAA_KEEP_PARA_WITH_NEXT`). The region's first line
  never goes. A paragraph whose last lines would start a region with
  fewer lines than are to be kept takes lines of the region before
  along (`CheckAndHandleOrphanProblem`). After a column break the next
  line starts the next region. After a section break it starts the
  first region of the next section, and the rest of the break's
  section is given up. A large object keeps the two breaks in its line
  flags; a small one makes them carriage returns. The next region is
  made if needed (`MSG_VIS_LARGE_TEXT_APPEND_REGION`). After the last
  region with text in a section, `MSG_VIS_LARGE_TEXT_REGION_IS_LAST`
  removes the rest of that section. Unlike the asm, VisLargeText's
  default handler deletes only the regions of that section (the asm
  deletes all after it; an application with sections handles the
  message itself). A section break in the last section goes on in a
  region of the same section; the asm would run past the regions. A
  change of the total height sends `MSG_VIS_TEXT_HEIGHT_NOTIFY`, which
  sets the content's document bounds. Drawing, inverting and the
  cursor move the gstate to each region (`TR_RegionMoveGState`,
  between `GrSaveState` and `GrRestoreState`); a small object's gstate
  that `TR_RegionTransformGState` left at its region (showing the
  selection, the notifications) is not moved a second time.
  Unlike the asm, all the lines are calculated again after a change,
  not only up to where they meet the old ones. When lines before the
  one that did not fit have to go along, the region (or the region
  before, for the orphan case) is calculated again from its top up to
  them; the asm takes their heights off instead. Not done yet:
  `MSG_VIS_LARGE_TEXT_REGION_CHANGED` from a subclass.
- **The clipboard of the text** (`TextTrans/`). `MSG_META_CLIPBOARD_COPY`
  stores the selection in the clipboard file as a transfer item with
  one `CIF_TEXT` format: a `TextTransferBlockHeader` (a VM tree) whose
  `TTBH_text` is a huge array of the characters and their null. The
  item is as wide as the paragraph (a one-line object: as its text) and
  as high as the object. `[text] transferLimit` (in KB) cuts the range,
  with a warning. `_CUT` copies, then deletes. `_PASTE`
  (`MSG_VIS_TEXT_REPLACE_WITH_TEXT_TRANSFER_FORMAT`) replaces the
  selection as the user's change. A refusal beeps, because there is no
  `MSG_GEN_APPLICATION_DO_STANDARD_DIALOG` in C yet, and the C message
  does not report it (the asm's carry). `NSSC_pasteable` is set when
  the normal item has text, or a gstring for an object with graphics.
  `TextAllocClipboardObject` and `TextFinishWithClipboardObject` give
  an application a large object whose text array becomes the format.
  An object with multiple character or paragraph attributes puts its
  runs into the format: `TTBH_charAttrRuns` and `TTBH_paraAttrRuns`
  are huge arrays starting at 0, with their elements in
  `TTBH_*Elements` (`TextAttr/taRunTrans.goc`). A paste gives them to
  the new text if the object has multiple attributes of that kind;
  otherwise the text takes the attributes at its place. A paragraph
  attribute starts at the first paragraph that begins in the paste, so
  the paragraph pasted into keeps its own. A copied element's style is
  `CA_NULL_ELEMENT`. The asm also adds runs at the paste's paragraph
  edges for style sheets; those are left out, because without styles
  they repeat their neighbour. The element blocks stay LMem blocks: the
  kernel's `VMCopyVMChain` and `VMFreeVMChain` treat an `HF_LMEM` block
  as the end of its chain (`VMem/vmemChain.c`), so the asm's
  `MakeTransferFormatNotLMem` is not needed. A cut and a paste are
  each one undo chain. Graphics
  and the name/type/style arrays come later.
- **References.** Text is copied from and to all kinds of references:
  pointer, chunk, block, VM block, DB item and huge array
  (`tsReference.goc`). A destination is first resized to the text plus
  its null (`TS_ResizeReference`); a huge array is emptied first instead
  (`ZeroHugeArray`). A destination that is not given is allocated: a VM
  block, a DB item (`DB_UNGROUPED` allowed) or a huge array in the
  reference's file. `MSG_VIS_TEXT_REPLACE_ALL_`, `_SELECTION_` and
  `APPEND_` work with `VM_BLOCK`, `DB_ITEM` and `HUGE_ARRAY`, and
  `MSG_VIS_TEXT_GET_ALL_VM_BLOCK` and `_DB_ITEM` are ported.
- **Style sheets** (`TextAttr/taStyle.goc`, `taStyleMerge.goc`,
  `taStyleDesc.goc`, `taStyleStrings.goc`, `UI/uiTextStyleSheet.goc`)
  on the styles library (§13ac): `VTSF_STYLES` makes the style array
  (`ATTR_VIS_TEXT_STYLE_ARRAY`, a name array in a chunk or in a VM
  block for large objects); the `MSG_META_STYLED_OBJECT_*` methods
  define, redefine, apply, return to base, delete, describe, save,
  recall and load style sheets; the merge and description tables of
  character and paragraph attributes are C functions with `offsetof`
  instead of field offsets; a run's element with `CA_NULL_ELEMENT`
  takes its style's. `MSG_VIS_TEXT_LOAD_STYLE_SHEET_PARAMS` takes a
  `StyleSheetParams *` and a flag (`taC.goc`:
  `MsgVisTextLoadStyleSheetParams`). The character and paragraph
  notifications carry the checksums, the style and style sheet
  notifications are sent. Kept from the asm: a relative leading was
  subtracted from the wrong register and is described as it is; a
  description digit count the asm left as garbage is `DESC_ALL_DIGITS`.
  Defining and applying a style suspend the object, applying one is
  an undo chain.
- **Undo** (`TextUndo/tuMain.goc`, `tuStrings.goc`; the
  `GenProcessClass` undo chains of `User/Proc/procUndo.goc`): an object
  with `VTF_ALLOW_UNDO` adds an action to the process's chain for each
  replacement (the deleted text and the inserted range, in a VM chain
  in the undo file: small in one block, large in a huge array), for
  each change of attribute runs (the old runs of the range in a huge
  array, `TA_AppendRunsInRangeToHugeArray`; undone by deleting the
  range's runs and restoring the saved ones), and keeps one action for
  typing while the cursor stays (characters appended, backspaced ones
  prepended; `TU_NukeCachedUndo` when the selection moves, the target
  goes, or a whole paragraph or the text is deleted by the keyboard).
  `MSG_META_UNDO` plays an action back with the object suspended and
  adds its redo action; the unsuspend is queued. The chain titles are
  the asm's strings (`UndoStrings`). `UndoActionDataUnion` gets
  `UADT_OPTR` (Port32 only, `gProcC.goh`): the asm passed an optr in
  the two words of the flags. The run API's insert and delete leave
  the element references to the caller (`TA_ElementAddRef`,
  `TA_RemoveElement`).
- **Suspension** (`Text/textSuspend.goc`): `MSG_META_SUSPEND` and
  `_UNSUSPEND` count (`ATTR_VIS_TEXT_SUSPEND_DATA`); the first suspend
  unhilites and starts an undo chain (ended at the last unsuspend
  unless something else started one). While suspended a replacement
  still makes its lines again (the asm collected the range for the
  unsuspend); an attribute change waits and the unsuspend makes all
  lines again. Drawing, the notifications and showing the selection
  wait for the unsuspend.
- **`TextStyleSheetControlClass`** (`UI/uiTextStyleSheet.goc`): the
  style sheet controller on the text's GCN lists, its attribute list
  (`TextStyleSheetControlUI`, uic -g of `UI/uiManager.ui` with that
  resource only) added to the define and the modify box. `vTextC.goh`
  gets the asm's name `TSF_LEADING_RELATIVE` for `TSF_SPACING_RELATIVE`
  (Port32 only), which the .ui file uses.
- **The paragraph and character controllers** (`UI/uiTextStyle.goc`,
  `uiFontAttr.goc`, `uiJustification.goc`, `uiParaSpacing.goc`,
  `uiLineSpacing.goc`, `uiDefaultTabs.goc`, `uiMargin.goc`,
  `uiParaAttr.goc`, `uiDropCap.goc`, `uiHyphenation.goc`; the dialog
  class of `uiUtils.goc`; helpers of the asm files they were in:
  `uiTextStyle.goc` the list and range helpers, `uiFont.goc`
  `GetFeaturesAndChildBlock`, `uiBorder.goc` the 13.3 rounding,
  `uiDropCap.goc` `SetParaAttrCommon` and the nibble ranges). Their UI
  is uic -g of `UI/uiManager.ui` (`UI/uiManagerUI.goh` declares
  `TextSuspendOnApplyInteractionClass` and `LeadingTypes` for it).
  - The messages their gadgets send are declared with the gadget's
    prototype in `tCtrlC.goh` (Port32 only: `GEN_VALUE_APPLY_MSG`,
    `GEN_ITEM_GROUP_APPLY_MSG`, `..._STATUS_MSG`,
    `GEN_BOOLEAN_GROUP_APPLY_MSG`), since goc packs the parameters by
    the declaration; the asm's register names say the same.
  - A text message goes out recorded with its parameters
    (`@record null::MSG_VIS_TEXT_SET_...` or `@record VisTextClass::`
    as the asm's class) as the controller's action,
    `GenControlOutputActionEvent` (section 13x). The range is the
    selection (`VIS_TEXT_RANGE_SELECTION`, end 0). A word that the
    prototype calls `BBFixed` (space on top and bottom, track kerning)
    goes as its two bytes.
  - The feature tables are filled at the first `GET_INFO` (goc has no
    constant chunk handles), bit 0 first.
  - Not taken over: the text style controller's features list named
    the all caps entry for small caps and the other way round; its
    extended style change tested the indeterminate booleans for the
    button style; `MSG_DCC_SET_DROP_CAP` took the number of selections
    for the bits changed (nothing changed): the bit is
    `VTPAA_DROP_CAP`, as hyphenation passes its bit. Character
    justification (DBCS) is not built.
  - `taAttr.goc` gets the asm's char attribute messages it lacked:
    smaller and larger point size, pattern, background color, gray
    screen and pattern, track kerning. `ReflectChange` sends the
    standard notifications as the asm's `ReflectChangeWithFlags` (they
    were missing after an attribute change; while suspended they wait
    for the unsuspend).
  - uic -g: a word pair `<x>Frac`, `<x>` of a .ui class (GenValue's
    value, minimum, maximum, increment) is one `WWFixedAsDWord` for
    goc; `GSDrawText`/`GSDrawTextAtCP` are written as goc's macro and
    a string; a gstring moniker without a color (DC_TEXT) gets goc's
    default. goc takes a mnemonic that is not in the text as uic does
    (`VMO_MNEMONIC_NOT_IN_MKR_TEXT`, the character after the null).
  - The kernel's `LocalGetString` copies the string and its null only
    (it padded to the size, `LOCAL_DISTANCE_BUFFER_SIZE` for
    `LocalDistanceToAscii`, and so wrote past a GenValue's 31 byte
    text buffer: the gstate handle of `copenValue.goc` beside it).
- **The font, point size, border, tab and text count controllers**
  (`UI/uiFont.goc`, `uiPointSize.goc`, `uiBorder.goc`, `uiTab.goc`,
  `uiTextCount.goc`), as the paragraph and character controllers.
  - The point size list's entries get the numbered monikers of the
    asm ("1. 9 Point"): the prefix moniker (with its mnemonic) and the
    feature's name, counted over the sizes present, through
    `MSG_GEN_REPLACE_VIS_MONIKER_OPTR` from a temporary chunk.
  - The font lists are built from `GrEnumFonts` (outline fonts, the
    hints `ATTR_FONT_CONTROL_*_LIST_FONT_TYPE`, the UI font first with
    `ATTR_FONT_CONTROL_INCLUDE_UI_FONT`) or from the custom menus
    `fontmenu`/`fonttool` (4 hex digits per font ID) in the object's
    .ini category or `[system]`, and rebuilt on
    `GCNSLT_FONT_CHANGES`. They need the UI's `UserCreateItem`,
    `UserAddItemToGroup` (`User/userListUtils.goc`) and
    `UserGetInitFileCategory` (`userUtils.goc`), which in Port32 take
    the object (`optr`) where the asm took `*ds:si`; the old C stub of
    `UserGetInitFileCategory` passed the buffer there.
  - The border controller's simple borders carry the width in
    `BCBF_WIDTH` of the identifier; `BorderTypes` and `BCBorderFlags`
    are in `uiManagerUI.goh` for uic -g. `uiBorder.ui` gives the
    sides' boolean group an item group's status message, which esp
    numbered as `BGROUP_UNUSED`: never sent, and uic -g leaves it out
    (`-N <class>:<vardata>`, `OMIT_VARDATA` of `geos_uic`).
  - The tab controller keeps a copy of the paragraph's tabs for its
    dynamic list; its `MSG_GEN_APPLY` sets the tab. Not taken over:
    the asm searched the selected tab with the offset of
    `VTPA_numberOfTabs` for the count, tested a pointer for the clear
    all feature and read the type of no tab for the line gadgets.
  - The text count controller clears the counts, asks the output for
    a count notification and keeps the application busy until the
    output has done it (`MSG_META_DISPATCH_EVENT` as an action).
- **The text ruler** (`Ruler/`: `rulerClass.goc`, `rulerDraw.goc`,
  `rulerMouse.goc`, the class declared in `rulerManager.goc`;
  `tRulerInt.goh`), TextRulerClass on VisRulerClass of the ruler
  library (`library ruler` in `text32.gp`): on the application's list
  of text rulers and the paragraph attribute list of its content while
  open; the margins, tabs and default tabs of the notification's
  paragraph drawn below the ticks (the right margin kept as a position
  from the left); the mouse sets, moves, copies and clears tabs and
  moves the margins through classed events to the target text, with
  the pointer images of what moves.
  - The bitmaps and pointer images (`rulerManager.ui`, resource
    `RulerBitmapUI`) come through uic -g (`rulerManagerUI.goh` the
    prolog, with `GOC_PointerDef` for the images' headers). uic -g
    joins the lines of a structure that goes on over more lines (the
    `PointerDef <...>` with a comment a field). The bitmaps are at
    odd addresses in their chunk: they are copied before drawing.
  - `TRI_selectedObject` stays the offset of the margin or tab in
    `TRI_paraAttr` (-1 for both margins at one place).
  - `tCtrlC.goh` under `GEOS_PORT32`: the instance defaults of the
    paragraph attributes zero (`{0}`, `{}`) without missing braces;
    `TRCCF_ROUND` and `TRCCF_IGNORE_ORIGIN` are 2 and 1 as the asm's
    record of two bits (the C header had the attributes' bits, so the
    controller never found its features).
  - Not taken over: the release compared the in-bounds flag and the
    flags with the press position instead of the release position (a
    move within the slop did not count as a click); the rounding in
    inches took the rounding value and the remainder as bytes (off at
    the scales under 75%) and read past its table at scales from
    187.5% to 200%; the selected tab's message went with the range
    written into the mouse data. Without a window (a ruler never
    shown), losing the gadget exclusive sets no pointer image.
  - The text ruler controller (`UI/uiTextRuler.goc`) keeps its
    attributes (in the .ini file) and sends them as the status of the
    text rulers' GCN list.
- **Not yet.** Extended styles, hyphenation, graphics, ink; the
  selection into a VM block, DB item or huge
  array, search and spelling, the color controllers.
- **Test.** ctest `library.text` (`test_text.c`, the process geode
  `Port32/Tests/Geode/textobj.goc`): text objects of a resource (with
  and without a text) and an instantiated one, of a subclass that
  counts what the object tells itself; the text read, appended to, the
  selection replaced and moved by changes before it, replacements by
  the user and not, deleted and filled again, ranges read, the
  selection set and deleted, text from and to chunks and blocks, the
  maximum length, the instance data, the character attribute as a
  record and as a chunk; the lines (booted with Berkeley): word wrap,
  right, centered and full justification, a carriage return, a tab,
  lines going away; the sizes for the geometry and the height at a
  width, asked and cached; the filters (classes, spaces, tabs, upper
  case, a range, by character); step 37 a large object's lines kept
  together over its regions (a paragraph's first and last lines, a
  paragraph kept together or with the next, a column break before it)
  and column and section breaks. ctest `kernel.draw` measures fields
  (`GrTextObjCalc`, `GrTextPosition`); `library.ui.boot` has a text
  object in a view's document (steps 40 to 45): drawn with it and
  after a change; with the focus its cursor, a range, typing over it;
  keys passed to the content (text, cursor keys, selecting, deleting,
  Enter and Backspace); the mouse (press, drag, release, double
  press); steps 367 to 369: the selection types of double presses,
  dragging by words, a quick move within the text. The controllers: steps 333 to 356 (test_ui_boot.c boots
  with the TrueType driver and Cooper Black for the font lists), the
  text ruler controller 361 to 364. The text ruler: ctest
  `library.ruler` steps 9 to 11 (`rulerobj.goc`).
- **The region at a point** (`MSG_VIS_TEXT_REGION_FROM_POINT`,
  `MSG_VIS_LARGE_TEXT_REGION_FROM_POINT`): under `GEOS_PORT32` both
  take `(VisLargeTextRegionFromPointParams *retValue, PointDWFixed
  *point)`: the asm's `ss:bp` in, `cx` (region or `CA_NULL_ELEMENT`),
  `ax`, `dx` (the position relative to the region) out.
  `TR_RegionFromPoint(o, x, y, &relX, &relY)` returns the relative
  position too (NULL pointers allowed). A large object scans its
  regions as the asm (`LargeRegionFromPoint`): page mode each region's
  own place, else stacked; a region takes its spacing below it; the
  first region with the point counts, an empty one gives none; the
  relative position is cut to 16 bits (0 below, 0xffff above). The
  regions are rectangles (no `GrTestPointInReg` on `VLTRAE_region`
  yet). ctest `library.text` step 61.
- **DB items with styles** (`TextStorage/tsLoadSave.goc`):
  `MSG_VIS_TEXT_SAVE_TO_DB_ITEM_WITH_STYLES` and
  `MSG_VIS_TEXT_LOAD_FROM_DB_ITEM_WITH_STYLES` (the grobj library's text
  objects). The item goes to the file of the transfer arrays; the
  character and paragraph runs carry the tokens of the transfer's
  arrays (`StyleSheetCopyElement`), the graphic runs those of
  `VTSSSP_graphicsElements`, each new graphic's chain a branch of the
  graphic tree (the dword at `VTSSSP_graphicTreeOffset` of
  `VTSSSP_treeBlock`; Port32 makes it a real VM tree, `VM_CHAIN_TREE`,
  where the asm left the link 0). With `xferFile` the transfer's arrays
  are made (style, character, paragraph, graphics). Loading relocates
  the transfer's graphics once from the tree (`TT_RelocateGraphics`,
  `VTSSSP_treeBlock` cleared) and maps the tokens back. Objects without
  runs use the plain messages. The load message's `StyleSheetParams *`
  must be the `VTSSSP_common` of a `VisTextSaveStyleSheetParams` (its
  graphics fields are read, as in the asm). Layout of the item as the
  plain save: flags, size words, text and run arrays are DOS16's bytes
  (`TextRunArrayElement` packed to 5 bytes, section 14.2); a DOS16 item
  loads as it is. `TRAH_elementArray` is written 0 (the asm wrote the
  VM file's handle) and ignored on loading. ctest `library.text` steps
  62 and 63 (63: a page of a 16-bit help file).

## 13aa. The sound library (`Library/Sound`, P6)

`sound.geo` in C beside the asm: `soundCommon.c` (entry, driver,
exclusive access), `soundResident.c` (the player in the timer
interrupt), `soundVoiceAllocation.c` (voices and DACs by priority),
`soundDriver.c` (songs, notes, music streams, sample streams),
`soundMixer.c`, `soundUI.goc`; the structures in
`CInclude/Internal/soundCtl.h`, the sound driver's functions in
`CInclude/Internal/soundDrv.h`.

- **The driver**: at its attach the library loads `[sound] synthDriver`
  from `SYSTEM\SOUND`, else `standard.geo` (protocol 3.0), and asks it
  for its voices, DACs and abilities (`DRE_SOUND_QUERY_DEVICE_CAPABILITY`;
  its `DR_farPtr` is the strategy of the streams to its DACs, else the
  stream driver's). Without a driver every routine returns
  `SOUND_ERROR_EXCLUSIVE_ACCESS_GRANTED`, as in the asm. The sound
  driver's functions keep the asm's registers in `DriverRegs`.
- **The library is no driver any more.** `sound.gp` made it a driver too
  (`DR_SOUND_*`), for its own routines only; `sound32.gp` is
  `library, single` with the entry numbers of `sound.gp`. The asm's
  register routines and their C stubs (`SOUNDALLOCMUSIC`, ...) are the
  same C routines under both names, the old names (`SoundAllocSimple`,
  ...) too. The stream driver is imported as a library.
- **Routines that took registers only** have C prototypes in `sound.h`
  under `GEOS_PORT32`: the mixer (`SoundMixerGetSourceCount`, `MapSource`,
  `Get/SetSourceVolume`, `Get/SetEffectLevel`, ...; a level pair is the
  asm's al/ah), the voice and DAC managers (`SoundVoiceManager*`,
  `SoundDACManager*`) for sound drivers.
- **The table of sounds**: a timer routine and a stream notification get
  a word of data, which holds no pointer. The library keeps its sounds in
  a table (a fixed block of its own) and passes the place
  (`SBS_slot`, new in `SoundBasicStatus`).
- **Handles in songs**: `GE_SEND_NOTIFICATION` and `GE_V_SEMAPHORE` take
  a 32-bit handle in two words (`GeneralNotification(msg, handle,
  chunk)`, `GeneralVSemaphore(sem)`; the events are 12 and 8 bytes).
  Code that patches the handle word of such an event (GeoLadder's
  `sndwork.goc`) must write both.
- **Instruments** are `table << 16 | patch` (`SVS_instrument`); the
  driver gets the patch in si and the table in bx.
- **Timing**: an event's delta (ms, ticks, or 64th notes times the
  tempo) starts a one-shot timer from the timer routine (section 11);
  waits longer than 65535 ms go in periods, as in the asm.
- **The end of a song** unlocks the block as its `EndOfSongFlags` say and,
  with `DESTROY_ON_EOS`, sends `MSG_USER_FREE_SOUND_HANDLE(sound)` to the
  UI (queued from the interrupt; the parameter is the block's handle).
- **Sample streams**: the stream to a DAC has the size the driver asks
  for; the library writes without blocking and writes the rest when told
  there is room (`SoundWriterNotification`, a routine notification at
  threshold 0); a change of format waits until the DAC has read all.
  No DMA page check.
- **Fixes over the asm**: `SoundVoiceActivate` sorts the active list by
  the priority (the asm compared the segment of dgroup); freeing a
  playing song silences it first; `SoundDisableSampleStream` leaves the
  stream drained (the asm left its semaphore taken, so the next format
  change waited for good); `SoundFreeSampleStream` that leaves the block
  to a waiting writer gives back the mutex (the asm kept it: deadlock).
- **Not yet**: the GPC master volume of the ini file. The UI's side
  (`UserStandardSound`, freeing finished sounds by type) is in section
  13x. The driver on the host's audio is `hostsnd.geo` (section 7.9).

ctest `library.sound` with the test driver `tsnddrv` (4 voices, 1 DAC,
logs every call with its tick): the driver of the ini file and its
abilities; a song of two voices with ms, tick and tempo deltas (the
envelopes, the voices on and off at their times, the voices given back,
the block unlocked); a semaphore V'd by a song; a note played,
reallocated and played again; a song stopped (silenced, nothing more)
and played again, freed while playing; priorities (an urgent note takes
a voice of a background song, a lazy one gets none); exclusive access;
a music stream written in two parts, the second up to the end of the
song; a non-blocking write into a full stream; a sample stream with an
unsupported format, and 300 bytes through the DAC's stream of 64 read by
the test as the hardware would; the master volume.

## 13ab. The clipboard (`Library/User/User/userTransfer.goc`, P6)

- **Items.** The normal, quick and undo transfer items, each a VM block
  with a `ClipboardItemHeader` (its formats, each a VM chain) in some
  VM file. `ClipboardQueryItem` holds an item until
  `ClipboardDoneWithItem`; an item replaced while it is held waits in
  the free list and is freed with its last holder.
- **`TransferBlockID` is 64 bits** (`clipbrd.goh` under
  `GEOS_PORT32`): the 32-bit file handle above the 16-bit block, as
  `BlockIDFromFileAndBlock` makes it. `ClipboardGetItemInfo` returns
  the source as an `optr` (the C header said `dword`).
  `ClipboardFreeItem` and `ClipboardFreeItemsNotInUse`, exported by the
  asm without a C prototype, have one.
- **`ClipboardTestItemFormat` is TRUE when the item has the format**,
  as the SDK's C binding (`userC.asm`), so C applications written for
  16-bit GEOS keep working; the asm routine's carry is set when it is
  missing. Code translated from the asm tests it with the sense turned.
- **The clipboard file** (`SP_PRIVATE_DATA` "Clipboard") keeps the
  normal item from one session to the next, without its owner and
  source. The UI opens it when it starts the system (truncated when
  the state files are deleted) unless `[ui] noClipboard` is set, and
  closes it when the system object has detached. The header holds
  64-bit optrs, so the file is the port's own: one whose item does not
  fit (a header block too small, a bad format count, a missing chain)
  is truncated.
- **Quick transfer** (`userQuick.goc`). The routines of
  `userQuick.asm` with the C prototypes of `clipbrd.goh`; the state is
  guarded by a semaphore that is let go while the source is told
  (`MSG_META_CLIPBOARD_NOTIFY_QUICK_TRANSFER_FEEDBACK`, `..._CONCLUDED`,
  sent, not called). The pointer images (`pDefaultMoveCopy`, `pMove`,
  `pCopy`) are chunks of the UI's `Strings` resource
  (`Gen/genPathUtils.goc`). Port32:
  - `ClipboardQuickTransferRegionInfo` (under `GEOS_PORT32`):
    `CQTRI_region` is an optr (the region's block handle, its offset
    in it), a 32-bit handle not fitting a dword's high word;
    `CQTRI_strategy` is not used, the XOR region goes to the default
    video driver (`DR_VID_SET_XOR`, `DR_VID_CLEAR_XOR`);
  - `QuickTransferCursor`, the type the feedback message names, is a
    `ClipboardQuickTransferFeedback` (`clipbrd.goh`);
  - `ClipboardHandleEndMoveCopy` without a grab returns the
    `UIFunctionsActive` it was given (made a copy for a copy only
    transfer); the asm returned the `ClipboardQuickNotifyFlags` it had
    ended the transfer with there.
  `VisContentClass` calls `ClipboardHandleEndMoveCopy` for
  `MSG_META_END_MOVE_COPY` (with the active grab: the cursor away, the
  functions it returns sent on; without: the transfer ends with nothing
  done), `VisClass` ends it with `CQNF_NO_OPERATION`. Test: ctest
  `library.ui.vis` steps 15 and 16.
- **Not yet:** the clipboard sent to and received from another machine
  (`ClipboardRemoteSend`, `ClipboardRemoteReceive`).

## 13ac. The styles library (`Library/Styles`, P6)

- **A C interface of its own.** `styles.goh` had stubs only ("not yet
  implemented"); under `GEOS_PORT32` every routine has C parameters.
  A routine of the asm that worked on the object in `*ds:si` takes an
  `optr`, and so do the substitution callbacks. A description buffer
  is a pointer and the space left (`TCHAR **ptr, word *left`). The
  callbacks of `StyleSheetParams` (`stylesh.h`) and the tables of
  `StyleSheetCallDescribeRoutines` and `StyleSheetCallMergeRoutines`
  hold C function pointers.
- **The parameter structures of the messages** (`SSC*Params`) start
  with the `ClassStruct *` of the styled class, as the asm's did with
  its far pointer; the `MSG_META_STYLED_OBJECT_*` messages take them by
  pointer (on the stack in the asm).
- **`StyleElementHeader`** in memory: the `NameArrayElement` (4 bytes),
  the base style, the flags, 6 reserved bytes, 4 bytes private to the
  object (like the text's `TextStyleElementHeader`), the attribute
  tokens, packed to the DOS16 layout (section 14.2): the tokens at 17,
  `STYLE_ELEMENT_HEADER_SIZE` is 17; a name array of styles has 14 + 2
  bytes per attribute array as data, the name after it.
- **`StyleChunkDesc`**: the handle is 32 bits. `STYLE_CHUNK_NOT_IN_OBJ_BLOCK`
  in the chunk handle (bit 0) still marks a memory block (`MemLock`)
  rather than an object block (`ObjLockObjBlock`); with a VM file the
  block is a VM block (`VMLock`).
- **Dirty VM blocks.** The asm made VM blocks LMem blocks for a while so
  that `ObjMarkDirty` worked on them; the port marks the arrays it
  changed dirty when it unlocks them (`VMDirty`), the object's and the
  transfer's apart: copying a style to the clipboard does not dirty the
  document.
- **The optimization block** of copying (what a token became) is an
  LMem block whose header holds the chunks of its lists; the asm had
  them at fixed chunk handles.
- **The saved style** (`StyleSheetSaveStyle`) is an object block with a
  style array and attribute arrays as the asm made it; it goes to the
  reply object with `MSG_STYLE_SHEET_SET_SAVED_STYLE` (a `MemHandle`).
- **The strings** come from `UI/uiStyleSheet.ui` (`ControlStrings`, uic
  -g).
- **`StyleSheetControlClass`** (`UI/uiStyleSheet.goc`): the
  controller's UI (`StyleSheetControlUI`, `StyleSheetControlToolboxUI`,
  the tool monikers) comes from `uiStyleSheet.ui` through uic -g; the
  moniker resources are LMem blocks in `styles32.gp` (the asm declared
  them `ui-object`). The `MSG_SSC_*` messages of the lists, the file
  selector and the texts take the parameters of their prototypes
  (`GEN_ITEM_GROUP_APPLY_MSG`, `GEN_DYNAMIC_LIST_QUERY_MSG`,
  `GEN_FILE_SELECTOR_NOTIFICATION_MSG`; `styles.goh` includes those
  classes' headers), `SSCTempAttrInfo` gets the asm's
  `SSCTAI_styleFlags`. Kept from the asm: the name of the define box is
  cleared with each style change. Not taken over: `MSG_SSC_SELECT_STYLE`
  set the stack pointer instead of lowering it; a define without extra
  UI passed whatever was on the stack as its OD (0 now).
- **uic -g** writes a `GenFilePath` given with its disk only with an
  empty path (`Tools/uic/outgoc.c`), as the asm's default; C warned of
  the missing field.

## 13ad. The ruler library (`Library/Ruler`, P6)

- **Beside the asm, flat:** one C file per asm file (`rulerDraw.goc`,
  `rulerGrid.goc`, ... `ui*.goc`), the classes declared in
  `rulerManager.goc` (the controllers in their own files);
  `ruler32.gp`, `CMakeLists.txt`. The controllers' objects and strings
  come from `ruler.ui` through uic -g (`rulerUIClasses.goh` the
  prolog).
- **`ruler.goh` under `GEOS_PORT32`:** `RVA_NO_SCROLLBAR` of
  `ruler.def`; the instance defaults with the braces of their
  structures. `MSG_VIS_RULER_RULE_LARGE_PTR` takes the point and the
  strategy (a pointer and a word; 16-bit could not pass stack and
  register parameters at once and declared none). The guide snap
  messages (`MSG_VIS_RULER_SNAP_TO_GUIDES`, `_X`, `_Y`) return a
  `Boolean`, TRUE if they snapped (the asm's carry, which the rule
  message uses to leave the grid out). The controllers' messages take
  the prototypes of the gadgets that send them
  (`GEN_ITEM_GROUP_APPLY_MSG`, `GEN_ITEM_GROUP_STATUS_MSG`,
  `GEN_VALUE_APPLY_MSG`, `GEN_BOOLEAN_GROUP_APPLY_MSG`,
  `GEN_DYNAMIC_LIST_QUERY_MSG`); `MSG_RSCC_CHANGE_STATE` keeps its
  first parameter's name `flags` (the SDK's Rulers subclasses it).
- **Instantiated rulers have no defaults**, as in 16-bit (the class's
  defaults are those of objects in resources): the attributes, the
  scale 1.0, the desired size and the guide influence are the
  creator's to set.
- **The guide array's header** (`GuideChunkArrayHeader`, rulerInt.goh)
  has a reserved word after the selected element: the guides
  (`DWFixed`) are 4-aligned, armhf traps on misaligned doubleword
  stores. The array is not saved to state.
- **Taken over:** the 16-bit arithmetic of the drawing (the window's
  middle as the translation, offsets in words), the approximate
  distances to the axes of the constraints in the low words.
- **Not taken over:** `RulerScaleWinToDocCoords` called the document
  to window routine (divides by the scale now); the guide search
  compared the fractions of negative positions the wrong way round;
  the grid notification's block got its size from the wrong register;
  `MSG_VIS_RULER_CLEAR_CONSTRAIN_TRANSFORM` left the destroyed gstate's
  handle in the instance; the guide controller left the notification
  block locked when it had no array and locked a null block before the
  first notification; the grid controller passed the options inverted
  as the indeterminate booleans. `MSG_VIS_RULER_DRAW_GUIDE_INDICATORS`
  had no handler in the asm (it was `if 0`): it draws nothing.
- **The guide create controller's features** have the names the asm
  gave them (the horizontal trigger named "Vertical Guides").

## 13ae. The color library (`Library/Color`, P6)

- **Beside the asm:** `UI/uiColor.goc` (ColorSelectorClass and every
  classdecl), `UI/uiOtherColor.goc` (the other color dialog and its
  gadgets: Color256Selector, ColorSample, ColorBar, CustomColor,
  ColorValue, `@extern method`s), `UI/uiManager.goc`; `colorInt.goh`
  has the classes of `colorConstant.def` and is the prolog of the goc
  source uic -g makes of `UI/uiManager.ui`; `color32.gp`. The pictures
  come from `Art/` (cvtpcx at build time).
- **`colorC.goh` under `GEOS_PORT32`:** the internal messages take the
  prototypes of the gadgets that send them (`GEN_ITEM_GROUP_STATUS_MSG`,
  `GEN_VALUE_STATUS_MSG`); `MSG_CS_ADD_CUSTOM_COLOR` and
  `MSG_CS_SET_COLOR_RGB` are declared (the asm had them only in
  `colorConstant.def`).
- **Apply messages of the lists overlay their values:** an item
  group's apply parameters (selection, count, flags) are packed C
  structs (section 5), so a list whose identifiers are colors, masks
  or patterns hands them on in the selection word as the asm did in
  `cx`.
- **The custom colors' monikers** are gstrings drawn into a chunk of
  the dialog's block; the chunk is freed once `MSG_GEN_REPLACE_VIS_MONIKER`
  has copied it (the asm left it).
- **uic -g:** angle brackets around a value among a gstring macro's
  arguments (`GSFillRect 0, 0, <W>, <H>`) give the value alone;
  `GSSet<X>Pattern <<type, data>>` gives the `GraphicPattern` as the
  word `GOC_PATTERN` takes, the type in the low byte.
- **Kernel:** `GrMapColorIndex` and `GrMapColorRGB` with a gstate of 0
  map through the default palette (`graphicsColor.asm`: "di=0 to get
  default mapping"); the C kernel locked handle 0.
- **The text's color controllers** (`Library/Text/UI/uiCharFGColor.goc`,
  `uiCharBGColor.goc`, `uiParaBGColor.goc`, `uiBorderColor.goc`):
  subclasses of ColorSelectorClass that catch the selector's colored
  object messages in `MSG_GEN_OUTPUT_ACTION` and send the text's
  messages instead; the text library imports the color library, so
  every test that loads the text library (or Motif) embeds `color`.
  The paragraph background and border controllers keep the asm's .ini
  key `charBGColor`.
- **Test:** `library.ui.boot` steps 370 to 373: a color updated is the
  selector's color and its list shows it; a list color and a red of
  the spinner (with the list color's green and blue) applied reach the
  output as `MSG_META_COLORED_OBJECT_SET_COLOR`. Steps 374 to 376: the
  character color controller shows the color of the target text's
  selection, a list color applied colors the selection only, and the
  controller shows the new color.

## 13af. Graphics in the text (`Library/Text/TextGraphic`, P6)

- **Beside the asm:** `TextGraphic/tgReplace.goc`
  (`MSG_VIS_TEXT_REPLACE_WITH_GRAPHIC`, TG_CopyGraphic,
  TG_CompareGraphics), `TextGraphic/tgGraphic.goc` (TG_GraphicRunSize,
  TG_GraphicRunDraw, TG_GraphicRunDelete, the variable graphics'
  size and drawing, `MSG_VIS_TEXT_GET_GRAPHIC_AT_POSITION`); the runs in
  `TextAttr/` (`taRunLow.goc` TA_AddGraphicAndRun, `taElement.goc`
  TA_AddGraphicElement, `taRunQuery.goc` TA_GraphicRunLength,
  TA_GetGraphicForPosition, `taStorage.goc` the storage,
  `taRunManip.goc` the runs after a replacement).
- **The graphic runs** are vardata `ATTR_VIS_TEXT_GRAPHIC_RUNS` (the
  asm's OFFSET_FOR_GRAPHIC_RUNS), one run per C_GRAPHIC, their
  elements `VisTextGraphic` in a TAT_GRAPHICS element array; a graphic
  whose last reference goes frees its VM chain.
- **A graphic replaces a dummy character:** as the asm, "x" is inserted
  (the filter would refuse the C_GRAPHIC of an object without graphics)
  and then made the C_GRAPHIC. A replacement makes its lines at once in
  the port (section 13z), so the graphic asks the unsuspend to make
  them again (`TextNoteSuspendedChange`).
- **Lines:** the calculation's and the position's graphic callbacks
  (`TMS_graphicCallBack`) give the graphic's size at the offset into
  the line or field; the graphic rides on the baseline. The kernel's
  GrDrawTextField draws no graphics: `LineDraw` splits a field at each
  graphic (TA_GraphicRunLength) and draws it at the pen
  (CommonFieldDraw, DrawEmbeddedGraphic).
- **`gDocC.goh` under `GEOS_PORT32`:** `MSG_GEN_DOCUMENT_GET_VARIABLE`
  takes a pointer to `GenDocumentGetVariableParams` (the asm's
  registers and stack frame).
- **The filter** refuses a C_GRAPHIC only of an object without
  `VTSF_GRAPHICS`, as the asm.
- **Undo:** a graphic inserted gets an undo action that deletes its
  run; the runs of graphics a replacement deletes are kept by the undo
  chain with references to their elements (DoUpdateRunUndo), and put
  back without coalescing.
- **Transfer format:** the graphic runs in the range are copied (one
  per C_GRAPHIC, none split or coalesced); a graphic's VM chain is
  copied into the other side's file, a graphic in a chunk goes without
  its data (as the asm). The chains of the format's graphics are
  branches of its VM tree after the header's own, in the order of the
  elements: the asm appended each as it was copied, the port after the
  runs (the same order); a paste gives them back to the elements
  (TT_RelocateGraphics) after the tree was copied.
- **The compare callback's data** (ElementArrayAddElementSized) is a
  dword, too small for a pointer on a 64-bit host: the files and the
  array the graphics are compared with are a static.
- **A gstring pasted** (an item with CIF_GRAPHICS_STRING but no
  CIF_TEXT, `ttHigh.goc`) into an object with graphics is a graphic as
  big as the gstring's bounds, drawn moved by their top left
  (FindDrawOffsetForGraphic). MSG_VIS_TEXT_REPLACE_WITH_GRAPHIC makes
  its range real first (the asm's replacement did so in place in the
  parameters it shared).
- **VisTextFormatNumber** (`tgNumber.goc`, exported): a number as
  digits, letters or a roman numeral for the handlers of variable
  graphics.
- **Not yet:** tgOptimize (compressing a graphic's bitmaps: it needs
  the bitmap library), the recalculation of variable graphics for printing, a gstring format of
  a copy (GenerateGStringFormatIfAppropriate).
- **Test:** `library.text` step 38: a gstring in a chunk inserted
  between two characters: its character and run, the line 22 high
  with its baseline at the graphic's height (20), the graphic drawn
  after the first character, six pixels wide; deleted with its text,
  its run gone, the line as before. Steps 39 to 42: a graphic inserted
  undone (its character and run gone) and redone, its deletion undone.
  Step 43: a graphic with a VM chain copied into a transfer format (its
  chain a branch of the format's tree) and pasted into another object
  (a copy of the chain there). Step 44: a gstring in the clipboard
  pasted as a graphic, as big as its bounds. Step 45: numbers formatted
  as digits, letters and roman numerals.

## 13ag. Types: hyperlinks and contexts (`Library/Text/TextAttr`, P6)

`taType.goc` (after `taType.asm`) and `taName.goc` (after
`taName.asm`) give a text object its types: a VisTextType per range
naming the hyperlink of the text (a context of a file) and the context
the text is, tokens of the object's name array.

- Storage: MSG_VIS_TEXT_CREATE_STORAGE with VTSF_TYPES makes the name
  array (`ATTR_VIS_TEXT_NAME_ARRAY`, a NameArray of VisTextNameData; in
  a VM block of the object's file for a large object or one with its
  elements in VM) and the type runs (`ATTR_VIS_TEXT_TYPE_RUNS`), with
  one empty type (no hyperlink, no context) over the text. The type
  runs are kept like the character attribute runs (`TRK_TYPE`): they
  move on replacement, a cursor has its own insertion token
  (`ATTR_VIS_TEXT_TYPE_INSERTION_TOKEN`), MSG_VIS_TEXT_GET_RUN_BOUNDS
  takes OFFSET_FOR_TYPE_RUNS.
- Names: ADD_NAME returns the token and in the high word non-zero for a
  new name (one reference); REMOVE_NAME deletes the name whatever its
  references (as the asm: ElementArrayDelete). The name lists count
  files with the current file (VIS_TEXT_CURRENT_FILE_TOKEN) as index 0
  and the contexts of one file (VTCountNamesCallback, its data the type
  in the low and the file in the high word).
- SET_HYPERLINK / SET_CONTEXT take tokens with VTCF_TOKEN, else list
  indices (GIGS_NONE clears). A cursor in SET_HYPERLINK clears the
  whole hyperlink run it is in. With VTCF_SHOWING_HYPERLINKS the
  hyperlink is boxed (VTES_BOXED, SET_HYPERLINK_TEXT_STYLE) in the same
  undo chain. SET_CONTEXT ignores undo (flushing the current chain) as
  the asm does.
- FOLLOW_HYPERLINK selects the range of the context a hyperlink of the
  current file points to.
- GET_TYPE with VTGAF_MERGE_WITH_PASSED compares with the type passed
  and adds the differences; the token is 0 when anything differs.
- The type notification (GWNT_TEXT_TYPE_CHANGE, `taNotify.goc`
  GenTypeNotify) carries the type and its names as list indices
  (TokensToNames, also MSG_VIS_TEXT_NAME_TOKENS_TO_LIST_INDICES): the
  hyperlink file 0 for the current file.
- `VIS_TEXT_NIL_CONTEXT_TOKEN` (CA_NULL_ELEMENT) is defined in
  `textInt.goh`; the C headers lack it.

- Transfer: a format of an object with types has type runs and
  elements and a name array (TTBH_names, a VM block of its file) with
  the names its types use (TypeRunCopyNames in `taRunTrans.goc`). On
  paste each name is added to the object's names, a context of another
  file taking that file's new token; a file named as the document
  pasted into becomes the current file (CheckDestFileName, through
  MSG_GEN_DOCUMENT_GET_FILE_NAME). A copied type's SSEH_style is not
  cleared (VisTextType has no style: it would hit the hyperlink).
  TextFinishWithClipboardObject hands a large object's type runs and
  names on.

- Names managed (taType.asm's second half): DEFINE_NAME and
  RENAME_NAME take the name from another text object (VTNCP_object)
  and refuse an empty, blank or defined one with an error box
  (TextTypeStrings, in `taType.goc`); DELETE_NAME clears the
  hyperlinks to the name and its uses as a context, a file takes its
  contexts along; the changes of the types, the removals and the
  unsuspend are queued (as the asm, for the help controller's lists).
  Each change sends a VisTextNotifyNameChange (VTNF_NAME, the
  notification count `nameCount` shared with `taNotify.goc`).
  UPDATE_NAME_LIST initializes a dynamic list with the count,
  GET_NAME_LIST_MONIKER(_FRAME) gives an item its name (a light green
  or italic XOR gstring for a context not yet set, a disabled one for a
  set context, as the flags ask), GET_NAME_LIST_NAME_TYPE sets an item
  group to the context type. SET_CONTEXT_GIVEN_NAME_TEXT defines the
  name if new. SET_CONTEXT puts up the error box of a context already
  set and redirects hyperlinks with VTCF_REDIRECT_HYPERLINKS.
- MSG_VIS_TEXT_REDIRECT_HYPERLINKS: under GEOS_PORT32 its C prototype
  has the old and new file and context of
  VisTextRedirectHyperlinksParams (`vTextC.goh`; it lacked them).
- Port32: clearing a context by list index (GIGS_NONE) ignores undo
  like any other SET_CONTEXT; the asm accepted undo actions there
  without ignoring them first.

Not tested: MSG_VIS_TEXT_GET_NAME_LIST_MONIKER (it needs a list with a
specific UI) and the error boxes.

Tested: ctest `library.text` steps 46 to 49.

## 13ah. The text help controller (`Library/Text/UI/uiHelp.goc`, P6)

`uiHelp.goc` (after `uiHelp.asm`) is TextHelpControlClass, the
controller for the hyperlinks and contexts of section 13ag. Its UI
(`uiHelpDefine.ui`, `uiHelpSet.ui`, resource TextHelpControlUI) has
seven features: the define context and define file boxes, the set
context and set hyperlink boxes, and the triggers that clear all
contexts, clear all hyperlinks and follow a hyperlink.

- UPDATE_UI: a display change starts the file and context lists over
  (only for another display number, kept in a static as the asm
  keeps it in idata). A name change reloads all the lists through the
  output (UPDATE_NAME_LIST), clears the name fields and sets the
  context type list to "text". A type change selects the selection's
  context, hyperlink file and context, and enables "Follow Hyperlink"
  for one hyperlink into the current file.
- The lists' monikers come from the output
  (GET_NAME_LIST_MONIKER with MSG_GEN_DYNAMIC_LIST_REPLACE_ITEM_TEXT).
  Selections are set through the output (MSG_META_DISPATCH_EVENT via
  GenControlOutputActionEvent) so they come after what the output has
  queued, as the asm does.
- `tCtrlC.goh` under GEOS_PORT32: the four MSG_THC_*_GET_MONIKER
  messages are GEN_DYNAMIC_LIST_QUERY_MSG prototypes (list, item); the
  C header had them with the list only. THC_DEFAULT_FEATURES and
  THC_DEFAULT_TOOLBOX_FEATURES are plain #defines (the header had the
  asm's "equ" in them).
- The list sizes of the UI (SET_LIST_NUM_ENTRIES, ...,
  MAX_CONTEXT_NAME_LENGTH) are in `uiManagerUI.goh`.
- Port32: with no context selected, the type change makes the last
  context selected visible in the set context list. The asm sent
  MAKE_ITEM_VISIBLE to a list left in a register, which is no longer
  the context list at that point.
- As in the asm, a name field is cleared (VTKF_DELETE_EVERYTHING) only
  when its box is on the screen, and a text object sends the name
  notification on gaining the target only when it is realized.

Tested: ctest `library.ui.boot` steps 377 to 380. The steps check the
seven children, a context of type "chapter" added (the define and set
lists, the name field cleared, the type list back at "text"), and the
context set on the selection and shown in the set context list.

## 13ai. Search and replace (`Library/Text/TextSearchSp`, P6)

`tssSearchInString.goc` (after `tssSearchInString.asm`) has
TextSearchInString and TextSearchInHugeArray, exported with the C
prototypes of `vTextC.goh` (the asm's C stubs of `tssC.asm` are not
needed). `tssMethodSearch.goc` (after `tssMethodSearch.asm`) has the
text object's search and replace messages. The find routine of the
storage is in `tsSmallFind.goc` and `tsLargeFind.goc`
(TS_FindStringInText).

- The search: a match starts at the last character it may start at,
  at the latest. Without SO_PARTIAL_WORD it starts and ends on word
  boundaries (a letter or digit is no word break), unless its own
  first or last character is a word break. The wildcards
  (WC_MATCH_SINGLE_CHAR, WC_MATCH_MULTIPLE_CHARS,
  WC_MATCH_WHITESPACE_CHAR) match a non-whitespace character, any
  characters up to whitespace, and one whitespace character; a graphic
  counts as whitespace (CheckIsWhitespace, in `tssMethodSpell.goc`). A
  wildcard takes the longest match: up to 70 states are kept and the
  last one is tried again when the rest fails. In a huge array the
  search moves from block to block (HugeArrayLock).
- Port32: FindChar stops at the last character in both directions.
  The asm's backward search with a matcher (ignoring case, a wildcard)
  stopped after one character and was called again for the next one,
  with the same result.
- The strings' block: a SearchReplaceStruct, then the null terminated
  search and replace strings at `sizeof(SearchReplaceStruct)` (the
  asm's SRS_searchString label).
- MSG_SEARCH starts at the selection's start, or at its end when a
  search is going on (VTIF_ACTIVE_SEARCH_SPELL); it wraps around
  through the objects of MSG_META_GET_OBJECT_FOR_SEARCH_SPELL (a text
  object alone: itself). A match is selected and its object gets the
  focus and target. Without a match the reply message of the block is
  sent. Port32: it is sent only when there is a reply object (the asm
  sent it without checking).
- MSG_VIS_TEXT_SEARCH_FROM_OFFSET goes on in the next object in the
  same handler, as the asm does, with that object's block locked.
  Under GEOS_PORT32 the start object is an optr in the C prototype
  (`vTextC.goh`; it was a dword).
- The replace messages replace in one undo chain ("Replace All"). After
  300 replaces the rest are not undoable (MSG_GEN_PROCESS_UNDO_ABORT_CHAIN).
  A replace past the end of the range is done but not counted, as in
  the asm. With SO_PRESERVE_CASE_OF_DOCUMENT_STRING the replace string
  takes the case of the text it replaces (lower, all upper, or a
  capital first letter), in a block of its own instead of the stack.
- The spell check (`tssMethodSpell.goc`) and TextSetSpellLibrary are
  ported with the spell library (13am).

Tested: ctest `library.text` steps 50 to 52.

## 13aj. The search and replace controller (`Library/Text/UI/uiSearchReplace.goc`, P6)

`uiSearchReplace.goc` (after `uiSearchReplace.asm`) is
SearchReplaceControlClass. `uiNoGraphicsText.goc` (after
`uiNoGraphicsText.asm`) is NoGraphicsTextClass, the class of its two
fields: it filters out C_GRAPHIC typed into them. The UI is the
resources SearchReplaceControlUI and SearchReplaceControlToolboxUI of
`uiSearchReplace.ui`. The GPC_SEARCH layout is left out, as `local.mk`
leaves it out of the 16-bit build.

- The triggers ("Find Next", "Find Previous", "Find From Top",
  "Replace", "Replace All", "Replace In Selection") build the strings'
  block of section 13ai and send MSG_SEARCH, MSG_REPLACE_CURRENT or a
  replace-all message to the output. The reply message for "not found"
  goes back to the controller, which shows a standard dialog.
  Replacing all with an empty string first asks, unless `[text]
  QueryGlobalDelete` is false.
- The document's case is kept (SO_PRESERVE_CASE_OF_DOCUMENT_STRING)
  when the search and replace strings have the same case class (all
  lower, initial capital, all capitals; never mixed case).
- The special characters are graphics in the fields. Each one is a
  gstring chunk of the UI block, and the graphic's VTG_vmChain is that
  chunk handle. Reading a field maps them back to the wildcard, C_GRAPHIC,
  C_CR, page break and C_TAB characters. In the replace field the
  wildcards and the graphic character are disabled.
- The triggers are enabled by the target's
  GWNT_SEARCH_REPLACE_ENABLE_CHANGE flags and by a search string
  being there. With ATTR_SEARCH_CONTROL_SELECTION_TYPE, "Replace In
  Selection" also needs a selection (GWNT_SELECT_STATE_CHANGE). The
  controller is on the enable list only with
  ATTR_SEARCH_CONTROL_INTERACT_ONLY_WITH_TARGETED_TEXT_OBJECTS.
- `tCtrlC.goh` under GEOS_PORT32:
  - MSG_SRC_REPLACE_ALL_OCCURRENCES_QUERY_RESPONSE is a
    GEN_APP_DO_STANDARD_DIALOG_MSG, so it gets the response. The C
    header had it without parameters.
  - ATTR_SEARCH_CONTROL_SET_REPLACE_WITH_MONIKER and
    ATTR_SEARCH_CONTROL_DEFAULT_SEARCH_OPTIONS are declared. They were
    only in `tCtrlC.def`.
- `CInclude/gstring.h` under GEOS_PORT32 has GSDrawTextOptr (the
  special characters' monikers), like GSDrawBitmapOptr.
- uic -g (`Tools/uic/outgoc.c`) changes:
  - It reads Esp's `include <file>` lines in data (INCLUDE_ART: the
    special characters' art). The file name is relative to the
    directory of the .ui file.
  - It takes `word SpecWidth <...>` as the record, as it already took
    `SpecWidth <...>`.
- The fields' empty graphic runs (RUN_ARRAY_HEADER, TRAE_END,
  GRAPHIC_ELEMENT_ARRAY_HEADER) come out as GOC_TextRunArrayHeader,
  GOC_TextRunArrayElement and GOC_TextElementArrayHeader. These are
  defined in `uiManagerUI.goh`: the header and its runs as the bytes
  of one chunk, with sizes checked in `uiSearchReplace.goc`.
- ATTR_VIS_TEXT_MINIMUM_SINGLE_LINE_HEIGHT on the fields is a VisText
  vardata on a GenText, which goc does not take. uic leaves it out
  (OMIT_VARDATA), and MSG_GEN_CONTROL_TWEAK_DUPLICATED_UI adds it to the
  duplicated fields.

Tested: ctest `library.ui.boot` steps 381 to 385. The steps check:
- the four children;
- "Find Next" selecting the first match, with "Replace" and "Find
  Next" enabled;
- "Replace All";
- a wildcard inserted as a graphic, and "Find From Top" finding "t*".

## 13ak. Extended styles and breaks drawn (`Library/Text/TextLine/tlCommonDrawExtendedStyles.goc`, P6)

`tlCommonDrawExtendedStyles.goc` (after `tlCommonDrawExtendedStyles.asm`)
draws the extended styles behind a line's text. CommonLineClearArea
calls it at its end for a line with LF_CONTAINS_EXTENDED_STYLE. The
styles are drawn in this order:

- VTES_BACKGROUND_COLOR: the character attribute's background color,
  gray screen and pattern, filled from the line's top to its bottom.
- VTES_BOXED: a one pixel frame in the paragraph border's color, gray
  screen and pattern (SetBorderColorAndAttributes).
- VTES_BUTTON: the same frame one pixel smaller at the right and the
  bottom, with a shadow there.

The stretches of the line come from TA_ExtendedStyleEnum
(`taRunManip.goc`, after ExtendedStyleEnum in `taRunManip.asm`). It
calls back once per stretch of runs with the style. Neighbouring runs
are joined while their background color, gray screen and pattern are
the same (CompareBackgrounds). A stretch never goes past the right
margin of the paragraph.

Port32: the callback's range is clamped to the range asked for. The
asm passes the run's start when the run starts before the line.

Before the extended styles, CommonLineClearArea draws a column or
section break (DrawColumnOrSectionBreak). This is a line at the bottom
of the line from the region's left edge to its right one: 62.5% black
for a column break, black for a section break. It is not drawn when
printing or with ATTR_VIS_TEXT_DONT_DRAW_BREAKS. Only large objects
keep these line flags (a small object's line ends in LF_ENDS_IN_CR).
LICL_vars has LICL_region (as in the asm), set by TextDraw for each
region. The line's bounds and the break use that region's edges; they
used region 0 before.

ctest `library.text` step 53 draws "ab" with a light gray background,
"cd" boxed and "ef" as a button into a bitmap. It checks the pixels
along the line's bottom row and at the frames' corners. Then it draws
a large object with a column break and counts the break's pixels.

## 13al. Control characters drawn (TM_DRAW_CONTROL_CHARS, P6)

An application shows the "invisible" characters by setting
TM_DRAW_CONTROL_CHARS in the gstate it draws with. GeoWrite's
documentContent does this. Two parts do the work:

- **The video driver** (`Driver/Video/VidCom/vidcomChars.c`, after
  PSL_doCtrlCharMap and PSL_doCtrlCharAdjustment in
  `vidcomChars.asm`) draws a character up to C_SPACE as a sign:
  - a space as C_CNTR_DOT;
  - a carriage return as C_PARAGRAPH;
  - a tab as C_LOGICAL_NOT;
  - a column break as C_DBLDAGGER;
  - a section break as C_SECTION.

  The pen still moves by the width of the character itself, so the
  text keeps its layout. Space padding also goes by the character
  itself.
- **The text library**:
  - Each line's carriage return or break is drawn as well
    (CheckDrawControlChars in `tlCommonDraw.goc`; LineDraw in
    `textMethodDraw.goc`).
  - The tab at the start of a field is drawn where the field before it
    ends, on the baseline, in the tab's attributes
    (DrawHiddenTabCharacter). Port32: VTI_leftOffset is added, as for
    the fields' text. The asm leaves it out, which only matters for a
    scrolled one-line object.
  - SetupGStateForDrawAtOffset (`tlTabLeader.goc`) is no longer
    static.

The optimized update (`textOptimizedUpdate.asm`) is not ported. Its
check for control characters comes with it.

ctest `library.text` step 54 draws the line "  <tab><cr>" into a
bitmap. Without the mode no pixel is black. With it there are black
pixels in four places: two dots, the tab's sign and the paragraph
sign.

## 13am. The spell library (`Library/Spell`)

- The engine is upstream's OpenSpellGEOS (`Open/spellopen.c`), on every
  build; its data are the OLX2 files in USERDATA\DICTS (`.DCT`, `.HYP`,
  `.THS` of the `[text] dictionary`'s stem, EN_US.DCT by default). The
  user dictionary is USERDATA\DICTS\OPENUSER.USR (with `.BAK`, `.TMP`
  while it is saved), as in the 16-bit build.
- SpellResult and SpellTask stay C enums (`spelllib.goh`); the engine,
  whose ICBuff has words for them, takes the enums' size under
  GEOS_PORT32 (`icgeos.inc`), so all see one ICBuff.
- The IHBuff and the EtCtrl, packed asm structures, are C structures of
  the host (`IH/ihbuff.h`, `ET/etctrl.h`) with 32-bit handles and the
  host's pointers; the engine uses those under GEOS_PORT32.
- `ThesaurusClose` gives ET_SUCCESS or an error, as the asm.
- `CheckIfSpellAvailable` and `ThesaurusCheckAvailable` look for the
  file in DICTS of the public data, as the asm; `GetDictionaryName`
  keeps the asm's default IENC9123.DAT, which the engine does not use
  (it takes EN_US.DCT): a geos.ini names the dictionary.

Tested: ctests `library.spell`, `library.spell.engine`,
`library.ui.boot.spell`, `library.ui.boot.thes`.

## 13an. GenApplicationClass: transparent detach, options, GCN status

- `MSG_GEN_APPLICATION_GCN_LIST_SEND_INTERNAL` has parameters in C
  (`gAppC.goh`): the list's status count, then those of
  `MSG_META_GCN_LIST_SEND`; the asm passed them in registers and on the
  stack. `MSG_GEN_APPLICATION_QUIT_OPTIONS_QUERY` is a
  `GEN_APP_DO_STANDARD_DIALOG_MSG` (the response), as the asm.
- `MSG_META_GET_INI_CATEGORY` of an application without
  ATTR_GEN_INIT_FILE_CATEGORY gives the geode's permanent name, as the
  asm (GenClass asks the parent); the help file the same, the help type
  HT_SYSTEM_HELP.
- The transparent detach lists (GCNSLT_TRANSPARENT_DETACH, `_DA`,
  `_FULL_SCREEN_EXCL`) are kept up in the transparent launch mode
  (`[uiFeatures] launchModel = 0`) only; the kernel's heap space check
  detaches the applications on them (13ao).
- In the transparent launch mode GenProcessClass restores an
  application opened without a data file from its transparent state
  file (`<permanent name and extension> (transparent)` in SP_STATE),
  and a detaching process is on GCNSLT_TRANSPARENT_DETACH_IN_PROGRESS
  until its final detach, as the asm.
- `MSG_GEN_APPLICATION_QUERY_UI` gives the specific UI the application
  is built with: GAI_specificUI, else the UI's own (the application asks
  no field, see 13x).
- The feature tables of `MSG_GEN_APPLICATION_UPDATE_FEATURES_VIA_TABLE`
  are C pointers (the table of lists, the level list) in the
  application; their optrs are those of static data (resource
  numbers), resolved for the running geode as the asm
  (`GeodeGetGeodeResourceHandle`, now in the C kernel).
- Not yet: the system's help
  dialog dismissed when the full screen goes, the floating keyboard
  (focus and keyboard status), the password screen (which ate the hard
  icon bar's functions while up), the quit on MSG_META_REMOVING_DISK
  (the geode's file is not kept open).
- MSG_META_NOTIFY of an application: the hard icon bar's functions and
  the indexed applications (`[hardIconBar] APPn`, started through IACP
  with the token of the file; a file without one is reported as
  GLE_FILE_NOT_FOUND, the asm passed the file error on). The UI's
  application passes them on to the top application of the default
  field. `HardIconBarFunction` is in `Internal/im.h`.

Tested: ctest `library.ui.app` (steps 20 to 26).

## 13ao. The heap space check (`Heap/heapInit.c`, `Geodes/geodesLoad.c`)

As the asm (`InitHeapSize`, `GeodeEnsureEnoughHeapSpace`), with these
differences:

- The heap's size is the memory GHAL reports (`ghal_mem_get_info`,
  total), in K, a dword; the asm took the heap between its start and end
  in conventional memory. The `[heapspace]` keys apply as in the asm:
  `docReserve` (32) and `execReserve` (50) per application times
  `concurrency` (4), `sysReserve` (209) and `heapAdjustment` (0) come off;
  `heapSpaceLimitsEnforced` (true) turns the check on. Without a size
  from GHAL the check is off. `KernelBoot` reads them after the init
  file is up.
- An application's heap space (`GM_heapSpace`, paragraphs; 160,000 bytes
  without) is kept in its core block (`GC_heapSpace`, K); the asm kept
  `GHV_heapSpace` in the geode's private data. The error checking
  variant adds an eighth, twice, as the asm.
- When the applications' total would exceed the size, the applications
  on `GCNSLT_TRANSPARENT_DETACH`, then (for an application that is not a
  desk accessory) `..._FULL_SCREEN_EXCL`, then `..._DA` are counted
  first, and only if they make enough room are they sent
  `MSG_META_TRANSPARENT_DETACH` (queued), put at the lowest priority and
  on `GCNSLT_TRANSPARENT_DETACH_IN_PROGRESS`. Otherwise the load fails
  with `GLE_INSUFFICIENT_HEAP_SPACE`. Before a load, those still
  detaching get `PRIORITY_UI` and the loading thread yields to them.
- The check runs inside `GeodeLoadLow` once the image's attributes are
  known, before the libraries are loaded; the asm ran it after reading
  the geode header.
- `GeodeRequestSpace` reserves more for an application as the asm (room
  made the same way, the application itself not detached; asked again
  every second while others are still detaching): a `SIG_RESERVATION`
  handle owned by the application, `HE_size` the K; `GeodeReturnSpace`
  gives it back. The application's reservations go with it. The spooler's
  queue thread reserves `SPOOL_STANDARD_RESERVATION` again (its Port32
  stub is gone).

Tested: ctest `library.ui.app`: `InitHeapSize` with `[heapspace]` keys;
an application (`uaspace`, `heapspace 100k`) refused while uiapp alone
would not make room, then loaded with uiapp detached transparently to its
transparent state file, which restores it; reservations of it made,
refused, given back and freed with it.

## 13ap. The token database (`Library/User/Token`)

`token.goc` beside `token.asm`, `tokenC.goc` beside `tokenC.asm` (the C
routines that only wrap `TokenLoadMoniker` and `TokenLoadToken`). As the
asm: the local file "Token Database" in SP_PRIVATE_DATA (made by the first
`TokenDefineToken`, one out of date or broken deleted when opened), the
read-only shared file of `[paths] sharedTokenDatabase`, the local file
looked in first; a DB group per `VisMonikerListEntryType` from the map
block; the UI opens both at its start (`[ui] noTokenDatabase`) and the
system exits with the asm's message if it cannot; `MSG_GEN_APPLICATION_INSTALL_TOKEN`
defines the geode's token with the application's moniker list unless it
is there.

- **The files keep the DOS16 layout** (protocol 2.0), so that DOS16 GEOS
  and Port32 use the same files: a `TokenEntry` is 24 bytes, a list
  entry 6 (type, group, item), a moniker has no pad byte (width at 1,
  text at 4, gstring at 5). `token.goc` reads and writes them byte by
  byte and converts monikers to and from the C layout
  (`VisMonikerWithText`, `VisMonikerWithGString`); gstrings are byte
  packed both ways.
- `TokenLockTokenMoniker` returns a pointer to a converted copy (the chunk
  size before it, for `LMemGetChunkSizePtr`), freed by
  `TokenUnlockTokenMoniker`. The asm locked the DB item (its C stub
  returned the item's handle and chunk as the pointer).
- `TokenLoadToken*` give the `TokenEntry` of the C layout
  (`sizeof(TokenEntry)` bytes).
- `TokenListTokens` returns the block's handle in the low 32 bits, the
  count above (`token.h`, `GEOS_PORT32`); its macros take them apart.
- `VisTestMoniker` (moniker list scores) is shared with `VisFindMoniker`.
- Not ported: the crunched database of `CRUNCH_TOKEN_DB` (off in the
  asm), readers and writers (`ALLOW_READERS_AND_WRITERS`, off).

Monikers from tokens: `VMDT_TOKEN` in `MSG_GEN_REPLACE_VIS_MONIKER` and
`MSG_GEN_PRIMARY_REPLACE_LONG_TERM_MONIKER` (`VisCreateMonikerChunk`):
the GeodeToken copied into the chunk, the specific UI puts the token's
moniker fitting the display there (`MSG_SPEC_RESOLVE_TOKEN_MONIKER` of
`VisClass`, which under Port32 returns TRUE if the token was found, the
asm's carry clear); an object not fully usable or a token not in the
database: no moniker. `HINT_USE_ICON_TEXT_COMBINATION_MONIKER`: a list
replaced by a gstring (`MSG_GEN_FIND_MONIKER`) becomes the icon with the
list's text beside, above or below it (`UserCreateIconTextMoniker` of
`userUtils.asm`, now in `userUtils.goc`; with `CITMF_TEXT_IS_FPTR` the
text's pointer goes in the optr). Tested in `library.ui.app` (step 29).

Tested: ctest `library.ui.token` (a library `uitoken`): a token
database of DOS16 GEOS (`token_da.000` of the bbxensem product) as the
local file, its tokens listed and their monikers converted (compared with
the file's bytes), a token added and removed; a new file: tokens defined
from a list of the library and one with twenty types (the map block
grown), monikers and entries loaded into blocks, chunks and buffers,
listed with the filters, replaced and removed, the file read back in the
DOS16 layout.

## 13aq. The UI's controllers (`Library/User/UI`)

The objects of the controllers' `.ui` files are made by uic -g of
`UI/uiManager.ui` (`Library/User/CMakeLists.txt`), only the resources
whose classes are in C so far (`AppTCMonikerResource`, `ControlStrings`,
`GenEditControlUI`, `GenEditControlToolboxUI`, `GenPageControlUI`,
`GenPageControlToolboxUI`, `GenDisplayControlUI`,
`GenDisplayControlToolboxUI`, `GenViewControlUI`,
`GenViewControlToolboxUI`, `GenToolControlNormalUI`,
`ExpressMenuControlUI`, `AppSCMonikerResource`); the tool icons come of
the PCX files (`Art/`).

- `GenEditControlClass` (`uiEdit.goc` beside `uiEdit.asm`): undo, cut,
  copy, paste, delete, select all, clip art and character map (both
  through IACP); enabled by the select and undo state notifications; the
  undo trigger's moniker built of `UndoTriggerMonikerPrefix`, the undo
  chain's title and the suffix; the alternate shortcuts of `[uiFeatures]
  altEditKeys`. `MSG_GEC_LAUNCH_CLIP_ART` and `_CHAR_MAP` are now in
  `gEditCC.goh` (they were in the asm's class only).
- `GenPageControlClass` (`uiPage.goc` beside `uiPage.asm`): next,
  previous, first and last page, the go to page dialog and tool, enabled
  by the page state notification kept in
  `TEMP_GEN_PAGE_CONTROL_PAGE_STATE`. `gPageCC.goh` now has the asm's
  `MSG_PC_FIRST_PAGE`, `MSG_PC_LAST_PAGE` and the vardata, and
  `MSG_PC_GOTO_PAGE` takes the value's apply parameters
  (`GEN_VALUE_APPLY_MSG`).
- `GenDisplayControlClass` (`uiDispCtrl.goc` beside `uiDispCtrl.asm`):
  overlapping or full sized, tile, the list of the displays, and the
  maximized display's name as the primary's long term moniker. The
  display group fills the list (`OLDisplayGroupClass` now handles
  `MSG_GEN_DISPLAY_GROUP_SET_NUM_ITEMS` and `_SET_MONIKER`, which take
  the asm's registers: the list and the selected item or item number).
  `MSG_GDC_SET_OVERLAPPING`, `MSG_GDC_LIST_APPLY` and `MSG_GDC_LIST_QUERY`
  take the apply and query parameters of their lists. The specific UI
  exports `SpecGetDocControlOptions` (`SPIR_GET_DOC_CONTROL_OPTIONS`);
  `DocControlOptions` moved to `Internal/specUI.h`, as the asm had it in
  `specUI.def`.
- `GenViewControlClass` (`uiView.goc` beside `uiView.asm`): 100%, scale
  to fit, the standard and a custom scale, zoom in and out within the
  zoom limits, the options (aspect ratio, all views together, the
  scrollbars), redraw and the page tools. The scale and attributes go to
  the application's `GAGCNLT_CONTROLLED_GEN_VIEW_OBJECTS` list
  (`MSG_GEN_VIEW_SET_CONTROLLED_ATTRS`); the target view's state comes
  back as `GWNT_VIEW_STATE_CHANGE`. `gViewCC.goh`: `MSG_GVC_SET_SCALE`,
  `_SET_SCALE_VIA_LIST` and `_SET_ATTRS` take their value's or list's
  apply parameters; `ui.goh`: `MSG_META_VIEW_COMMAND_CHANGE_SCALE` takes
  the `ViewCommandType` and its data, as the asm did in cx and dx.
- uic -g writes `specificUI` before every keyboard accelerator once the
  file has a `specificUI;` line anywhere, as the asm output did (it is
  written after the whole file is parsed): `uiView.ui`'s F5 comes before
  `uiDispCtrl.ui`'s `specificUI;`.
- `GenToolControlClass` (`uiTool.goc` beside `uiTool.asm`): the tool
  manager. The application's toolboxes (`GTCI_toolboxList`) and tool
  groups (`GTCI_toolGroupList`) are read directly; their optrs are
  relocated with the block (section 4), so there is no
  `ObjDoRelocation`. The dialog shows and hides the selected group's
  tools, moves the group to another toolbox and nudges it among the
  visible groups there; while its list is visible all groups are
  highlighted, the selected one as active. The layout is kept under
  "toolLayout" (per toolbox the group numbers, high bit set if usable,
  -1 after each), as in the asm. `gToolCC.goh`: the internal messages
  take the parameters of the lists and triggers that send them;
  `TempGenToolControlInstance` has `TGTCI_curToolGroup` and
  `TGTCI_toolGroupVisible` as the asm; `GTC_DEFAULT_FEATURES` and
  `GTC_DEFAULT_TOOLBOX_FEATURES` were missing in C.
- `ExpressMenuControlClass` (`uiExpress.goc` beside `uiExpress.asm`)
  and its internal classes (`uiEMCInteraction.goh` beside
  `uiEMCInteraction.def`): the lists of documents, desk accessories,
  main and other applications are built with `FileEnum` from their
  directories (sorted, at most 100 entries, 25 directories, "(none)" for
  an empty list) and built again on a file change in them; the control
  and utilities panels and the running applications get the items that
  others ask for (`MSG_EXPRESS_MENU_CONTROL_CREATE_ITEM`, the answer to
  the given destination). The control and utilities items are ordered
  by priority. The ini keys of `[expressMenuControl]` work as in the asm
  (floating keyboard, no or forced submenus, the Run submenu, the other
  applications as a submenu, maxNumDirs, small icons). ISUI's Start menu
  has icons and a Settings menu. Motif puts Preferences in the control
  panel, and Motif Redux (Motif with ISDesk or the task bar) adds "Go to
  GeoManager". An item starts its application, document or the default
  launcher through IACP on an `EMCThreadClass` thread. That thread
  belongs to the UI's process, or to the caller's when the UI has none.
  Detaching waits for the acknowledgements of everyone on
  `GCNSLT_EXPRESS_MENU_CHANGE`.
  - Port32 differences:
    - The asm freed the child block a second time at
      `MSG_META_DETACH_COMPLETE`. GenControl's detach has already freed
      it, so the port frees it once.
    - The asm's check for a local copy of the list's standard path being
      created was marked as not working (it compared from the start of
      the path). The port compares the path's last component.
    - The asm tried to move the documents list before the control panel
      by looking for it among the controller's children, where it is
      not, so the list stayed where it was. The port leaves it there
      too.
  - `eMenuC.goh`: `MSG_EMC_LAUNCH_APPLICATION`, `_OPEN_DOCUMENT` and
    `_SELECT_GEOS_TASKS_LIST_ITEM` take the parameters of the triggers
    and the list that send them.
  - Also new for the express menu:
    - the kernel's `FileStdPathCheckIfSubDir`;
    - the UI's `GenInstantiateIgnoreDirty`, `LockDAPathname` and
      `UnlockDAPathname`;
    - the field's exit to DOS (`MSG_GEN_FIELD_EXIT_TO_DOS`: no keyboard,
      no exit; the question unless `[ui] confirmShutdown = false`, with
      `[ui] productName`; then `SysShutdown`, or a wait for the
      applications of a `quitOnClose` field). Its answer,
      `MSG_GEN_FIELD_EXIT_TO_DOS_CONFIRMATION_RESPONSE`, takes the
      `InteractionCommand`.
  - The field makes its express menu (`cwinFieldInit`) when it is
    built, unless the UI runs in strict compatibility mode or
    `[ui] expressOptions` gives no position. The menu goes into the
    field's tool area (`ToolAreaClass`, a copy of `FloatingToolArea`).
    Its features come from the express options; `[ui]
    defaultLauncher` adds "Return to ...". The tool area moves to the
    left of the title of the primary that has the target, or to the
    lower left. The Windows keys open and close the menu, and Ctrl+Esc
    is its accelerator. On detach the field destroys the menu and the
    tool area.
  - Port32 differences for the field's express menu:
    - The task bar (`TOOL_AREA_IS_TASK_BAR`; switched on at run time by
      `[motif options] taskBarEnabled`, with `taskBarPosition` (0 top,
      else the bottom), `taskBarAutoHide` and `taskBarMovable` read into
      `taskBarPrefs`). The tool area spans the screen at its top or
      bottom. It holds the express menu, the list of the windows
      (`TaskBarListClass`, a dynamic list that mirrors the field's
      window list) and the system tray (an express menu with
      `ATTR_EMC_SYSTEM_TRAY`). A press on an item, or its menu key,
      brings up the menu of that window (`TaskBarMenuClass`). The
      window answers with its system icons
      (`MSG_OL_WIN_GET_TASK_MENU_STATE`, queued), and the menu checks
      each command against them again. Maximized windows and menus stay
      clear of the bar. Minimized windows have no icon: the list brings
      them back. The field detaches its express menu and tray
      (`OLFieldDetach`).
    - The background picture (`OpenBGFile`, `OLFieldDrawBG`). A field
      that loads one (`GFF_LOAD_BITMAP`, as the UI's) opens the VM file
      of `[ui] background` in `PUBDATA\BACKGRND`. The file needs token
      `BKGD` and protocol 1. The field draws the file's GString at the
      upper left, centered or tiled (`[ui] backgroundattr`). A tile
      that lies wholly in the mask is copied (`GrBitBlt`) to the next
      tiles instead of being drawn again. A monochrome pattern on a
      black window is inverted. Other fields are black, as in the asm.
      `MSG_GEN_FIELD_RESET_BG` loads the picture again.
      `CInclude/backgrnd.h` is the C side of `Include/backgrnd.def`.
      The asm's pattern check skips an `OpDrawBitmap` (7 bytes) to reach
      the bitmap of a `GR_FILL_BITMAP_CP`, whose header is 3 bytes. The
      port skips the element's own header. OpenBGFile now saves and
      restores the thread's directory; the asm left the thread in
      `BACKGRND`.
      ctest `library.ui.boot.bg` (steps 432, 433) runs with Bricks of
      the product, tiled.
    - `MSG_TASK_BAR_MENU_COMMAND` takes its message as three words (the
      uic action data), and `Message` is 32-bit.
    - Window hints got the address 8 bytes past their data
      (`WinHint` took `extra + 1`, but a `VarDataCHandler` gets the
      data itself), so `HINT_POSITION_WINDOW_AT_RATIO_OF_PARENT` and
      `HINT_SIZE_WINDOW_AS_RATIO_OF_PARENT` read the wrong words. The
      same was true of `HINT_MDI_LIST_ENTRY`'s chunk in `ButtonHint`.
    - `MSG_GEN_FIELD_CREATE_EXPRESS_MENU` takes the parent and the
      `CompChildFlags` and returns the menu (`gFieldC.goh`).
    - `HINT_EXPRESS_MENU` is an `OLWinClass` hint, so uic -g leaves it
      out of the `ExpressMenuResource` template (`OMIT_VARDATA`). The
      field adds it to its copy.
    - `OpenWinCalcWinHdrGeometry` now does the asm's last step,
      `OLBaseWinAdjustTitleBoundsForExpressToolArea`. Without it, a
      primary's title bar lost the express gap whenever its header
      geometry was done again.
  - The applications' items in the GEOS tasks lists (`copenAppAttDet`,
    `copenAppCommon`, `OLAppTaskItemClass`):
    - An application asks every express menu for an item when it is
      built, and a new express menu makes one for it. The item carries
      the text of the application's moniker and is selected while the
      application has the target.
    - Chosen, the item raises the application's geode and tells the
      application.
    - The default launcher's item stays not usable, because "Return
      to" stands for it.
    - On detach the items go.
    - Port32: the item's response comes as a pointer to
      `CreateExpressMenuControlItemResponseParams`.
  - `eMenuC.goh` (Port32) makes the class enabled by default, as
    `eMenuC.uih` does. GenControl's default is not enabled, and the
    express menu gets no notifications that would enable it.
  - uic -g writes a word of two characters (`word 'PM'`) as
    `('P' | 'M' << 8)`. Esp stores such a word in string order, while
    C's `'PM'` puts the first character in the high byte.

Tested: ctest `library.ui.boot` (steps 398 to 401): the controller's
dialog with a text object as output; its triggers enabled by the
selection; copied through the trigger and pasted through the
controller; the undo moniker of an undo state, and of one that cannot
be undone. Steps 402 to 404: the page controller's dialog with an
object as output; its triggers enabled by the page state; next page by
its trigger, the last page, a page by the go to page value. Steps 405
to 407: the display controller in the primary, its output the display
group: the list filled and named, overlapping and back, a display
selected by the list, the display's name on the primary and off again. Steps 408
to 413: the view controller with the test's view controlled: 200%, zoom
in to 300%, out to 200% and 175%, a maximum of 150%, its UI told a view's
state (the selection, zoom in off at the maximum), back to 100%. Steps 414
to 418: the tool manager with UBCtl's tool group: selected, highlighted
while its list shows, its tool hidden and shown, moved to a second
toolbox, the layout saved and loaded, back, no highlight once closed.
Steps 419 to 422: the express menu in the primary's menu bar, up. (It
opens at the top of the screen, not under its button. The field's
express menu, steps 423 to 425, opens under its button.)
- The applications are in the Run submenu, already built ("(none)":
  the test's WORLD is empty), and
  Preferences is in the control panel.
- Two control panel items come in the order of their priority, and a
  running application's item has its chunk as identifier.
- A file created in the applications' directory builds the list again.
- An item is destroyed, the task item is told it is selected, and no
  item is made for another field.
- The test takes the express menu off the system's GCN lists itself.
  Its detach would do that, but the test ends without one, and a later
  file change would reach a freed block.

Steps 423 to 425: the field's express menu.
- It is an `ExpressMenuControl` with `HINT_EXPRESS_MENU` in the
  field's tool area, its UI made, and the tool area is up.
- The test asks the primary to place the tool area again: the primary
  had the target before the tool area was up, because the test builds
  the field together with it. The tool area then sits left of the
  primary's title, after the system menu's button. Step 11 checks that
  the title bar leaves room for it.
- The toggle opens the menu and closes it again; Ctrl+Esc opens it.
- Step 422 (before the test's express menu goes) and step 426: the
  test application's item in the GEOS tasks list of the test's express
  menu is an
  `OLAppTaskItemClass` for the application, usable, named "Boot" and
  selected. The application made it when that menu announced itself
  (`GCNEMNT_CREATED`). Chosen, the item tells the application. The
  field's menu has no item: its default features (as in the asm) have
  no GEOS tasks list.
- The test takes this menu off the system's GCN lists too.
- The DOS reference runs with the task bar, which puts the express
  menu at the lower left. The default test runs without it, so its menu
  sits in the primary's title, as in Motif without the task bar.
  ctest `library.ui.boot.taskbar` turns it on at the bottom (steps 427
  to 431). The tool area is checked to span the field's bottom, with
  the express menu and the list first and the primary's entry
  selected. The maximized primary is checked to end above the bar,
  with its border pixel under it. The primary's task menu is checked
  to offer restore and minimize but not maximize. Minimize from that
  menu leaves no icon, and choosing the primary in the list restores
  it. `UIBOOT_SHOT_SIZE=1024x768` shoots the whole screen, bar
  included.

ctest `library.ui.motif`: the field's pixel checks avoid its tool area
at the top left.

ctest `kernel.stdpath`: `FileStdPathCheckIfSubDir`.

## 13ar. The pen input control (`Gen/genPenInputControl.goc`, `CMain/cmainPenInputControl.goc`)

The floating keyboard: `GenPenInputControlClass` (User) and Motif's
`OLPenInputControlClass` with its objects `VisKeyboardClass`
(`cmainKeyboard.goc`), `VisCharTableClass` (`cmainCharTable.goc`) and
`VisHWRGridClass` (`cmainHWRGrid.goc`), uic -g of
`cmainPenInputControl.ui` (resources `GenPenInputControlUI`,
`GenPenInputControlToolboxUI`, `CharTableStrings`). The application makes
one (`MSG_GEN_APPLICATION_GET_FLOATING_KEYBOARD_OD`) and brings it up and
down with the focus (section 13x).

- **The text tells.** An editable text object with the focus sends
  `GWNT_TEXT_OBJECT_HAS_FOCUS` (asm `GWNT_EDITABLE_TEXT_OBJECT_HAS_FOCUS`,
  `TextFocusFlags`) to `GAGCNLT_NOTIFY_FOCUS_TEXT_OBJECT`
  (`tslMethodFocus.goc`); the controller becomes interactable and enabled.
  Registered objects (`UserRegisterForTextContext`) get the text's context
  (`GWNT_TEXT_CONTEXT`, `MSG_META_GENERATE_CONTEXT_NOTIFICATION`) when the
  selection or the text changes.
- **The keys' characters** come from the keyboard driver
  (`DR_KBD_MAP_KEY`, `KbdMapKey`); a press sends `MSG_META_KBD_CHAR` with
  the key's scan code in the high byte of the state, as from the
  keyboard, to the application. Without a keyboard driver the keys have
  no characters.
- **Port32:** `VKI_kbdLayout` is the `KeyboardSize` of the layout (the asm
  had the offset of its table); `VKI_kbdDrawOutlines` is not used.
  `MSG_GEN_PEN_INPUT_CONTROL_SET_DISPLAY` and
  `ATTR_GEN_PEN_INPUT_CONTROL_STARTUP_DISPLAY_TYPE` take the
  `PenInputDisplayType` as a word (the list's apply message passes a
  word, a C enum is an int). `IDI_gestureCallback` is a C function
  pointer. A HWR library's entries are C functions of the types in
  `hwr.h` (`HWR*Routine`, under `GEOS_PORT32`), in the order of
  `HWRRoutine`: `HWRR_DO_GESTURE_RECOGNITION(dword *data)` returns the
  `GestureType` and stores its data (a character, or a block's handle,
  which no longer fits into the asm's `dx`);
  `HWRR_DO_MULTIPLE_CHAR_RECOGNITION` takes no argument, as in the asm.
  `MSG_GEN_PEN_INPUT_CONTROL_GET_DISPLAY` answers -1 when no features are
  left (the asm read the destroyed list then).
- **Not yet:** the press and release of a key always 1/6 s apart (the asm
  did not wait when the next press was queued already: `MF_CUSTOM`, not
  in the C kernel). There is no HWR library in the repository (Palm's
  was not free); the tests have one of their own.
- **Ink:** the grid and the text above it take ink
  (`MSG_VIS_QUERY_IF_OBJECT_HANDLES_INK`, `MSG_META_QUERY_IF_PRESS_IS_INK`).

ctest `library.ui.boot.kbd` (steps 444 to 446, with the keyboard
driver): the keyboard up on a text object, enabled, a press on the space
bar types a space. The other `library.ui.boot` runs have no keyboard
driver: their keys are made without scan codes, which the driver needs
for the shortcuts of a key (`KS_PHYSICAL`).

ctest `library.ui.boot.pen` (steps 450 to 452) boots with `[system]
penBased = true` and has no `palm.geo`. A dialog holds a view whose
presses are ink (`GVIT_PRESSES_ARE_INK`) and a Vis object in its
content. Two strokes are drawn into the view. Each one comes to the
object as `GWNT_INK` with its points and bounds, through the
application, the window, the pane and the content. Then the dialog
closes. The pen mode ends when the UI exits.

ctest `library.ui.boot.hwr` (steps 453 to 455) is the pen run with
`[ui] hwr = thwr.geo`, a HWR library of the test
(`Port32/Tests/Geode/thwr.c`). It reads each stroke as a character
('a', 'b', ...) and a level stroke from right to left as the backspace
gesture. A stroke on a line of text writes "a", a second one "aa", and
the backspace gesture deletes one again.

## 13as. Ink in text (`Library/Text/TextPen/penCode.goc`)

After `penCode.asm`:
- An editable text takes ink unless it has
  `ATTR_VIS_TEXT_DOES_NOT_ACCEPT_INK`. A selectable one takes it with
  the standard override (press and hold selects).
- While the ink is written, each stroke goes to the HWR library as a
  possible gesture (the ink's callback `CheckIfTextGesture`). A gesture
  goes to the flow as `GWNT_INK_GESTURE` and comes back to the text.
  Crossed out text is deleted. A string macro deletes characters, then
  inserts its characters and key functions. Characters, backspace,
  delete, cut, copy and paste are done on the text.
- The rest of the ink (`GWNT_INK`) is recognized as characters and
  replaces the selection (`MSG_VIS_TEXT_REPLACE_WITH_HWR`). The library
  is set up with the object's context (`MSG_VIS_TEXT_SET_HWR_CONTEXT`:
  OLText gives a line of text as a box) and its filter
  (`MSG_VIS_TEXT_SET_HWR_FILTER`: the filter class, no spaces or tabs,
  custom ranges, and a character callback).
- The handwriting grid sends ink and gestures for a range of the text
  (`GWNT_TEXT_REPLACE_WITH_HWR`, `GWNT_TEXT_REPLACE_GESTURE`). Spaces are
  appended up to a range that starts past the end.
- Without a library, a stroke is never a gesture, and ink beeps.

Port32:
- The text library's gesture block (`penConstant.def`) has its data
  right after the type. The grid's `GestureHeader` has a rectangle in
  between. The C keeps both layouts. The flow sends a gesture to the
  destination of the ink it came from (`FI_inkDestination`), so each
  layout has one writer and one reader.
- The character filter's callback data is the address of a static optr.
  A library recognizes for one client at a time
  (`HWRR_BEGIN_INTERACTION`).
- The text is SBCS: a character of the library is its low byte.
- The asm left a gesture block locked after some gestures, and kept a
  GState when the crossout's points did not transform. The C unlocks
  the block and frees the GState.

## 13at. The ink object (`Library/Pen/Ink`, InkClass, InkControlClass, InkMPClass)

- **Beside the asm, flat:** one C file per asm file
  (`inkClassCommon.goc`, `inkClassEdit.goc`, `inkSelection.goc`,
  `inkBackspace.goc`, `inkCursors.goc`, `inkControlClass.goc`,
  `inkMP.goc`; `inkMouse.goc` is empty, as `inkMouse.asm` is all
  `if 0`). InkClass is declared in `inkManager.goc`; the shared
  constants and helpers are in `inkInt.goh`. `pen32.gp` and
  `CMakeLists.txt` build `pen.geo`. The 16-bit build keeps `pen.gp`.
- **What is in:** InkClass, InkControlClass, InkMPClass, `InkCompress`,
  `InkDecompress`, `InkGetBoundsInDigitizerCoords` and
  `InkClipDigitizerCoordsInk`.
  - `INK_DIGITIZER_COORDS` is FALSE, so the two digitizer routines
    return FALSE, as in 16-bit.
  - The ink database routines of `File/` are in C too (§13au).
- **Strings and UI:** `Strings` (`File/fileStrings.ui`) comes through
  uic -g with `stdapp.goh` as the prolog. `Ink/inkControl.ui` gives the
  controller's lists (`InkControlUI`, `InkControlToolboxUI`), the tool
  monikers (`AppTC*MonikerResource`) and `ControlStrings` through uic -g
  with `stdapp.goh` and `pen.goh`. The tool pictures come from
  `Library/Pen/Art` (cvtpcx), which the Pen library now builds itself
  (no longer in the art list of `Library/CMakeLists.txt`).
- **The controller:** the target ink object tells it its tool with
  `GWNT_INK_HAS_TARGET` (the tool with bit 15 set, in the notification's
  word, not a block). The lists send `MSG_INK_SET_TOOL` to
  `GAGCNLT_CONTROLLED_INK_OBJECTS` through the application. Out of pen
  mode the controller has no features (`SysGetPenMode`).
- **InkMPClass:** the paste is appended past the object's bounds, drawn
  into a monochrome bitmap in the clipboard file and shown inverted,
  centered in the window. A press on it drags it, the release in the
  object moves the pasted points there, out of the object they go. The
  tool is the selector while there is a paste.
- **`pen.goh` under `GEOS_PORT32`:**
  - `MSG_IC_SET_TOOL_FROM_LIST` is a `GEN_ITEM_GROUP_APPLY_MSG`. The asm
    took the selection from cx; the C message's one `InkTool` parameter
    read the list's selection and count as one 32-bit value.
  - `MSG_INKMP_DRAG_BITMAP` takes the position (`sword xPosition,
    sword yPosition`). The asm read cx and dx as `MSG_META_PTR` passes
    them; the C message had no parameters.
- **The ink:** a chunk array of `Point` in the object block, in object
  coordinates. Bit 15 of `P_x` ends a stroke. The helpers take the optr
  and work with element numbers, because the array moves when it grows.
- **Saved ink is DOS16 data:** the DB item has the asm's bitstream
  (2-bit deltas, 3-bit small moves, 15-bit absolute points, stroke ends,
  starting at 0x7fff, 0x7fff). `InkDecompress` reads ink saved by
  16-bit GEOS, and 16-bit GEOS reads ink saved here. `CIF_INK` on the
  clipboard is the same.
- **`pen.goh` under `GEOS_PORT32`:** `MSG_INK_ADVANCE_SELECTION_ANTS`
  takes the timer's tick count and ID (`dword tick, word timerID`), as
  timer events deliver them. The asm read the ID from bp; the C message
  had no parameters. The method ignores events of a stopped timer, as
  the asm did.
- **Undo:** the actions go to the process (`MSG_GEN_PROCESS_UNDO_*`, as
  Text does). They are all data (a VM chain), the number of points
  (`UADT_PTR`, `UndoNumStrokesStruct`) and stroke data
  (`UndoStrokeDataStruct`). The two structures have the asm's layout:
  words and a `Rectangle`.
- **Not taken over:**
  - The asm made room for 1.5 times the new points when it clipped ink
    to the object. A stroke that zigzags across the edge can produce
    more points than that, so the C makes room for twice as many.
  - The line clip read a pair's second point past the end of the array
    for the last point. The C uses the last point again.
  - `RedrawInk` sets the pen color before it draws; the asm drew in the
    gstate's color.
  - InkMPClass's relocation after a read only clears the bitmap's
    handles. The asm freed the bitmap with the handles of the session
    that wrote the block.
  - InkMPClass's bitmap has no exposure OD. The asm passed the process
    with the object's chunk, which nothing handles.
  - The paste's position without a window is centered in the object.
    The asm read the window bounds through a null gstate.
  - The duplicated tool list is set by its own chunk. The asm used
    `InkToolList`'s chunk in the tool block, which is the same number.
- **Taken over:** the slope fraction of the screen clip
  (`ClipLineSegment`), the byte arithmetic of the backspace gesture's
  invalidation (twice the stroke width and height, in object
  coordinates) and the unsigned compares where the asm used `jb`/`ja`.
  The selector tool's feature name is "Eraser tool", as in the asm.
- **Needed from SpecUI:** `OLPaneClass` handles
  `MSG_GEN_VIEW_SET_INK_TYPE` (`cviewPane.goc`, as `cviewPane.asm`).
  Before, the type of a grown view did not change, so the selector's
  presses stayed ink.
- **Test:** `library.ui.boot.ink`. An InkClass object is the only child
  of a view's content in pen mode. The test draws two strokes and reads
  the ink back through `MSG_INK_SAVE_TO_DB_ITEM` and `InkDecompress`.
  It deletes the last stroke and undoes that, then cuts the second stroke
  in two with the eraser and undoes that. Then (steps 462 to 467):
  - an ink controller in the dialog shows the target's tool (the
    eraser) and applies the selector from its list to the controlled
    ink;
  - the selector makes a selection with marching ants;
  - the selection is copied as `CIF_INK` and pasted into an InkMPClass
    object, as a bitmap with the selector;
  - the bitmap is dragged by 20, 10 and let go. The pasted stroke lands
    there and the pencil is back.
- **Not yet tested:** the toolbox UI, the paste let go outside the
  object (abort) and InkMPClass's handling of a tool change, load,
  delete or backspace during a paste.

## 13au. The ink database (`Library/Pen/File`)

- **Beside the asm:** `fileAccess.goc` (all routines of
  `fileAccess.asm`), `fileC.goc` (the two C routines that were more than
  argument stubs: `InkDBGetDisplayInfo`, `InkFolderDepthFirstTraverse`)
  and `fileManager.goc`. The constants and structures are in
  `fileConstant.goh`, the shared prototypes in `fileInt.goh`;
  `fileMacro.goh` is empty, as `fileMacro.def` is. `pen32.gp` exports the
  C functions in `pen.gp` order and now uses the text library
  (`TextSearchInString`; 16-bit gets it through `vTextC.def`).
- **The file is DOS16 data:** the map item (38 bytes), `FolderInfo`
  (18), `NoteInfo` (31) and `KeywordInfo` (12, in a huge array) keep the
  asm's layout: words only, no padding. A `DBGroupAndItem` is stored as
  {item, group}, a dword as {low, high}, the page size report as its
  first 18 bytes. Keyword hashes are the asm's (`HashString`), so 16-bit
  GEOS and Port32 read each other's ink databases. The custom background
  gstring is a word in the map (a VM block handle).
- **`pen.goh` under `GEOS_PORT32`:**
  - `InkFolderMove(fldr, pfldr, fh)`: the asm took the file in bx,
    which the C stub never set.
  - `InkNoteGetNumPages(item, fh)`: the same.
  - `InkNoteCopyMoniker(const char *title, optr list, word type,
    word entry)`: the title is a pointer (the stub took a dword).
  - `NT_TEXT` is 2, as `pen.def` (`NoteType` is an etype byte stepping
    by 2) and the files of DOS16 GEOS; the C header had 1.
- **C stubs that did not do what `pen.goh` says** (Port32 follows the
  prototypes): `InkNoteSetModificationDate` and `InkNoteSetNoteType`
  swapped the note's group and item; `InkNoteFindByKeywords` took its
  arguments as (string, opt, fh).
- **Not taken over:**
  - The asm did not dirty the items it changed when it inserted into a
    sorted folder, removed a child, added a note to a keyword or set the
    note type. The C dirties them.
  - `InkNoteDelete` frees the `NoteInfo` item itself; the asm leaked it.
  - A keyword that loses its last note goes with its text and its
    reference array; the asm leaked both.
  - The search for notes with at least one of the keywords goes on past
    an unknown keyword; the asm ended the whole search there.
  - Moving or retitling a note without a parent folder, and
    `InkNoteCreate` with parent 0, skip the folder; the asm used 0:0 as
    one.
  - `InkNoteCreatePage` returns the new page's number. The stub returned
    the page passed, so an append returned `CA_NULL_ELEMENT`.
  - A keyword is cut at 128 characters, a moniker's title at 128 plus
    the null; the asm overflowed its stack buffers.
  - The search of the body counts a note as text when it is not
    `NT_INK`.
  - `InkFolderDepthFirstTraverse` returns TRUE if the callback stopped
    it.
- **Taken over:** `InkGetTitle` and `InkNoteGetKeywords` return 0 when
  they copy "<< Untitled >>" or "<< No Keywords >>"; folders sort
  before notes in a list, both by title without case
  (`LocalCmpStringsNoCase`); the moniker is the icon and the title as a
  gstring, centered on the font height the list's gstate gives.
- **Test:** `library.pen.inkdb` (`test_inkdb`, process geode
  `inkdbobj`), no display. In a VM file: the head folder, display info,
  backgrounds and page info; folders and notes, sorted; dates and
  types; keywords (one of them, all of them, unknown ones, changed);
  pages of ink saved from one `InkClass` object and loaded into
  another, pages of text from one text object to another, blank pages;
  searches by title and by the text of the pages; the monikers of
  folders and notes (to a `GenDynamicList` subclass that keeps them);
  titles and keywords to and from text objects; moves; deletes (with
  their keywords); the depth-first traversal and its stop; the file
  closed and opened again; the item sizes and the stored hashes.
- **Not yet tested:** the monikers in a real dynamic list under Motif
  and a file written by 16-bit GEOS.

## 13av. The spooler's ports and C stubs (`Library/Spool`)

- **Beside the asm:** `Process/processTables.c` (the tables of the
  routines of each kind of port, by `PrinterPortType / 2`),
  `processParallel.c`, `processSerial.c`; `processPort.c` calls the
  init, exit and verify routines through the tables, as the asm did,
  instead of its switches. The nothing, file and custom ports got the
  verify, error, close and input routines the tables name.
- **Files with nothing in use:** `Lib/libC.c`, `Process/processC.c`,
  `UI/uiC.c` (the C stubs are the C routines under a second name, the
  `export X as SPOOLX` lines of `spool32.gp`; `SPOOLSETDOCSIZE` comes
  with the UI module); `libManager.c`, `processManager.c`,
  `uiManager.c` (include lists); `libPrintControl.c` (the asm is not
  in `libManager.asm`, not assembled); `processLabel.c` and
  `processDualThread.c` (assembled only with `LABELS` /
  `DUAL_THREADED_PRINTING`, which no product defines: the default
  spooler, and Port32, print a label sheet as a page and every swath on
  the queue's thread). The tables of `libTables.asm` and `lib*Tab.asm`
  stay generated from the asm (papergen, symtabgen).
- **The parallel and serial ports** go through `parallel.geo` and
  `serial.geo` with the functions of `Include/Internal/parallDr.def`
  and `serialDr.def`, in C in `CInclude/Internal/parallDrFn.h` and
  `serialDrFn.h` (named so that they do not hide `CInclude/parallDr.h`
  and `serialDr.h` where `CInclude/Internal` comes first in the include
  path). The drivers are 13aw.
- **The drivers' notifications:** every port gives its driver
  `StreamErrorHandler` as the error notifier (`SNM_ROUTINE`, a
  `StreamGeneralNotifyRoutine`, the queue's chunk handle as the data).
  On the driver's thread it sends `MSG_SPOOL_COMM_ERROR` to the
  spooler's process (force-queue, insert-at-front); the method calls the
  port's error routine with the queue locked and sets `SI_ABORT` if it
  says so, or closes the port of a job that is aborted already
  (`portCloseTable`). The C `filestr.geo` and `cups.geo` keep their
  errors with the unit and notify of nothing (13w).
- **Not taken over:**
  - The serial port's data notifier: the asm registered it without a
    threshold, so the driver called it for each byte; in C a threshold
    of 1 calls a different routine type
    (`StreamSpecialDataNotifyRoutine`), so the spooler sets the reading
    side's threshold to half the input buffer (64 bytes) and gets the
    general routine. `InputSerialPort` reads 32 bytes at a time until
    there are none; the asm passed no count (cx was left over).
  - `SpoolCommError` / `SpoolCommInput` looked for the queue through
    the chunks' addresses instead of `QI_next`; the C follows
    `QI_next`.
  - `SpoolVerifyPrinterPort` frees the port driver it loaded; the asm
    kept it.
  - `ErrorFilePort` takes the C filestr's `STREAM_SHORT_READ_WRITE` as
    a full disk as well as the asm filestr's `ERROR_SHORT_READ_WRITE`.
- **Test:** `library.spool.ports` (`test_spool ports`) with a test port
  driver (`Port32/Tests/Geode/tport.c`) as `parallel.geo` and
  `serial.geo`, which logs its calls and acts as the ini file says. The
  verify tests (a parallel printer that answers, one that times out and
  is driven by a thread from then on, `[parallel] port1 = 0`, one off
  line; a serial port in the device map and one not); a job to LPT1
  (open, query, error mask, notifier, timeout, close with linger); a
  timeout during the job (restarted without a box); no paper during the
  job (aborted, the port closed with discard, the output cut short); a
  printer off line at the start; a job to COM1 (format, flow control,
  both notifiers, the threshold, what comes in read and dropped).

## 13aw. The serial and parallel drivers (`Driver/Stream/Serial`, `Driver/Stream/Parallel`)

- **Beside the asm:** `serialMain.c`, `serialInit.c`, `serialInt.c`,
  `serialHighSpeed.c` (with `serial.h`, the C form of `serial.def`)
  build `serial.geo` (`serial32.gp`). The stream driver is linked as a
  library (`library stream`, `strDrInt.h`), not loaded as a driver: the
  serial driver calls `StreamStrategy`, `StreamNotify`,
  `StreamReadDataNotify`, `StreamWriteDataNotify`, `StreamShutdown` and
  `StreamFree` directly, as the C sound driver does. Function names that
  `CInclude/serialDr.h` already has as library wrappers
  (`SerialOpen` ...) are `SerialDr...` in the driver.
- **One driver, two kinds of hardware:**
  - `dos32` programs the 8250/16550 UARTs as the asm did ("DOS stays
    DOS"): the registers through `ghal_io_in8` / `ghal_io_out8`, the
    BIOS's table of COM ports through `ghal_bios_word`, the interrupt
    of each vector as `GHAL_IRQ_HW(irq)` (`ghal_irq_attach`; GHAL hooks
    the line, unmasks it at the PIC and sends the end of interrupt; the
    previous handler is not chained). The interrupt level is still found
    at the first open by making the UART interrupt (`SerialCheckPort`).
  - The other hosts use `ghal_serial` (`ghal.h`, `Ghal/Posix/
    ghal_port_posix.c`, termios): a port is a terminal device of the
    host, named by the ini file. A thread of GHAL moves the bytes
    between the device and two rings (4096 bytes in, 64 out) and raises
    `GHAL_IRQ_SERIAL` when something happened (data in, room out, a
    modem input changed, a line error); the port's handler
    (`SerialHostInt`) calls the same handlers as the UART's interrupt,
    with the line status the rings give (`SS_DATA_AVAIL`, `SS_THRE`,
    `SS_TSRE`). Turning the transmit interrupt on is
    `ghal_serial_kick`, as a UART interrupts at once. No 8250 is
    emulated.
- **The ini file (not `dos32`):**

  ```
  [serial]
  device1 = /dev/ttyUSB0   ; COM1 (device1 ... device8: COM1 ... COM8)
  device2 = /dev/pts/7     ; COM2: a pseudo terminal
  port2 = -1               ; as on DOS: the port is off
  ```

  Only ports with a device are in the device map; nothing is probed
  (a device that cannot be opened fails the open: `STREAM_NO_DEVICE`).
  Such a port's `SPD_base` is its number (1 ... 8), its interrupt level
  0. `[media] comN` works as on DOS. `DR_SERIAL_DEFINE_PORT` takes that
  number as the base and cannot make ports without a device.
- **The format and the outputs** go to termios: the divisor as
  115200 / divisor baud (the nearest speed termios has), 5 to 8 bits,
  parity none/odd/even/mark/space (`CMSPAR`), one or two stop bits,
  break (`TIOCSBRK`); DTR and RTS through `TIOCMSET`. The modem inputs
  (CTS, DSR, RI, DCD) are polled every 50 ms with `TIOCMGET`; a device
  without them (a pty) shows CTS, DSR and DCD up. A port has 9600 8N1
  when it is opened (a host device keeps no state worth restoring); the
  close sets 9600 8N1 again.
- **Data structures:** `SerialPortData` with C pointers (streams as
  `StreamToken`, the vector, the next port, the other port's data) and
  the kernel's `Semaphore` for the open; `SPD_handlers` points at
  `QuickHandlerTbl` or `FcHandlerTbl` as the NEW_ISR code had it. The
  stream's `SD_unbalanced` bookkeeping is not needed:
  `StreamGetByteNB` / `StreamPutByteNB` do the semaphore themselves.
  The lingering close is woken with `KSemV(&SD_closing)`.
- **Not taken over:** the old interrupt handler (not NEW_ISR), the
  interrupt statistics and log, the Zoomer and the infrared dongles,
  the DBCS/WIN32 variants. The asm's notifications ran with interrupts
  on; in C they run in the handler, inside `ghal_crit` (dos32: with
  interrupts off).
- **Asm behaviour kept on purpose:** `SM_RAW` without hardware flow
  control turns flow control off both ways and `SM_RARE`/`SM_COOKED` do
  not turn it on again (`DR_SERIAL_ENABLE_FLOW_CONTROL` does); bytes
  that find the input stream full are dropped (`SNN_INPUT_FULL`); an
  active open takes over what a passive port received since its last
  flush; `DR_SERIAL_SET_BUFFER_SIZE` returns its errors in ax.
- **Known limits (not dos32):** a passive port that is preempted gives
  up the host device and the active open opens it again (bytes in the
  ring of GHAL at that moment are lost); no line errors come from
  termios (parity marking is not on).
- **The parallel driver:** `parallelMain.c`, `parallelInit.c`,
  `parallelInt.c` (with `parallel.h`) build `parallel.geo`
  (`parallel32.gp`, `library stream`); `ParallelRestart` of the asm is
  `ParallelDoRestart` and the strategy's routines `ParallelDr...`
  (`parallDr.h` has the names). The device map has bit `1 << unit`
  (`PARALLEL_LPTn`).
  - `dos32`: the printer ports as the asm drove them, the registers
    through `ghal_io`, an interrupt-driven port's line as
    `GHAL_IRQ_HW(irq)` (an IRQ 7 the PIC does not have in service is
    dropped as spurious). A port at level 1 has a thread writing to
    DOS's `LPTn` through `FileOpen`/`FileWrite` (the raw mode IOCTL of
    the asm is not set); at level 0 the thread polls the port itself
    (the asm called the BIOS's int 17h, which needs a BIOS call GHAL
    does not have). MCA level-triggered interrupts are not handled.
  - Other hosts: `ghal_parallel` on the device or file of `[parallel]
    device1` ... `device4` (LPT1 ... LPT4; a file is appended to and
    made if missing; nothing is probed). The port works as an
    interrupt-driven one: the first byte goes through the stream's
    special reader notifier, the rest whenever `GHAL_IRQ_PARALLEL`
    says the host's ring has room; a full ring keeps the byte for the
    next interrupt. The status (busy, off line, no paper, error, a
    failed write as `PE_FATAL`) comes from `ghal_parallel_status`;
    `DR_PARALLEL_SET_INTERRUPT` is accepted but changes nothing. The
    port reports level 7. A lingering close drains the ring.
  - The watchdog (a routine timer each second), the timeout, the
    debounced errors and the verify (two NULs sent, told by the
    writer's special data notifier) are the same on every host.
- **Test:** `driver.parallel` (`test_parallel`, Linux): LPT1 a file of
  the host, LPT3 a file that cannot be made (fails at the open): the
  device map, `STAT_PORT`, query, verify (its two NULs in the file),
  mask and timeout, writes across the buffer, `WRITE_BYTE`, a lingering
  close (all of it in the file, in order), a second job appended, a
  discarding close. `library.spool.realports` (`test_spool realports`,
  Linux): a PostScript job through the spooler to LPT1 (a file) and to
  COM1 (a pty, the test reading its far end while the spooler prints)
  with the real drivers; the job arrives whole, once.
- **Test:** `driver.serial` (`test_serial`, Linux): COM1 is a pseudo
  terminal of the host, the test its far end. The device map (COM3
  with a missing device fails at the open); format and speed (seen in
  the pty's termios), DTR/RTS, the modem notifier; writes longer than
  the buffer, `WRITE_BYTE`; a reader data notifier with a threshold,
  `READ`, `READ_BYTE`, `QUERY`; XON/XOFF obeyed and made at the
  high-water mark, raw mode passing them as data; a passive open
  preempted and running again (its notifier told), its flush; the
  media; `SET_BUFFER_SIZE` keeping the data; a lingering close.

## 13ax. The PageSizeControl (`Library/Spool/UI/uiPageSizeCtrl.goc`)

- **Where:** `PageSizeControlClass` and `SpoolSetDocSize` of
  `uiPageSizeCtrl.asm` are `UI/uiPageSizeCtrl.goc`; its resources
  (`PageSizeControlUI`, `PageSizeToolboxUI`, `ControlStrings` and the
  moniker resources of the pictures) are `uic -g` of `UI/uiMain.ui`
  (`spoolUI.goc`, made in `Library/Spool/CMakeLists.txt` after
  `spool_art`). `spool32.gp` now has `library ui`, exports
  `PageSizeControlClass` (entry 4; the other four controller classes
  stay skipped), `SpoolSetDocSize` and `SPOOLSETDOCSIZE` (the same
  routine, `uiC.c`). The spooler reads `[spool] uiOptions` when its
  process attaches (`uiOptions`, `SUIO_*` in `spoolLocal.h`); the
  controller uses `SUIO_SIMPLE` for the page type's moniker in the
  print dialog. `UI/uiInt.goh` carries what of `spoolLocal.h` the
  `.goc` files need: `spoolLocal.h` cannot be included with
  `spool.goh` (both define the types of `spoolC.h`).
- **Messages:** the controller's internal messages are declared with the
  parameters their senders pass (`spool.goh`, `@ifdef GEOS_PORT32`):
  `MSG_PZC_REQUEST_PAGE_SIZE_MONIKER` is a `GEN_DYNAMIC_LIST_QUERY_MSG`,
  `MSG_PZC_SET_PAGE_TYPE`, `..._PAGE_SIZE_ENTRY`,
  `..._PAPER_ORIENTATION`, `..._ENVELOPE_ORIENTATION` are
  `GEN_ITEM_GROUP_STATUS_MSG`, the width, height, margin and label
  messages `GEN_VALUE_STATUS_MSG`; the asm took them in registers
  without a prototype. `spool.goh` includes `gItemGC.goh`,
  `gDListC.goh` and `gValueC.goh` for this on Port32.
  `MSG_PRINT_REPORT_PAGE_SIZE` (to the output) and the message of
  `ATTR_PAGE_SIZE_CONTROL_UI_CHANGES` get the `PageSizeReport` itself
  as their parameters (a structure of the stack, section 5).
- **The options in the ini file:** `[<category>] pageSizeCtrl` is the
  `PageSizeReport` as DOS16 writes it: 18 bytes, little endian (the C
  structure is 20 bytes with padding); data of another size is ignored
  and freed (the asm kept the block).
- **Fixes against the asm:**
  - `MSG_PZC_SET_PAGE_SIZE` made the orientation match the size on the
    caller's report; it works on a copy. For an envelope it cleared and
    set bit 4 instead of `PLE_ORIENTATION` (bit 3); Port32 sets bit 3,
    as for paper.
  - `MSG_GEN_CONTROL_UPDATE_UI` without a data block (the document
    closed) is ignored instead of locking handle 0.
- **Not taken over:** labels (`_LABELS`: the label layout,
  `MSG_PZC_SET_LABEL_COLUMNS`/`_ROWS` have no methods), postcards
  (`_POSTCARDS`), the metric margins of `PZ_PCGEOS` -- the build options
  of the default spooler. (`MSG_GEN_APPLY` with `PZCA_LOAD_SAVE_OPTIONS`
  marks the application's options changed once the print dialog's
  `SpoolChangeClass` dialog has been opened: section 13ay.) The EC fatal
  error
  `PAGE_SIZE_CONTROL_MUST_ACT_LIKE_GADGET_TO_INIT` has no number of its
  own yet (0).
- **Test:** `library.ui.boot.pzc` (`test_ui_boot pzc`, steps 470 to
  480): uiboot loads `spool.geo` and makes a PageSizeControl (class from
  entry 4) in a dialog, with the margins, an output and
  `ATTR_PAGE_SIZE_CONTROL_UI_CHANGES`. Letter from `SpoolSetDocSize`
  (through the GCN list) shown in the type, the size list, the
  orientation, width, height and margin; A4 picked in the list;
  landscape (width and height swapped); a custom width (portrait, no
  size of the list); an envelope (its default size); a margin and
  apply (the report at the output); Legal from a new
  `SpoolSetDocSize`; `MSG_PZC_SET_MAXIMUM_WIDTH` (the width's maximum);
  the UI's changes reported. `library.spool*` register the UI library,
  which the spooler now imports.

## 13ay. The print dialog (`Library/Spool/UI/uiSpoolSummons*.goc`)

- **Where:** `SpoolSummonsClass` (the print dialog of a PrintControl,
  `PrintDialogBox`) and `SpoolChangeClass` (its options dialog,
  `PrinterChangeBox`) of `uiSpoolSummons.asm`,
  `uiSpoolSummonsExternal.asm`, `uiSpoolSummonsPrint.asm` and
  `uiSpoolSummonsUtils.asm` are the `.goc` files of the same names
  beside them; the classes, their instance data (in the order of the
  `.ui` file: `uic -g` names instance variables by position) and
  constants are `UI/uiConstant.goh` (a `PROLOG` of `uic -g`, which now
  makes `PrintUI`, `SpoolErrorBlock` and `Strings` of `UI/uiMain.ui`
  too). `SizeVerifyDialogClass` is declared there; its methods come with
  the PrintControl. `spool32.gp` exports `SpoolSummonsClass` (entry 1)
  and `SpoolChangeClass` (entry 2); `SpoolApplicationClass` stays
  skipped (`PrintControlClass`: section 13az).
- **`.ui` change:** `PrintDialogBox`'s `spoolOptions` was written as a
  record initializer (`SpoolOptions <SFT_DELETE_FILE, ...>`), which C
  cannot take; it is `"mask SO_DELETE"`, the same value
  (`uiPrintControl.ui`).
- **Messages:** the summons' messages return what the asm returned in
  registers as C values or structures: `MSG_SPOOL_SUMMONS_GET_PRINT_INFO`
  fills a `SpoolSummonsPrintInfo` (mode, spool options, retries, copies,
  timeout), `..._GET_PRINTER_STRINGS` returns the block of names with
  its size and the current printer, `..._GET_PRINTER_MARGINS` fills a
  `PCMarginParams` and returns `TRUE` if the driver could not be loaded,
  `..._GET_PRINTER_OPTIONS` returns 1 on an error. The status and apply
  messages of the gadgets are declared with the prototypes of their
  gadgets (`GEN_ITEM_GROUP_STATUS_MSG`, `GEN_VALUE_STATUS_MSG`, ...).
  `MSG_SPOOL_SUMMONS_FREE_UI_BLOCK_AND_DRIVER` takes the optr of the UI
  and the driver's 32-bit handle.
- **Printer drivers:** they are called through `DriverStrategy` with
  `DriverRegs` (section 7): `DR_PRINT_DRIVER_INFO` and
  `DR_PRINT_DEVICE_INFO` give pointers (`DR_dsSi`) into the driver, not
  blocks to lock; `DR_PRINT_GET_MARGINS` gets a PState with the
  `JobParameters` behind it (`PS_JOB_PARAMS`), zeroed before
  `DR_PRINT_EVAL_UI` fills it; an escape gets its number in `DR_di`
  too, which the driver clears when it does not know it
  (`DR_PRINT_ESC_GET_OUTPUT_FORMAT`: PostScript or PDF for the file's
  moniker and default name). The last driver freed stays loaded (the
  cached driver), as in the asm. `UserLoadExtendedDriver` took the
  PState to set as a `word` (`testAndSetBX`), which cut a 32-bit handle;
  it is a `dword` now, declared in `ui.goh` for Port32 and exported by
  `ui32.gp`.
- **PageSizeControl instance data:** `uic -g` names instance variables
  by position, and `Include/spool.uih` has the margins as four words;
  on Port32 `spool.goh` declares them so (`PZCI_marginLeft` ...
  `PZCI_marginBottom`) and `PZC_MARGINS(pself)` reads them as the
  `PCMarginParams` `PZCI_margins` was (same layout).
- **UI library fix:** `MSG_META_GET_INI_CATEGORY` and
  `MSG_META_GET_HELP_FILE` (`GenClass`) wrote a null after a string
  that filled the caller's whole buffer (a printer's category of 64
  bytes into `INI_CATEGORY_BUFFER_SIZE`): one byte past the buffer.
  They cut the string to the buffer now.
- **Errors:** `UISpoolErrorBox` shows the strings of `SpoolErrorBlock`
  in `MSG_GEN_APPLICATION_DO_STANDARD_DIALOG` of the block owner's
  application. It is called, not sent: its strings are in a block it
  unlocks afterwards and in a buffer of the stack. The error table
  (`ErrorArray`) is read as little-endian word pairs (chunk, argument
  type). The full messages are used only when `[ui] productName` is
  "Ensemble", as in the asm; otherwise the generic ones.
- **`PZCA_LOAD_SAVE_OPTIONS`:** the PageSizeControl's apply finds the
  `SpoolChangeClass` dialog above it (`MSG_GEN_GUP_FIND_OBJECT_OF_CLASS`).
  When that dialog is built and has been opened (its right bound is not
  0), it marks the application's options changed
  (`MSG_GEN_APPLICATION_OPTIONS_CHANGED`), as the asm did.
- **Not taken over:** the build options of the default spooler only:
  no labels (`_LABELS`), the unavailable qualities disabled, not hidden;
  no `_OVERRIDE_DEFAULT_PRINT_QUALITY`, `_SINGLE_PRINT_OPTIONS_INI_CATEGORY`,
  `_HACK_20_FAX`, `GPC_ONLY`; single-byte printer names (no
  `ConvPrinterNameToIniCat`). The EC stack borrowing of
  `SpoolSummonsInitialize` is not needed.
- **Test:** `library.ui.boot.summons` (`test_ui_boot summons`, steps 490
  to 499) with `[spool] uiOptions` for the timeout and print to file,
  and two printers: PostScript (`pscript.geo`, port `FILE`) and an
  Epson FX-85 (`epson9.geo`). uiboot loads `spool.geo`, copies its
  `PrintUI` (the resource number from `spool32_res.h`, the block's
  output a plain object; the output's `MSG_PRINT_CONTROL_GET_OUTPUT`
  and `MSG_PRINT_NOTIFY_PRINT_DB` path is tested with the PrintControl,
  section 13az), waits for the spooler's process to attach (it
  reads `uiOptions` then), finds the summons
  by its class (entry 1), sets it up as the PrintControl does (driver
  type, UI level, attributes, page range) and brings it up under its
  primary. Checked: the default printer and its only quality; the
  Epson's three qualities; pages 2 to 4, three copies and collating;
  low quality and text (draft); the options dialog with the paper's
  largest width; printing to a file (the triggers swapped, the paper
  announced); the margins; the dialog going down.

## 13az. The PrintControl (`Library/Spool/UI/uiPrintControl*.goc`)

- **Where:** `PrintControlClass` (the controller an application prints
  with) and the method of `SizeVerifyDialogClass` are
  `UI/uiPrintControl.goc` (after `uiPrintControl.asm`); its small
  routines (temporary data, the print dialog built and destroyed, the
  copies of the spooler's resources, the address control) are
  `UI/uiPrintControlUtils.goc` (after `uiPrintControlUtils.asm`).
  `uic -g` now also makes `PrintControlUI`, `PrintControlToolboxUI`,
  `SizeVerifyUI` and `ProgressUI`. `spool32.gp` exports
  `PrintControlClass` (entry 0) and `SizeVerifyDialogClass` (after the
  C stubs, where `spool.gp` has it after `incminor PostZoomerMessages`);
  the `@classdecl` of `SizeVerifyDialogClass` stays in
  `uiSpoolSummons.goc` (`uiManager.asm` had both classes).
- **`TempPrintCtrlInstance`:** `TPCI_jobParHandle`,
  `TPCI_printBlockHan` are `MemHandle`, `TPCI_fileHandle` a
  `FileHandle`, `TPCI_gstringHandle` a `GStateHandle` (the asm's words
  and a `ChunkHandle` cut 32-bit handles; `spool.goh`).
- **Messages (`spool.goh`, Port32 only):**
  - `MSG_PRINT_CONTROL_REPORT_STRING(PCProgressType, char *)` is a
    message of its own; as an `@alias` of
    `MSG_PRINT_CONTROL_REPORT_PROGRESS` (word, word) its pointer did not
    fit the parameters the method gets.
  - `MSG_PRINT_CONTROL_VERIFY_PRINT`, `_SCALE`, `_CANCEL` have the
    prototype `GEN_TRIGGER_ACTION` (the trigger's optr): the asm took
    the block of the SizeVerifyDialog that sent them in CX; the triggers
    of Port32 send their optr (section 13y).
  - `MSG_PRINT_CONTROL_VERIFY_COMPLETED(Boolean cont)`: the parameter
    was named `continue`, a word of C.
  - The register returns are C returns and filled structures as goc
    `-cg` makes them (`GET_PAPER_SIZE`, `GET_PRINTER_MARGINS`,
    `GET_TOTAL_PAGE_RANGE`, `GET_DOC_SIZE` ...);
    `MSG_PRINT_GET_MAILBOX_OBJECT_TYPE` returns `TRUE` (the carry) when
    there is no address control.
- **Outputs:** the messages to `PCI_output` and `PCI_docNameOutput` are
  recorded with the PrintControl's optr as first parameter and go
  through `MSG_GEN_OUTPUT_ACTION` (GenProcessAction). An output of the
  same thread gets them at once, inside the PrintControl's method
  (`MSG_PRINT_VERIFY_PRINT_REQUEST` within `MSG_PRINT_CONTROL_PRINT`).
- **Routines:** `PCCallSummons`/`PCCallAddressControl` (message in AX)
  are `PCGetSummons`/`PCGetAddressControl`; the callers send their own
  messages. `GenAddChildUpwardLinkOnly` (UI library) and
  `WillDocumentFit`, `SpoolAddJob` (Process/) are declared in
  `UI/uiInt.goh`, since `spoolLocal.h` and `spoolC.h` cannot be included
  with `spool.goh`. `TokenLoadMonikerChunk` returns `TRUE` when it found
  the moniker (the application's name, `JP_parent`).
- **Behaviour change:** a job aborted after it was drawn (the
  SizeVerifyDialog's cancel, `PSF_ABORT`) keeps its parameters until
  the queued `MSG_PRINT_CONTROL_PRINTING_CANCELLED`, which deletes its
  spool file; the asm freed them first and left the spool file in
  `SP_SPOOL`.
- **Address control:** the messages of the mailbox's
  `MailboxSpoolAddressControlClass` (`Internal/mboxInt.goh`) are sent
  as in the asm; the mailbox library is not ported, so that mode is
  not tested. `MSG_MSAC_PRINTING_COMPLETE` is `void` in C: the job is
  the address control's whenever there is one (the asm's carry was
  always set then).
- **Not taken over:** single-byte strings only (no DBCS), no
  `_HACK_20_FAX` margins, no `_LABELS` margins in
  `MSG_PRINT_CONTROL_CALC_DOC_DIMENSIONS`; the EC checks of the
  parameters.
- **Test:** `library.ui.boot.printctrl` (`test_ui_boot printctrl`,
  steps 500 to 512), with the printers of `summons` and `filestr.geo`
  and `eps.geo` (the PostScript driver's header) installed. uiboot
  makes a PrintControl (entry 0) in its primary with an output of its
  own (`UBPrintAppClass`) that verifies, names the document, reports
  progress (page, percent, text), draws a page or gives up. Checked:
  `MSG_PRINT_CONTROL_INITIATE_PRINT` brings the print dialog up and the
  output hears `MSG_PRINT_NOTIFY_PRINT_DB` (visible, then not visible);
  "Print To File" of the dialog (the trigger's `PCPT_PRINT_CTRL`
  output) prints through the verify request, the name, the progress
  dialog and `SpoolAddJob` to `DOCUMENT/UBPRINT.PS` (one page, the
  title); a document larger than the paper brings up the
  SizeVerifyDialog (the faxing cancel trigger not usable), "Scale"
  prints it scaled (`[0.192 0 0 0.192 18 108]` instead of
  `[1 0 0 1 106 146]`), "Cancel" prints nothing and leaves no spool
  file; an output that gives up (`MSG_PRINT_CONTROL_PRINTING_CANCELLED`)
  leaves no job and no spool file; the PrintControl not usable takes
  its dialog down.
- **Open:** (fixed in section 13ba: `SpoolInfo` did not find a job
  between its `SpoolAddJob` and the queue the process made for it; the
  test now checks the job's parameters) the delayed
  `GWNT_SPOOL_PRINTING_COMPLETE` (`MSG_META_DISPATCH_EVENT`), the fax
  trigger (needs a fax driver) and the address-control mode are not
  tested.

## 13ba. The printer control panel and the spooler's application (`Library/Spool/Process/processControlPanel.goc`, `processApp.goc`)

- **Where:** the "Printer Status" dialog (`PrinterControlPanel` of
  `UI/uiPrinterControlPanel.ui`) is `Process/processControlPanel.goc`
  (after `processControlPanel.asm`): the printers of the ini file in a
  dynamic list, the jobs of the one chosen in a list of `GenItem`s, the
  triggers "Make Next" (`SpoolHurryJob`), "Make Last"
  (`SpoolDelayJob`), "Cancel Print Job" (`SpoolDelJob`) and the minute
  timer. `MSG_SPOOL_SHOW_PRINTER_CONTROL_PANEL` (`spool.goh`) brings it
  up. `SpoolInfoQueueForPrinter`/`SpoolCheckJobAndPrinter` (the jobs of
  a port's queue for one printer) are in `processQueue.c`.
- **Process and application:** `SpoolProcClass` is a `GenProcessClass`
  again (`spool.goh` had it so; the C process was a `ProcessClass`),
  with the application object `spoolAppObj` (`SpoolApplicationClass`,
  `UI/uiSpoolApp.ui`; `spool32.gp`: `appobj spoolAppObj`, entry 3
  exports `SpoolApplicationClass`). Its methods are those of
  `processApp.asm`: `MSG_GEN_PROCESS_OPEN_APPLICATION` and `_CLOSE_`
  put the application on and off `GCNSLT_SHUTDOWN_CONTROL`,
  `MSG_META_CONFIRM_SHUTDOWN` asks (`ShutDownText`, `SuspendText`)
  while jobs want a warning, `MSG_SPOOL_APP_DETACH_CHOICE` answers
  `SysShutdown(SST_CONFIRM_END)`, `MSG_META_QUIT` is refused,
  `MSG_SPOOL_JOB_ADDED`, `_REMOVED` (now sent: `SpoolSendJobNotification`)
  rebuild the panel's list.
- **Loaded by the UI:** the UI loads `spool.geo` from `SP_SYSTEM` as an
  application at its start (`UserLoadSpooler`, `userMain.goc`, after the
  pen mode), unless `[ui] noSpooler` is true; `uiSpoolerHandle` keeps
  its process. A spooler that cannot be loaded leaves the system without
  printing (the asm gave up and exited).
- **Without an AppLaunchBlock** (the spooler used as a library before
  the UI loaded it, a test without UI, `[ui] noSpooler`): the process
  starts the spooler (`SpoolBirth`, `[spool] uiOptions`) but attaches no
  application, and its detach goes to `ProcessClass` directly (the
  asm's error checking died: `UI_Attach` needs the block).
- **Kernel:** `GeodeUseLibrary` of a library with a process that is
  loaded already (the spooler the UI loaded as an application) uses it
  (`GeodeLoadLow`, as `UseLibraryDriverCommon`'s `checkLoaded`); it
  failed with `GLE_NOT_MULTI_LAUNCHABLE`.
- **Headers:** the internal messages of `SpoolProcClass` are imported in
  `Library/Spool/spoolProc.goh` (`@importMessage
  SpoolProcInternalMessages`, the order of `spoolConstant.def` without
  the printing dialog's two), with `SpoolApplicationClass`; included by
  `UI/uiConstant.goh` and `Process/processInt.goh` (the latter defines
  `SPOOL_TYPES_FROM_GOH`, so `spoolLocal.h` takes the types of
  `spool.goh` instead of `spoolC.h` in the `.goc` files of `Process/`).
- **SpoolInfo (fix):** a job added while its port had no queue waits
  for `MSG_SPOOL_CREATE_THREAD`; `MapJobIDtoHandle` searched the queues
  only, so `SpoolInfo`, `SpoolDelJob` did not find it until the process
  had made the queue, and a short job was printed and gone by then
  (the PrintControl's jobs, section 13az; the asm behaved the same).
  `PrintQueue` has `PQ_pendingJobs` (Port32), the jobs waiting for their
  queue chained by `JIS_next`: `MapJobIDtoHandle` finds them,
  `SpoolInfo` reports them not printing, `SpoolDelJob` removes them
  (with their spool file under `SO_DELETE`, no notification: they were
  not announced), `SpoolHurryJob`/`SpoolDelayJob`/`SpoolModifyPriority`
  return `SPOOL_OPERATION_FAILED`; `MSG_SPOOL_CREATE_THREAD` ignores a
  job no longer pending; the queue block is not freed while jobs wait.
- **Monikers:** a job's entry is a gstring moniker made from the asm's
  template (`PCPMonikerStart`) byte by byte, in the DOS16 gstring format
  (clip rectangle and text per column: document, program, pages, minutes
  waiting or "Printing"); `MSG_GEN_REPLACE_VIS_MONIKER` (`VMDT_GSTRING`)
  adds the header. The font's height and average width come from a
  gstate of the panel, or of the screen while it has none.
- **uic:** `uic -g` now also makes `SpoolAppUI`, `PrinterControlPanelUI`
  and `ErrorBoxesUI`, with `NO_EMOM` (no `SpoolEMOM`: the express menu
  object manager, `Library/User/UI/uiEMOM.asm`, is not ported) and
  `NO_ERROR_BOX_BUFFERS` (`uic -g` has no `dup`; the error boxes are not
  ported) defined for the Port32 build only (`Library/Spool/CMakeLists.txt`).
  The `.goc` files refer to the objects by name (`@call JobList::...`);
  tables of the resources' optrs are filled at run time (a static
  initializer has the unrelocated resource IDs).
- **Not taken over:** the express menu's "Printer Status" trigger
  (`MSG_SPOOL_EXPRESS_MENU_CONTROL_ITEM_CREATED`, `SpoolEMOMClass`),
  the printing dialog (`_PRINTING_DIALOG`: kill, pause), DBCS; the
  `TimerStop` of the minute timer passes the timer's ID (`panelTimerID`).
- **Test:** `library.ui.boot.spoolpanel` (`test_ui_boot spoolpanel`,
  steps 520 to 529): the UI loads the spooler (the other variants set
  `[ui] noSpooler`), uiboot adds three jobs to a file that wait (`[spool]
  noPrinting`) and asks for the panel. Checked: the printer list (the
  Epson; "PS File" prints to a file: "Print to File") with the printer
  that has jobs chosen, the jobs in order with gstring monikers and a
  gstring title, the first selected (printing: only cancel), the next
  (make last), the last (make next), make next and make last (the list
  and `SpoolInfo`'s queue in the new order), cancel, the Epson's empty
  queue ("None", no trigger), the close trigger. `library.spool`
  (`TestQueueInfo`): a job found by `SpoolInfo` right after
  `SpoolAddJob`, `JobStatus` and `JobParameters`, the queue's order,
  hurry, delay (the first job and a job in place refused), delete (the
  spool file gone, then `SPOOL_JOB_NOT_FOUND`), a job deleted right
  after it was added, the rest printed. `library.ui.boot.printctrl`
  checks the job's parameters (`SpoolInfo` when the job was created).
- **Open:** the express menu object manager (done: section 13bb); the
  panel at the bottom right was not a fault (section 13bb); the
  spooler's error boxes (`Process/processError.c` logs); jobs waiting
  for their queue are not saved in the state file on a detach.

## 13bb. The express menu object manager (`Library/User/UI/uiEMOM.goc`, `uiEMTrigger.goc`)

- **Where:** `EMObjectManagerClass` (`uiEMOM.goc`, after `uiEMOM.asm`)
  and `EMTriggerClass` (`uiEMTrigger.goc`), exported by the UI
  (`ui32.gp`, after `IACPUnbindToken` as in `ui.gp`). Nothing of them
  was in C before. At `MSG_META_ATTACH` the manager asks every express
  menu (`GCNSLT_EXPRESS_MENU_OBJECTS`) for one object per entry of its
  class array (`MSG_EXPRESS_MENU_CONTROL_CREATE_ITEM`) and joins
  `GCNSLT_EXPRESS_MENU_CHANGE`; a menu that comes later
  (`GCNEMNT_CREATED`) is asked the same, one that goes
  (`GCNEMNT_DESTROYED`) is forgotten with its objects removed. Each
  object made is handed to `MSG_EMOM_INITIALIZE_ITEM` (the subclass's).
  `MSG_META_DETACH` destroys the objects
  (`MSG_EXPRESS_MENU_CONTROL_DESTROY_CREATED_ITEM`) and waits for one
  `MSG_EMOM_ACK` per object (an `EMTrigger` sends it from
  `MSG_META_FINAL_OBJ_FREE`); `MSG_META_DETACH_COMPLETE` frees the
  records of the menus.
- **EMTriggerClass:** `EMTI_ackDestination` is an `optr` (`emTrigC.goh`
  declared a word; the asm keeps a dword). `emTrigC.goh` includes
  `gTrigC.goh` for its superclass.
- **emomC.goh:** `EMOMAttrs` and its bits are defined before the
  messages that take them (they came after `@class`).
- **Geode reference:** the asm added a reference to the geode that owns
  the manager's class (the class's segment); Port32 takes the owner of
  the object's block (`MemOwner`), the geode whose classes it uses.
- **Relocation:** the class pointers of the class array
  (`CEMCIP_class`) are converted by `MSG_META_RELOCATE` /
  `_UNRELOCATE` (`RELOC_RELOC_ENTRY_POINT`); under Port32 that only
  matters for a state file, a loaded resource has the absolute pointer.
- **Differences:** an object made a second time for the same menu and
  slot (a menu that answered twice) is destroyed and not initialized
  (the asm died: `EMOM_SLOT_ALREADY_FILLED` stays for the class array's
  check); `MSG_EMOM_SET_ATTRS` and `_GET_ATTRS` are implemented (no
  handler in the asm); `EMOMA_DETACH_WITH_SYSTEM` puts the manager on
  the application's active list as in the asm.
- **The spooler's manager:** `spoolEMOM` (`SpoolEMOMClass`, exported by
  `spool32.gp` after `SizeVerifyDialogClass`, as in `spool.gp`) is on
  the active list of `spoolAppObj` again: its "Printer Status" trigger
  (`MSG_EMOM_INITIALIZE_ITEM`, after `SpoolExpressMenuControlItemCreated`
  in `processControlPanel.asm`: the moniker, short in the simple UI,
  `MSG_SPOOL_SHOW_PRINTER_CONTROL_PANEL` to the spooler's process,
  `HINT_TRIGGER_BRINGS_UP_WINDOW`) sits in every express menu's control
  panel area. `uic -g` cannot write the class of `EMOMDefClass` into a
  chunk of bytes, so `NO_EMOM_CLASS_DATA` (replacing `NO_EMOM`,
  `Library/Spool/CMakeLists.txt`) drops the `classes` data of the `.ui`
  and `SpoolEMOMClass`'s `MSG_META_ATTACH` makes the same array (one
  `EMTriggerClass`, `CEMCIF_CONTROL_PANEL`, `CEMCIP_SPOOL_CONTROL_PANEL`)
  with `MSG_EMOM_SETUP` before it attaches.
- **Test:** `library.ui.boot.spoolpanel`, steps 530 to 540: the trigger
  in the field's express menu (an `EMTrigger`, usable, acking to an
  `EMObjectManager`, "Printer Status", its action and hint), pressed (the
  panel up, closed), a second express menu (`UBEMC` in the primary: a
  trigger there, the manager with two objects in two menus), that menu
  gone (`GCNEMNT_DESTROYED`: its trigger removed, one menu left), the
  manager detached (its trigger destroyed and acked, its records freed,
  no trigger left in the field's menu).
- **The panel's place:** the panel (system modal: its parent is the
  screen) is centred on the screen as in the 16-bit build; under
  `geos-xserver.sh` the screen and field are 1024x768, and the test's
  screenshots show only their top left 640x480, where the panel looked
  placed at the bottom right. Step 532 checks it is centred.

## 13bc. The help controller (`Library/User/Help`)

- **Where:** `HelpControlClass` and `HelpTextClass` with one `.goc`
  beside each `.asm` of `Library/User/Help` (`helpControl`,
  `helpTextClass`, `helpTextUtils`, `helpHistory`, `helpLink`,
  `helpHint`, `helpFirstAid`, `helpName`, `helpRoutines`, `helpUtils`,
  `helpFile`, `helpPointerImage`, `helpHelp`; `helpC`, `helpEC`,
  `helpManager` only include `helpInt.goh`). Shared declarations:
  `helpConstant.goh` (after `helpConstant.def`), `helpText.goh`,
  `helpInt.goh`. `helpControl.ui` goes through `uic -g` as `helpUI`
  (prolog `helpControlUI.goh`; the name keeps it apart from
  `helpControl.goc`); `PointerImages` is a data resource of
  `helpPointerImage.goc`. `ui32.gp` exports both classes,
  `HelpSendHelpNotification` and `HelpSendFocusNotification` and has
  the resources `HelpControlUI`, `HelpControlStrings`, `PointerImages`.
  Nothing of help was in C before.
- **Routines:** the asm's `HELP_LOCALS` frame (`.enter inherit`) is a
  `HelpLocals` struct passed by pointer with the controller's optr;
  `TRUE` returns stand for the asm's carry.
- **helpCC.goh:** under `GEOS_PORT32` the history list's query
  (`MSG_HC_GET_HISTORY_LIST_MONIKER`, `GEN_DYNAMIC_LIST_QUERY_MSG`),
  the history list's apply (`MSG_HC_GOTO_HISTORY`,
  `GEN_ITEM_GROUP_APPLY_MSG`) and the first aid list's status
  (`MSG_HC_CHOOSE_FIRST_AID`, `GEN_ITEM_GROUP_STATUS_MSG`) take their
  prototypes (they were `NEEDS PROTOTYPE` or a lone `cx`);
  `MSG_HELP_CONTROL_GET_CURRENT_CONTEXT`'s parameter type is spelled
  right; `HelpSendFocusNotification` is declared.
- **History block:** `HelpHistoryBlockHeader` has the chunks of its two
  arrays (`HHBH_history`, `HHBH_goBack`) after `HHBH_current`; the asm
  used the constants `HELP_HISTORY_CHUNK`, `HELP_GO_BACK_CHUNK`.
  `HHSameFile` takes the last entry if the current one is gone, and
  `HHDeleteHistory` keeps `HHBH_current` within the entries left (first
  aid goes back by deleting entries; the asm left the current entry
  past the array, which `MSG_HELP_CONTROL_GET_CURRENT_CONTEXT` read).
  `MSG_HELP_CONTROL_GET_CURRENT_TITLE` returns no chunk when the entry
  has no title (no history feature, as in first aid): the asm
  dereferenced the null chunk.
- **Titles:** the history title (the first paragraph) is read through
  `TRT_POINTER` into a buffer: `MSG_VIS_TEXT_GET_TEXT_RANGE` takes its
  `TextReference` by value, so a chunk it allocates is not seen.
- **Keys:** the arrows of the help text are those of the asm's DBCS
  table (down and up scroll, right and left go to the next or previous
  link, as the joystick); its SBCS table had them crossed.
- **Help files:** the map item `HelpFileMapBlock` keeps the DOS16
  layout (packed). The pages are DB items written by
  `MSG_VIS_TEXT_SAVE_TO_DB_ITEM` (DOS16 layout, section on
  `tsLoadSave.goc`); the element and name arrays are LMem VM blocks
  whose elements are packed to DOS16 (section 14.2). DOS16 help files
  are read as they are (ctest `library.text` step 63:
  `DIRLS11.000` of the product).
- **Compression:** help files compressed with the PKware compression
  library (`HCT_PKZIP`) load it (section 13bd); `noCompressLibrary`
  only when it cannot be loaded.
- **HTML help:** `ThreadCreate` passes a word and a launch block handle
  is 32 bits, so the thread that connects to the HTML viewer (`HTHP`)
  gets the slot of a static table (claimed and emptied atomically).
  The name `<file>.htm#<context>` is cut to `ALB_dataFile` (the asm
  copied a `PathName` into the `FileLongName`).
- **Not done:** no `MULTI_LANGUAGE`. (The UI's own help objects:
  section 13be.)
- **Test:** `library.ui.boot.help`, steps 550 to 569. uiboot makes a
  help file in `SP_HELP_FILES` the way GeoWrite's "Generate Help File"
  does (`documentHelp.asm`): three pages of a source text with names,
  contexts (category, question, answer) and a link each; the element
  arrays copied (`VMCopyVMBlock`) from a transfer item of the whole
  source; each page pasted (`MSG_VIS_TEXT_REPLACE_WITH_TEXT_TRANSFER_FORMAT`)
  into a text object on those arrays and saved runs only to a DB item
  its name holds; the names given `HelpFileNameData`'s room; token
  `hlpf`. Normal help comes up for "TOC" (context, file, title, text),
  follows the link by Tab and Enter on the help text, goes back, closes
  (no file, no history); first aid goes TOC, chapter, article (the
  first aid list on each type), the TOC chosen in the list, a link
  followed and jumped back, closed; the required features and dialog
  hints of both types are checked.

## 13bd. The compression library (`Library/Compress`)

- **Where:** `compress.geo` ("PKware Compression Library", token
  `CMPL`) with one C file beside each `.asm`: `compressMain.c`
  (`CompressDecompress`), `compressIO.c` (`ReadData`, `WriteData`),
  `compressManager.c` and `memory.c` (no code: the files are compiled
  one by one, and the kernel exports `memcpy`, `memmove`, `memset`,
  `memcmp` that `memory.asm` assembled in); `compressConstant.h`,
  `compressVariable.h` after the `.def` files. `implode.c`,
  `explode.c`, `pklib.h` (the PKWARE Data Compression Library) are the
  C of the 16-bit build, unchanged, compiled without `__GEOS__` (their
  `read_buf`/`write_buf` take a `void *param`). `compress32.gp` keeps
  `compress.gp`'s entry order.
- **Entries:** entry 0 is `CompressDecompress` (the help controller
  and GeoWrite take entry 0 by `ProcGetLibraryEntry`), entry 1 the
  same routine under the asm's name `COMPRESSDECOMPRESS`. The
  parameters and the result are those of `compress.h`: the number of
  bytes written, 0 on an error (and a fatal error in EC code on bad
  data, as the asm).
- **State:** the asm kept a call's state in `idata` behind one
  semaphore (`DecompSem`), one call at a time. Port32 keeps it in a
  `CompressState` on the caller's stack that the read and write
  routines get through pklib's `param`, so calls run at once and the
  library has no entry routine. The work buffers (`TCmpStruct`,
  `TDcmpStruct`) are allocated per call with their Port32 sizes (the
  asm's `PK_COMPRESS_BUFFER`/`PK_DECOMPRESS_BUFFER` were the 16-bit
  sizes).
- **Files:** `FileRead` of up to the buffer pklib asks for (at most
  0xffff); a short read is the end, another error ends the data.
- **Data:** the format is PKWARE's; data of another implementation
  decompresses (the example of zlib's `contrib/blast`). Data written by
  the 16-bit library is not checked: it would have to come from the
  16-bit GEOS itself (QEMU), and the repository has no compressed help
  file or other sample.
- **Long name:** a geode of the port has no GEOS file header, so on a
  host of DOS names `GeodeUseLibrary("PKware Compression Library")`
  finds nothing; the help controller then loads `compress.geo`
  (`helpLink.goc`).
- **Test:** `library.compress` (buffers as text and as binary, a
  file from its position to a file at its position, buffer to file to
  file to buffer, almost 64K, one byte, the same output twice, both
  entries, the `blast` example, two threads at once);
  `library.ui.boot.help` steps 570 to 575: a help file whose pages are
  compressed as GeoWrite's `CompressDBItem` does (a word of the size,
  the data compressed as text), normal help up on its TOC with the
  library loaded, a link followed, closed with the library freed.

## 13be. The system's help objects (`Library/User/UI/uiMain.goc`)

- **Objects:** `SysHelpObject` (system help, `HT_SYSTEM_HELP`, no close
  feature, its children destroyed when not interactable) and
  `SysModalHelpObject` (system modal help, `GIA_SYS_MODAL`, no history)
  are `HelpControlClass` objects of the resource `HelpObjectUI`
  (`notDetachable`, in `ui32.gp`), `UIApp`'s children and on its active
  list; `UIApp` has `ATTR_GEN_HELP_FILE` "ui", as `uiMain.ui`.
- **Wiring, as the asm:** the UI's process puts both on the system's
  `GAGCNLT_NOTIFY_HELP_CONTEXT_CHANGE` list when it opens (after the
  spooler; `userMain.goc`); a field makes them usable when it attaches
  and not usable when it shuts down (`genField.goc`); an application
  that loses the full screen sends `IC_DISMISS` to `SysHelpObject`
  (`genAppAttDet.goc`). The field and the application leave them alone
  when `ui.geo` is a library only (not `SGIT_UI_PROCESS`: `UIApp` has
  no thread then).
- **Tests' specific UI:** `UIApp` attaches its help controllers, so
  `tspui` (the stand-in specific UI of `library.ui.gen`, `.system`,
  `.app`) builds views and interactions (`TSBuildView`,
  `TSBuildInteractionGroup`, plain composites); its routines in
  `SpecificUIRoutine` order come first, `tspState` is now entry 8.
- **MSG_META_BRING_UP_HELP:** `GenClass` sends help notification for
  its `ATTR_GEN_HELP_CONTEXT` with the help file and help type found up
  the tree (an application without a help type gives system help);
  without a context it queues the message (at the front) to its
  visual parent. `VisClass` passes it to its parent (the asm's
  `VisCallParentEnsureStack`). The context is copied before the calls
  up the tree.
- **Test:** `library.ui.boot.help` steps 576 to 584: `UIApp`'s two
  children are help controllers of the two types and usable;
  `MSG_META_BRING_UP_HELP` to a trigger without help in a dialog with a
  help context and file brings up `SysHelpObject` on that context (the
  application's normal help controller stays down); the application
  losing the full screen dismisses it; system modal help comes up in
  `SysModalHelpObject` and closes.

## 13bf. The ANSI C library (`Library/AnsiC`)

- **Where:** `ansic.geo` ("ANSI C Library", token `ANSI`) with one C
  file beside each `.asm`: `ansic.c` (`AnsiCEntry`, the private data
  of each geode), `string_asm.c`, `memory_asm.c`, `malloc_asm.c`,
  `stdlib_asm.c` (`qsort`, `bsearch`), `stdio_asm.c` (the streams);
  the C of the 16-bit build `string.c` (`atoi`, `itoa`, `strrev`) and
  `stdio.c` (`sprintf`, `vsprintf`), now under their C names (the
  pascal names of the 16-bit compilers were upper case); `ansic.h`,
  `ansicErrors.h` after the `.def` files, and `scanf.c` (`sscanf`,
  `fscanf`), which takes its numbers from `math.geo`
  (`FloatAsciiToFloat`, section 13bg) and so imports it, as `ansic.gp`.
  It is GEOS's own C library: the routines are written out, nothing
  goes to the host's C library, and the library is compiled with
  `-fno-builtin -fno-tree-loop-distribute-patterns` so its loops do
  not become calls of `memcpy` or `memset`.
- **Entries:** `ansic32.gp` keeps `ansic.gp`'s numbers; each routine
  is exported under the asm's name (`STRCPY`, `_MALLOC`...), a client
  that imports the C name gets the same routine. The old entries
  (`MEMCPY_OLD`..., `strncat_old`) are the same routines as the new
  ones (the asm fell through to them). The kernel's `memcpy`,
  `memmove`, `memset`, `memcmp` (section 13bd) come first for a client
  that imports those names. Empty entries for now: `sscanf`, `fscanf`
  (52, 53). Not ported: the DBCS entries and the Watcom runtime
  (`__U4M`...).
- **Strings:** SBCS. As the asm: `strchr`/`strrchr` find the null for
  a null char (the low byte of `c` counts), `strpos`/`strrpos` return
  0xffff for nothing, `strncat` with length 0 writes nothing (not even
  a null), `strcspn` with an empty set is `strlen`, `strspn` 0,
  `strpbrk`/`strrpbrk` NULL, `strstr` of an empty string the string
  itself, `atoi` reads digits only (no sign), `memccpy` returns the
  destination (not the byte after the copied char), `memchr` of 0
  bytes NULL. Different: `strcmp`, `strncmp`, `memcmp` return the
  difference of the first differing bytes as unsigned chars (the asm
  subtracted them in 8 bits and sign-extended, so a difference above
  127 had the wrong sign); `strncpy` returns the destination (the asm
  returned nothing in particular). Counts are `size_t` where
  `string.h` says so.
- **malloc:** as the asm, a heap per geode (the `geodeHan` passed, or
  the current process for `NullHandle`), its blocks owned by that
  geode: blocks of up to 511 bytes are chunks of fixed 1024-byte LMem
  heaps with `LMF_NO_HANDLES | LMF_NO_ENLARGE | LMF_RETURN_ERRORS`; a
  heap that becomes empty is freed. Larger ones are a fixed block each
  with its handle at the start. Each kind is listed in a block of
  handles (grown by 8 slots) whose handle is in the geode's private
  data. Port32: the private data has 6 words per geode instead of 3
  (two per 32-bit handle: small list, large list, streams), the data of
  a large block starts at 8 (malloc'd memory is 8-aligned, as chunks
  are), the asm told the kinds apart by the pointer's offset in its
  segment, Port32 by looking for the heap of the geode that holds the
  pointer. Sizes are words: more than 0xffff - 8 bytes is NULL; size
  0 is a fatal error in EC code (`GEO_MALLOC_PASSED_SIZE_OF_ZERO`), NULL
  otherwise. `realloc` of a small block resizes it in place or moves it
  into a new block (`malloc`, copy, `free`); of a large one it is
  `MemReAlloc`; to size 0 it frees and returns NULL; of NULL it is
  `malloc`. The fatal errors are those of `ansicErrors.def`, numbered
  in its order.
- **qsort, bsearch:** `qsort` sorts with the kernel's `ArrayQuickSort`
  as the asm (equal elements end up as there). The asm's callback found
  the compare routine in `qsort`'s stack frame; `ArrayQuickSort` passes
  a word, so Port32 keeps the routine in one of 32 slots and passes the
  slot (a compare routine may sort, threads sort at once; with all
  slots in use `qsort` waits a tick). A compare routine returns an int
  of 32 bits and only its sign counts (the asm took the 16 bits of an
  int). `bsearch` halves as the asm does, so it finds the same one of
  equal elements; its EC check that the half fits in 64K is gone.
- **sprintf:** the C of the 16-bit build, unchanged in what it
  supports: `%d %u %x %X %s %c %%`, `%w` (WWFixed, four decimals),
  the flags `- 0 + space #`, a width or `*`, `l`; the digits of a
  precision add to the width (`%5.2d` is width 52) and `.*` takes no
  argument; `%f` takes its double and prints `X`, as does an unknown
  conversion. Port32: an argument without `l` is an int, which has 32
  bits (`%d` of 100000 prints 100000), `%c` takes an int.
- **Streams:** as the asm, a stream is a block (`HF_SWAPABLE`) with a
  header and a buffer of 4096 bytes, used as its semaphore
  (`MemPLock`); the `FILE *` is the block's handle (the asm: an fptr
  with the handle in its low word). The streams of the current
  geode are a list whose head is in its private data (words 4 and 5),
  for `fflush(NULL)`; a thread that belongs to no geode has no list.
  The header has the mode word, the offsets of the data's end and the
  next byte, and 32-bit links and file handles. Mode strings, buffering
  (writes of half the buffer or more and reads of what is left go
  straight to the file), `ftell` and `fseek` (relative seeks while
  reading count from the reader), `feof` (the end seen and the buffer
  used up), `fgets` (an `EOF` is stored as the byte 0xff, as the asm
  stored `fgetc`'s low byte), append and binary modes refused, the
  error indicator missing: as the asm.
- **Test:** `library.ansic` (every routine by its entry number: empty
  strings, nulls, chars above 127, the limits of the counted routines,
  empty sets; `memmove` over itself both ways; the old entries; malloc
  over several heaps, alignment, contents, a freed heap gone, `calloc`
  of reused memory, large blocks up to the limit, `realloc` in place,
  moved and from small to large, the heaps of two geodes apart;
  `qsort` with 0 and 1 elements, equal keys, compare results wider than
  16 bits and a nested sort, `bsearch` on odd and even counts; each
  `sprintf` conversion and flag with the 16-bit quirks; the streams in
  a thread of another geode: write, read by bytes, lines and blocks
  beyond the buffer, `ftell`/`fseek` while reading and writing, `feof`,
  `fdopen`/`fdclose`, `fflush(NULL)`, `rename`, `malloc` of
  `NullHandle` on that geode's heap).

## 13bg. The math library (`Library/Math`)

- **Where:** `math.geo` ("Math Library", token `MATH`), with one C file
  beside each `.asm`: `Main/mainMain.c` (`MathLibraryEntry`),
  `Float/floatStack.c` (the stack), `floatLow.c`, `floatHigh.c`,
  `floatFixed.c`, `floatComp.c`, `floatConstants.c`, `floatTrans.c`
  (the transcendental functions), `floatConvert.c`
  (`FloatAsciiToFloat`), `floatFloatToAscii.c`, `floatGlobal.c`
  (the conversions of the C interface), `floatC.c`, `floatEC.c`,
  `floatVariable.goc`, `floatDateTime.c`, `floatFormat.c`;
  `mathConstants.h`, `Float/floatConstant.h` after
  the `.def` files. No host math library: the routines are the asm's
  (the Hart approximations with their coefficient tables, `Sqrt` by
  Newton steps), written out in C; the geode is compiled with
  `-fno-builtin`.
- **The stack holds doubles.** A number on the float stack is an IEEE
  double, the same on every host and compiler; a `FloatNum` (the
  10-byte GEOS-80 number of the asm, `FloatNumStruct` in `math.h`
  under `GEOS_PORT32`) is converted bit by bit when it is pushed or
  popped. Results carry 53 bits instead of 64. `FloatLog` compares
  with 10^n when its result is within 16 units in the last place of
  an integer n, so that log 1000 is 3 and `FloatFloatToAscii` finds the
  same decimal exponent as the asm. `FloatEpsilon` is one unit in the
  last place of the double. `FloatIEEE32ToGeos80` keeps infinity and
  NaN (the asm made a number of them). `FloatAsciiToFloat` gives back a
  character only if it took one (the asm stepped back before the
  string at its end).
- **The stack of a thread** is a block (the asm's: a header and the
  numbers) whose handle (32 bits) is in two thread-private words
  (`ThreadPrivAlloc` on `LCT_ATTACH`). Every new client thread gets one
  (`LCT_NEW_CLIENT_THREAD`, 25 numbers, growing, section 7.1), loses it
  on `LCT_CLIENT_THREAD_EXIT`. `FloatInit` links the thread's earlier
  stack (`MemModifyOtherInfo`), `FloatExit` brings it back. Growing,
  wrapping (the lower half dropped) and the error stack types,
  `FloatSetStackSize`, `FloatGetStackPointer`/`FloatSetStackPointer`,
  the status of the last comparison (`FloatFSTSW`: the flags of
  `lahf`, less 0x9700, equal 0x4600, greater 0x0200) and the random
  generator (x = A x + 1 mod 2^32 in integers, the asm's numbers; the
  seed of the time has no fraction): as the asm.
- **Entries:** `math32.gp` keeps `math.gp`'s numbers. The asm had for a
  routine a far one (`FloatCompFar`), a C stub (`FLOATCOMP`) and for
  the coprocessor libraries an internal one; here they are all one C
  routine with the interface of `math.h`, exported under each name.
  `math.h` under `GEOS_PORT32`: `FloatDwordToFloat(sdword)`,
  `FloatFloatToDword()`, `FloatUnsignedToFloat`,
  `FloatFloatToUnsigned` (the "Unsiged" names fixed), `Float10ToTheX
  (sword)`. `FLOATFLOATIEEE64TOASCII_STDFORMAT` sets `FFAF_FROM_ADDR`
  (the asm passed the number's address without it and took the empty
  stack). Clients that declared a `FloatNum` as `long double` change to
  `FloatNum` (`Appl/SDK_C/FP2Asc`).
- **Left out:** the coprocessor libraries (`int8087.geo`...): no
  `coprocessor` key, `DetectCoProcessor`, `OverwriteRelocationTable`,
  the hardware hooks (`FloatHardware*`, the stack depth and handle of
  `mainThread.asm`) and the thread list; their entries are empty.
- **Date and time numbers** (`Float/floatDateTime.c`, the tables in
  `floatVariable`): a date number counts the days from 1 = January 1,
  1900 to 73049 = December 31, 2099, a time number is the fraction of
  the day (seconds / 86400). `FloatGetDateNumber`,
  `FloatGetTimeNumber`, the year, month and day, weekday, hour, minutes
  and seconds of a number, `FloatGetDaysInMonth` and the parsing of a
  string (`FloatStringGetDateNumber`/`TimeNumber`, by the formats of
  `LocalParseDateTime` in the asm's order) are the asm's. Errors are
  `FLOAT_GEN_ERR` of `math.h` where the asm set the carry (its own
  value was 252); the string routines return -1 for no date or time,
  as their C stubs (`FloatStringGetDateNumber` the format,
  `FloatStringGetTimeNumber` 0): `FLOAT_GEN_ERR` is also
  `DTF_LONG_NO_WEEKDAY`. The register routines and their C stubs are one C
  routine each (`math.h`). `FloatFloatToAscii` of a date or time
  (`FFAF_FLOAT_RESERVED`, `FFDT_*`) formats it with
  `LocalFormatDateTime`, "error" out of range. Kept quirks: a string
  of a weekday only is the next such day from today (the asm's loop);
  `FloatDateNumberGetMonthAndDay` rounds the number (as
  `FloatFloatToDword` did).
- **The formats** (`FloatFormatClass`, the format array): section
  13bh.
- **The static library** `geos_math_float` is the same sources without
  the kernel (`FP_STANDALONE`: one stack per thread of 64 numbers) for
  `test_ffa`, which the Open Watcom dos32 build runs (it builds no
  geodes). No geode or application links it.
- **Tests:** `library.math` (each routine by its entry number: the
  stack of the thread made by `GeodeUseLibrary`, nested stacks,
  growing, wrapping, the stack pointer; the entries of a routine being
  one; GEOS-80 bit patterns, IEEE 64 and 32, dwords and their range;
  arithmetic, DIV, MOD, rounding, factorial; the transcendental
  functions and their errors; comparisons and the status; the stack
  shuffling; the random numbers against the asm's generator;
  `FloatAsciiToFloat`, `FloatFloatToAscii_StdFormat`; the date and
  time numbers, their strings and `FloatFloatToAscii` of them);
  `math.floatFloatToAscii` and `.geosref` (against the output of the
  original library); `library.ansic` (`sscanf`, `fscanf`).

## 13bh. The formats of the math library (`Library/Math`)

- **Where:** `Float/floatFormat.c` (`FloatGenerateFormatStr`,
  `FloatFormatNumber`), the pre-defined formats and their names in
  `Float/floatVariable.goc` (`FormatPreDefTbl`, resource
  `FloatFormatStrings`), `Main/mainMain.goc`
  (`FloatFormatInitFormatNames`, `FloatFormatLocalizeFormats` on
  `LCT_ATTACH`; `FloatLocalizeFormats`), the controller in `UI/`:
  `uiFormatGlobal.goc` (the routines its output calls),
  `uiFormatMethods.goc` (`FloatFormatClass`), `uiFormatInternal.goc`,
  `uiFormatInternalLow.goc`, `uiFormatUtils.goc`, its objects from
  `uiMain.ui` (uic -g, resources `FloatFormatUI` and `ControlStrings`).
  `math32.gp` has `library ui`, as `math.gp`: the asm's far routine and
  C stub of a format routine are one C routine, exported under both
  names, and the controller's class is entry 199.
- **The UI is GPC_ONLY's**, as the 16-bit build (`local.mk`: `-DGPC
  -DGPC_ONLY`): one dialog with the list, the samples (a number, " is
  displayed as: ", the number formatted, in texts that are neither
  editable nor selectable) and the triggers; one child, both features.
- **Data compatibility.** `FormatArrayHeader`, `FormatParams` (97
  bytes) and `FormatEntry` are in documents: under `GEOS_PORT32` they
  are packed (`FORMAT_PACKED`, `math.h`), so the offsets, the tokens
  (a pre-defined format's: `FORMAT_ID_PREDEF` and its byte offset in
  the table; a user's: its byte offset in the format array) and the
  VM block are those of DOS16. `FP_nameHan`/`FP_nameOff` stay words
  and are 0 (no client reads them). `FormatInfoStruc` is no document
  data: `FIS_childBlk` is a `MemHandle` (32 bits), as the controller's
  `formatInfoStrucHan`.
- **Interfaces (`math.h`, `math.goh` under `GEOS_PORT32`):**
  `FloatFormatNumber(token, blk, file, FloatNum *, char *)` returns the
  length; `FloatGenerateFormatStr(FFA_stackFrame *, char *, Boolean
  positive)` takes the frame the asm took from its caller;
  `FloatFormatInit(VMFileHandle)`; `FloatFormatIsFormatTheSame(fis,
  params, token)` returns `FLOAT_FORMAT_PARAMS_MATCH` or `_DONT_MATCH`
  and `FloatFormatAddFormat(fis, params)` the token or 0, as the asm's
  C stubs had them (the old prototypes did not); the controller's
  messages (`MSG_FC_REQUEST_MONIKER`, `MSG_FORMAT_*`) have the
  prototypes of the gadgets that send them (`GEN_DYNAMIC_LIST_QUERY_MSG`,
  `GEN_ITEM_GROUP_*_MSG`, `GEN_BOOLEAN_GROUP_APPLY_MSG`,
  `GEN_VALUE_APPLY_MSG`, `GEN_TRIGGER_ACTION`). `FFCFeatures` and
  `FormatOption` are in `math.goh`. The `MSG_FLOAT_CTRL_*` messages to
  the output are recorded with the handle (`GenControlOutputActionEvent`).
- **Kept quirks:** `HandleStr` set the header/trailer flag also for an
  empty string (it tested a register whose high byte was never 0);
  `FloatFormatIsFormatTheSame` ignores a difference in the last byte
  of the name (`repe cmpsb`, then `cx` = 0). Not kept: the asm's text
  handler for a text it did not know popped its return address.
- **`Format/` and `FloatCtrl/`** are dead code in the asm (no manager
  includes them; `FloatCtrlInfoStruc` and `FLOAT_FORMAT_ADD_ENTRY` are
  defined nowhere). `Format/formatMain.c` and `formatUtils.c` port them
  as plain functions (not exported) with the structure as their
  comments describe it (`Format/formatInt.h`). `FloatCtrl/` has no
  procedure; there is nothing to port.
- **Clients:** a geode that imports `math` now loads `ui` (tests that
  load `math.geo` put `ui.geo` beside it).
- **Tests:** `library.math` (the format routines without UI:
  `FloatFormatNumber` of the pre-defined formats and of a format array,
  `FloatGenerateFormatStr`); `library.ui.boot.format` (the controller
  in a dialog of the uiboot application with a format array in a VM
  file: the list of 31 formats and the samples of Fixed, Currency With
  Commas chosen and applied, a format of the user made, its dialog's
  samples, edited and deleted after the question, the date and time
  formats).

## 13bi. The cell library (`Library/Cell`)

- **Where:** one C file per asm file (`cellMain.c`, `cellCell.c`,
  `cellRow.c`, `cellRange.c`, `cellUtils.c`, `cellInsertDelete.c`,
  `cellSort.c`, `cellFlags.c`, `cellC.c`, `cellEC.c`), the shared
  routines in `cellInt.h`, the constants of `cellConstants.def` and
  `cell.def` in `cellConstants.h`, `cellMacros.h`; `cell32.gp`. The
  asm's far routine and C stub are one C routine with the stub's
  interface (`CInclude/cell.h`), exported under both names in the
  numbers of `cell.gp`; `CELLLOCKGETREF` (only a C stub) is
  `CellLockGetRef` on `DBLockGetRef`.
- **Data compatibility.** Everything of the library is in the
  spreadsheet's VM file in the DOS16 layout: a row block is an LMem VM
  block (user ID `0x0506`) of 32 row chunks, an empty row a chunk
  without data; a row is a `ColumnArrayHeader` and 5-byte
  `ColumnArrayElement`s (column, DB group, DB item) read and written as
  bytes, unaligned; the cells are ungrouped DB items. The kernel
  converts the LMem layout (§13b); 16-bit kernels mark row blocks
  `VMBF_LMEM` when they write them. `CellFunctionParameters` (with
  `CFP_rowBlocks`) is the client's map data as in DOS16.
- **Interfaces (`cell.h` under `GEOS_PORT32`):** `RIP_cfp`,
  `RSP_cfp` and `RSP_lockedEntry` are pointers. `RangeEnumParams` has
  `REP_cellData`: the callback that makes the cell it was called for
  (`REF_CELL_ALLOCATED`) stores it there, locked (the asm returned it
  in `es:di`). `RangeSort(cfp, rsp)` is new in C: `RSP_callback(cell1,
  cell2, RangeSortCellExistsFlags, rsp)` gets NULL for a cell that does
  not exist and returns < 0, 0 or > 0 in ascending order; `RSP_locals`
  is the caller's. `RANGE_ENUM_CALLBACK_RETURN_VALUE` makes the halt
  byte of `TRUE` (-1) without shifting a negative value.
  `RowGetFlags`/`RowSetFlags` return the row's existence (`TRUE`, -1)
  in the high word, as the C stubs did.
- **Sort:** the asm sorted with the kernel's `ArrayQuickSort`, whose
  callback gets no pointer of the caller; here a merge sort in two
  blocks of the heap, cells that compare equal in the order of their
  rows (columns). The asm's tie-break for columns compared the active
  row with the second column (a typo), so equal cells came out in an
  order that depended on the sort: changed. The data is reordered
  with the asm's cycle following (`ReorderRange`): the cell entries of
  a row swapped between two columns, the ranges of two rows exchanged
  in place (whole rows with their flags).
- **Kept:** a row block goes with its last cell, also from inside a
  `RangeEnum` callback (the enumeration checks that the block is still
  there before it unlocks it); a row without cells is freed;
  `RangeInsert` moves complete rows in a row block by moving the
  chunk's handle entry. Changed: `ECCheckRow`'s check of the order of
  the cells in a row never ran (it compared with a register it did not
  set); `CellECCheckRowOrder` checks it. `CellGetExtent` used to
  replace the caller's callback in the passed parameters; it has its
  own.
- **Tests:** `library.cell`: cells made, resized and freed in several
  row blocks (the last row and column among them), `RangeExists`,
  `CellGetExtent`, `RangeEnum` (data cells, all cells, no lock, abort,
  cells freed and made by the callback, row flags, matching flags),
  `RangeInsert` (columns, complete rows across row blocks and inside
  one, partial rows), `RangeSort` (rows ascending and descending,
  equal cells, rows without key, columns, the flags of whole rows),
  the file written, closed and read again.

## 13bj. The parse library (`Library/Parse`)

- **Where:** one C file per asm file (`parseMain.c`, `parseVariables.c`,
  `parseScanner.c`, `parseParse.c`, `parseWrite.c`, `parseFormat.c`,
  `parseEval.c`, `parseStack.c`, `parseOperators.c`, `parseDepend.c`,
  `parseFunctionUtils.c`, `parseFunctSingleArgs.c`,
  `parseFunctListArgs.c`, `parseFunctFixedArgs.c`,
  `parseFunctStrBoolArgs.c`, `parseDateTime.c`, `parseError.c`,
  `parseC.c`, `parseEC.c`), the shared routines and the constants in
  `parseInt.h`; `parse32.gp`. The asm's routines with registers and
  its C stubs (`PARSERPARSESTRING`, ...) are one C routine, exported
  under both names in the numbers of `parse.gp`; the `OLD` foreach
  entries are the same routines. The `ErrorMessages` and
  `FunctionArgs` resources of `parseStrings.ui` are tables of strings
  (`parseError.c`, `parseFunctionUtils.c`).
- **Data compatibility.** The token stream, the evaluator's argument
  and operator stacks and the results buffer are the DOS16 bytes
  (unaligned words, 10-byte `FloatNum`s, a 5-byte
  `OperatorStackElement`), so token buffers in documents read as
  before. The dependency block (`EP_depHandle`: a `DB_size` word, then
  type bytes with the data of the argument type) and the dependency
  lists of the cells are DOS16 too: a cell's data starts with the DB
  item (item, group) of its first list item, each list item with the
  next one's, then 3-byte `Dependency` entries (row, column) in order;
  a list item is split when it holds 1000 entries. The C header's
  `DEPENDENCY_BLOCK_MAX_SIZE` counts padded structures; the library
  uses the DOS16 sizes.
- **Interfaces (`parse.h` under `GEOS_PORT32`):** the C structures
  (`CParserStruct`, `CEvalStruct`, `CFormatStruct`,
  `CDependencyStruct`) are what every entry takes; `CP_callback`
  points to a context on the entry's stack, and the routines that call
  back fill the `C_CallbackStruct` themselves (the C stubs did it from
  registers). `EvalParameters` holds the stacks (`EP_opStack` growing
  up, `EP_argStack` growing down), `EP_nestedAddresses`/
  `EP_nestedDefs` as pointers and `EP_error`; the evaluation routines
  for callbacks (`ParserEvalPushArgument`, ...) take it, return TRUE on
  error and leave the code in `EP_error`. A callback that changes the
  stack hands back `newArgStack`, or moves `EP_argStack` with the push
  routines. `ParserAddDependencies`, `ParserRemoveDependencies` and
  `ParserAddSingleDependency` take the C structure and return 0 or the
  error; `ParserForeachPrecedent`'s callback gets the type and data of
  an entry and returns 0 or the error that stops;
  `ParserForeachToken`/`ParserForeachReference` call a C routine with
  the token type and data. `FunctionID`s have explicit values (they
  count in twos as in `parse.def`).
- **Floats:** the math library's C routines return nothing where the
  asm returned the carry; the carry was "the top of the float stack is
  a NaN" (`ParseFloatError`: infinities give
  `PSEE_FLOAT_POS/NEG_INFINITY`, other NaNs `PSEE_FLOAT_GEN_ERR`). The
  C header's `FLOAT_*` error values are not the asm's; the library uses
  the `PSEE_FLOAT_*` codes.
- **Kept:** `&` converts the top number first (`1&2` is "21");
  an operator's result keeps the type of its first argument; HOUR
  checks against `MINUTE_MAX`; TRIM drops the last blank only if the
  last character read was one; after a failed `CT_DEREF_CELL` in a
  range the type and error are the bytes of the row; the variance's
  error is that of its sum of squares; IRR bisects 40 times to within
  1/10^5. Date numbers count 1900 as no leap year (`DATE(89,1,7)` is
  32514, not the asm's comment's 32515). `ParserErrorMessage` takes the
  chunk by the error code as the asm did, so after `PSEE_GEN_ERR` the
  texts are those of the next chunks (`PSEE_NA` gives "Positive
  infinity").
- **Changed:** HLOOKUP, VLOOKUP, INDEX and REPEAT propagated some
  errors with their locals' frame as the parameters, and the special
  functions (FILENAME, PAGE, PAGES) with the function's number as the
  count of arguments: here the right parameters and counts. The float
  errors (250...) were past the error texts; they get theirs. The
  `ParserEvalExpression` stub copied `bufSize` bytes from the top of
  the stack, past the end of the scratch buffer; here up to its end.
  `RemoveSingleDependency` left the list locked when the entry was
  gone; an error of an operator's dependencies was lost. A name in the
  dependency block has its token and zeros (the asm copied 8 bytes of
  the token stream).
- **Tests:** `library.parse`: formulas parsed, formatted back and
  evaluated (operators and precedence, comparisons of numbers and
  strings, functions of every kind, cell references and ranges through
  `CT_DEREF_CELL` and `RangeEnum` on cell.geo, intersections, errors as
  results), parse errors and their texts, the function list for the
  UI, the dependencies of a formula (`EF_MAKE_DEPENDENCIES`,
  `ParserForeachPrecedent`) added to and removed from the cells' lists
  (`CT_CREATE_CELL`, `CT_EMPTY_CELL`), a list of 1100 entries over two
  DB items, `ParserForeachToken`/`Reference`.

## 13bk. The spreadsheet meta library (`Library/SSMeta`)

- **Where:** one `.goc` file per asm file (`.goc` for the clipboard's
  types): `ssmetaManager.goc` (the entry), `ssmetaInitAndExitCode.goc`
  (the struc and header block set up, the clipboard item made, held and
  given back), `ssmetaMain.goc` (the data arrays: entries added, found,
  walked; the error checks), `ssmetaUtils.goc` (the header block and the
  current data array), `ssmetaDataRecord.goc` (the scrap as data
  records), `ssmetaC.goc` (what the C stubs did beyond calling the asm),
  `ssmetaInt.h`; `ssmeta32.gp` keeps the entry numbers of `ssmeta.gp`,
  the asm's far routine and C stub are one C routine, exported under
  both names ("as").
- **Data compatibility.** A scrap is DOS16 data in a VM file: the header
  block (`SSMetaHeaderBlock`, 60 bytes: the VM chain tree, five links to
  the huge arrays at 6 + 4n, the five `SSMetaDataArrayRecord`s at
  26 + 6n, the size at 56) and the 12-byte `SSMetaEntry` of each element
  are packed under `GEOS_PORT32` (`SSMETA_PACKED`, `ssmeta.h`). The cell
  data of the entries is the spreadsheet's: the data record routines
  read the `CellCommon`, `CellFormula`, `CellAttrs` (`CA_format` at 25)
  and `FieldInfoBlock` fields by their DOS16 byte offsets
  (`ssmetaInt.h`); a user's format entry is a `FormatParams` (13bh).
- **`SSMetaStruc` is no document data:** under `GEOS_PORT32` its far
  pointers are pointers, its handles 32 bits, `SSMDAS_sourceID` an optr;
  it has `SSMDAS_numEntries`, which the asm had and the C header lacked.
- **Interfaces (`ssmeta.h` under `GEOS_PORT32`):** the stubs' (NULL or
  a Boolean for the asm's carry), with Port32's handles;
  `SSMetaInitForRetrieval` takes a `VMBlockHandle`;
  `SSMetaDataArrayGetNthEntry` takes N (the stub did not pass it on);
  `SSMetaFormatCellText(ssm, entry, entrySize, MemHandle *, word *)`
  takes the entry (the stub passed none, "won't fix");
  `SSMetaFieldNameUnlock`/`SSMetaDataRecordFieldUnlock` take a
  `MemHandle`. `SSMetaSeeIfScrapPresent` returns TRUE when there is NO
  scrap, as the stub did (GeoDex/CDex relies on it);
  `SSMetaDataArrayLocateOrAddEntry` TRUE if the entry was there.
- **Kept quirks:** the comparisons of tokens, rows and columns are
  signed; LocateOrAddEntry searches with the token passed but adds with
  `SSMDAS_token`; a number that formats to nothing (a NaN) leaves its
  cell entry locked.
- **Not kept:** the stub of `SSMetaDoneWithPaste` called
  `SSMetaInitForCutCopy`, that of `SSMetaDataRecordFieldUnlock` did not
  free the block: the asm's routines are used. A search that found
  nothing left `SSMED_ptr` set to the block it had unlocked (a later
  `SSMetaDataArrayUnlock` unlocked it again): it is cleared.
  `SSMetaInitForPaste` remembers the item's header also when it has no
  scrap, so that `SSMetaDoneWithPaste` gives it back (the asm kept it
  held). The data array record's count is dirtied with its block; a new
  entry's `SSME_newToken` is 0 (the asm left it as the block had it).
- **Tests:** `library.ssmeta` (the header block's bytes; entries in row
  order, token order by the binary search over several huge array
  blocks, at the end, from a passed position; found and not found; the
  data records with field names from the first row and from DAS_FIELD,
  text, constant and formula cells formatted as math.geo formats them;
  the file reopened; the clipboard: no scrap, cut and paste, a header
  not registered).

## 13bl. The spline library (`Library/Spline`)

- **Where:** one `.goc` file per asm file: `Spline/spline*.goc`
  (VisSplineClass; `splineManager.goc` has the `@classdecl`, the
  `@extern method` lines of all the others and the `Strings` resource of
  `splineVariables.def`), `Blend/blend.goc` (`Blend`, exported also as
  `BLEND`), `UI/ui*.goc` (the five controllers; `uiManager.goc` has
  their `@classdecl`s). `splineKeyboard.asm` and `splineSelect.asm` hold
  no code; `splineMove.asm` was never assembled (its routines live in
  `splineDragSelect`/`splineEndSelect`) and has no C file. The
  controllers' objects, the marker monikers and their strings come from
  `UI/uiMain.ui` through `uic -g` (`splineObjs`, with `-DGPC -DGPC_ONLY`
  as `local.mk` and `MARKER_STD_SIZE=12` for the marker pictures; the
  prolog `splineUIClasses.goh`). `spline32.gp` keeps the entry numbers
  of `spline.gp`.
- **The register model in C.** The asm worked with es:bp = the instance,
  ds = the locked points block, *ds:si = the points array and the
  scratch chunk in di. In C a `SplineCtx` (`splineInt.goh`) holds the
  spline's optr and its points block; `SplineMethodCommon` locks the
  block and makes the refcounted scratch chunk, `SplineEndmCommon` ends
  that. Instance and points are dereferenced again after anything that
  may move a block. The asm's near routines across files are the
  contract of `splineProto.goh`; the call tables (operations, mouse
  actions, modes, undo) are arrays of function pointers with one
  signature per table (`splineData.goc`), the two operation tables of
  the asm merged into one indexed by `SplineOperateType / 2`. The
  operation parameters (`SD_paramCX/DX`) are dwords: on Port32 a GState
  or a block handle goes through them.
- **Data compatibility.** The points block is document data and stays
  in the DOS16 layout: `SplinePointStruct` (7 bytes: `WBFixed` x, y,
  the info byte), the undo element (9 bytes), the line attributes chunk
  (`SplineLineAttr`, 13 bytes; `graphics.h`'s `LineAttr` has a pad byte
  on Port32), `AreaAttr` (6 bytes). The transfer format
  (`MSG_SPLINE_CREATE_TRANSFER_FORMAT`, `SplineVMChainHeader`) writes a
  54-byte DOS16 image of the object (class and handles 0, no variable
  data) and paste reads the state, marker shape and bounds at their
  DOS16 offsets, so clipboard and scrapbook data stay DOS16 data.
  `VSI_lmemBlock` is relocated by the class (`@reloc`), the reloc
  handler clears the GState after a read as the asm.
- **`splineC.goh` changes for Port32:** `GStateHandle` for the asm's
  `GState` (bp) parameters and `VSI_gstate`; `LineStyle` (was
  `LineStype`); `MSG_SPLINE_CREATE_TRANSFER_FORMAT` and
  `..._REPLACE_WITH_TRANSFER_FORMAT` take `VMFileHandle`/`VMBlockHandle`;
  `MSG_SPLINE_GET_ALL_LENGTHS` takes an optr (block:chunk, cx:dx);
  `MSG_SPLINE_GENERATE_NOTIFY` takes a pointer (`ss:bp`), so the blocks
  it fills reach the caller as in the asm; `MSG_SPLINE_INVERT_HOLLOW_
  HANDLES` takes the GState (bp) as the asm; the parameter of
  `MSG_OPEN_CLOSE_CONTROL_CHANGE` is `msgToSend` (`message` is the
  method's own); `BP_vmFileHandle` is a `VMFileHandle`.
- **Rounding** as the asm macros: `rndwbf` and `rndwwbf` round exactly
  one half up only for a non-negative value (`SWBFRound`,
  `SWBFFromWWF`); the fixed point divisions of `splineMath` keep the
  asm's results on overflow; the square root keeps its rounding.
- **Not kept** (slips of the asm, fixed minimally):
  - `MSG_SPLINE_SPLIT` built the new spline's optr from the wrong
    registers; `MSG_SPLINE_DELETE_ANCHORS`/`_CONTROLS` leaked a GState
    reference; `SplineInsertUndoInPoints` wrote through a garbage
    pointer when the insert failed; `MSG_SPLINE_REPLACE_POINTS` used a
    pointer from before `LMemReAlloc`.
  - `SplineInitUndoAreaAttr` returns `AUAF_NOTIFY_BEFORE_FREEING` as the
    freeing handler expects (the asm preserved cx).
  - The undo chain messages to the process are calls (as TextUndo).
  - Registers the asm left unset are 0 or the documented value:
    `MSG_VIS_RECALC_SIZE` gets `RSA_CHOOSE_OWN_SIZE`, the
    `SplineReturnType` methods return `SRT_OK`, draw flags of some
    operations are 0 (`SOT_DRAW_AS_DRAWN` draws the real points).
  - `MSG_META_START_MOVE_COPY` read the mode before es:bp pointed at the
    instance; table indices past the end of the mouse tables return in
    the non-EC build.
  - `SplineCopy` passed a VM block handle as the points block;
    `MSG_SPLINE_INITIALIZE` with a given block allocated its chunks in
    the object block; the edit-control notification block had the size
    of another structure; splines without attribute chunks read through
    chunk 0.
  - Reading a GString (`MSG_SPLINE_READ_GSTRING`) took the point count
    from the first offset (one point off per element); the square root
    lost a carry above 0x1BD00000 (divide by zero).
  - `CheckChunkHandle` of the controllers accepted the handle one past
    the handle table.
  - `MSG_SPLINE_REVERSE_POINTS` toggled prev/next of the controls in
    the array it had just freed: the new array's controls are toggled.
  - Blend placed each step by the bottom of the bounds (the asm takes
    the top from `MSG_VIS_GET_BOUNDS`) and freed its two temporary VM
    blocks with `MemFree` (`VMFree` now).
- **Port32 differences:** `MSG_SPLINE_COPY` copies the object chunk
  itself (as `visClass.goc`), the kernel has no
  `MSG_PROCESS_COPY_CHUNK_IN`. The kernel's `MSG_PROCESS_FINAL_BLOCK_
  FREE` now frees a block of a VM file with `VMFree`, as the asm.
- **Kept quirks** (among others, in the files' comments): undoing an
  attribute change only invalidates; the arc tangent search may read one
  entry past its table (the asm's following code bytes stand in); signed
  16-bit compares of point numbers; P3 added unsigned to the Bezier
  coefficient; the smoothness controller's ini key is "polyline".

ctest `library.spline` (`Port32/Tests/Geode/splineobj.goc`, 230
checks): attributes; points and bounds; drawing into a bitmap (lines,
fill, Bezier, markers); polygon, star, open/close, reverse, delete,
controls, smoothness; the transfer format (header, DOS16 points,
paste, protocol); copy, split, join, lengths; the mouse in beginner
create and edit modes with undo and redo; Blend; the spline saved to
its VM file and read back.

## 13bm. The bitmap library (`Library/Bitmap`)

- **Where:** one `.goc` file per asm file beside it: `bitmap.goc`
  (VisBitmapClass and the exported `DrawBitmapToGState`), `bitmap*.goc`
  (transfer, undo, ants, gstates, keyboard, UI notifications),
  `backupProcess.goc`, `fatbits.goc`, the tools (`tool.goc`,
  `dragTool.goc` … `fatbitsTool.goc`), `pointerImages.goc` and the two
  controllers (`uiToolControl.goc`, `uiFormatControl.goc`).
  `bitmapMain.goc` has the `@classdecl` of all 18 classes and the
  `@extern method` lines of the others. `textTool.asm` and
  `visTextForBitmaps.asm` are all `if 0`, `bitmapC.asm` only stubs: no
  C files. The controllers' objects come from the `.ui` files through
  `uic -g` (`bitmapObjs`). `bitmap32.gp` keeps the entry numbers of
  `bitmap.gp`.
- **The contract:** `bitmapInt.goh` (types, the locks) and
  `bitmapProto.goh` (routines across files, with numbered interface
  notes). State the asm kept in registers across an edit (the VisBitmap,
  the VM file, the gstring of a transfer) is held per object under a
  thread lock, not in thread-local storage: geodes have no TLS. 32-bit
  handles that the asm passed in one `VBEBP_*` word are split into two.
  Mouse events sent to a tool get a local `MouseReturnParams`; handlers
  write `retVal` only when it is non-NULL (ABI: sent mouse events carry
  NULL).
- **The backup thread:** `BitmapBackupProcessClass` is made with
  `MSG_PROCESS_CREATE_EVENT_THREAD`; the backup bitmap stays one edit
  behind and the thread detaches when the bitmap loses the target.
- **`bitmapC.goh` changes** (also seen by the 16-bit build, where they
  fix the C header): `MSG_VIS_BITMAP_DRAW_BACKUP_BITMAP_TO_GSTATE` and
  `MSG_TOOL_CLEANUP_AFTER_EXPOSE` added (the C message numbers were one
  off against the asm), `VBTCF_ELLIPSE` 0x08 and `DRAW_ELLIPSE` 0x04,
  `MSG_VBFC_ESTIMATE_BITMAP_SIZE` is a `GEN_ITEM_GROUP_STATUS_MSG`,
  typed handles and `ClassStruct *` class pointers; Port32 only:
  `VBEK_memBlock` a `MemHandle` and the callback types. `geoworks.h`
  gains `GWNT_BITMAP_CURRENT_FORMAT_CHANGE` (geoworks.def's name; the C
  misspelling stays), `graphics.h` `IF_IGNORE_MASK`.
- **Kernel and drivers it needed:** `GrSetUpdateGState` (new, Port32 C;
  the ants are drawn through the window's update gstate);
  `GrDrawHugeBitmap`/`GrFillHugeBitmap` (and the at-CP forms) record
  into gstrings as the asm `HugeBitmapToString` (an empty header
  element, then a slice per block); writing a path back to a gstring
  skips the transform and pen move `GrBeginPath` stored;
  `GrGetPathBoundsDWord` after the asm (played into a window-less gstate
  with line width 0, untransformed by `GS_TMatrix`); `ObjSetFlags`
  dirties the VM block (`ObjHandleDirtyFlags`); `DR_VID_GETPIXEL`
  returns the raw pixel in ah as the asm, so `GrGetPoint` has the
  palette index in the top byte; vidmem's mono `MM_SET`/`MM_CLEAR`.
- **Not kept** (asm slips, fixed minimally; the files' comments have
  the full list): undo with no last edit left the chain open; stale
  bytes in undo flags; a garbage transfer item registered on a failed
  start-move-copy; leaked gstrings, gstates and lock counts in the
  transfer paths and the format controller; `VA_REALIZED` cleared in
  `VI_geoAttrs` instead of `VI_attrs`; the remapping translated by
  (-top, -left); the line tool's 45 degree constrain never went
  negative (`jns` after a `test` of the sign mask); flood fill from a
  point outside the bitmap; garbage return values and draw flags.
- **Kept quirks:** `BitmapDrawGStringToMask` ignores x and y;
  `WRITE_CHANGES` clears the last edit even when undone; the flood fill
  stops above its stack danger level instead of growing; the pencil's
  inval rect is not normalised; the arrow-key shortcuts do nothing.

ctest `library.bitmap` (`Port32/Tests/Geode/bitmapobj.goc`, 190
checks): every format; drawing; the tools by the mouse (line, rect,
ellipse, pencil, eraser, flood fill, drag) with pixels checked; undo and
redo; selection, ants, copy, paste, delete, select all; format,
resolution, resize, contort; the backup thread; fatbits; tool and format
notifications; the bitmap made dormant, saved and read back. Not
covered: the controllers' UI and fatbits in a real window.

## 13bn. The impex library (`Library/Impex`) and the ASCII translation library

- **Where:** one `.goc` per asm file in `Main/`, `UI/` and `Map/`; the
  managers (`mainManager.goc`: ImpexThreadProcessClass, `uiManager.goc`:
  the controllers, format list and mask field, `mapManager.goc`:
  ImpexMapControlClass) have the `@classdecl`s and the `@extern method`
  lines. The `*Red` files (`ALLOW_FLOPPY_BASED_LIBS`), `mainC.asm` and
  `uiC.asm` have no C files (the C entry points are the routines
  themselves). Three `uic -g` runs: `impexObjs` (`UI/uiMain.ui`),
  `impexMapObjs` (`Map/mapCtrl.ui`), `impexErrObjs`
  (`Main/mainStrings.ui`). `impex32.gp` keeps the entry numbers and
  needs `ansic`.
- **Translation libraries on Port32** (`xlatLib.h`, Port32 section):
  the routines are C functions reached with `ProcGetLibraryEntry` by
  their `TR_*` entry numbers; the library exports its
  `TranslationLibraryHeader` as the variable `TransLibraryHeader`,
  which impex finds with the new kernel routine `GeodeFindExport`.
  `FormatEnum` finds the libraries as the asm did: `FileEnum` of the
  GEOS executables whose token (from the module, section 7) is one of
  a data class asked for; each is then loaded for its header and
  format strings. A library that cannot be loaded shows
  `IE_COULD_NOT_OPEN_XLIB`, a missing header `IE_ERROR_READING_XLIB`.
- **The impex thread** is made with plain `MSG_PROCESS_CREATE_EVENT_
  THREAD` through `@callsuper` on the application's process (the
  `_WITH_OWNER` form would make the kernel take the geode handle for an
  object block). `callerID` is 16 bits: the thread's detach takes its
  ImpexThreadInfo from its thread list entry, and the ack carries the
  ImpexThreadState in the low byte. Only the thread's own controller
  detaches it: an application with both an import and an export
  control got one ack for two detaches and hung at exit (asm).
- **Header changes:** `ieCommon.h`: `ITP_internal` a struct (thread,
  info block); `impex.goh`: Port32 handle types, the metafile routines
  take `void *`, three missing messages, `MSG_IMC_REQUEST_SOURCE/DEST/
  MAP_MONIKER` take `(optr list, word id)` as the list sends;
  `xlatLib.h`: `TE_NOTHING_TO_EXPORT` and the Port32 section; `file.h`:
  `ERROR_INVALID_NAME`.
- **Fixed below impex:** goc wrote message numbers from 0x8000 up as
  negative values in 32-bit output (every child offset came back 0; the
  16-bit output is unchanged); `ECCheckClass` was exported but missing;
  `ThreadDestroy` checks the handle of an app thread that is already
  gone; the EPS library's protocol is 4.0.
- **Not kept:** leaked FormatInfo locks and info blocks, a missing
  `FilePopDir`, a library left loaded after a failed load, writes to the
  info block after unlocking it, the 65536-times loop with no formats,
  the default mask copied past its chunk, garbage register arguments.
- **Kept quirks:** a format's number counts only formats that passed
  the capability test; temp file digits wrap at '9'; the output file is
  deleted only with `ITS_ERROR` and `ITS_ACTION` set.
- **The ASCII library** (`Library/Trans/Text/Ascii`, with
  `Library/Trans/TransCommon`'s `transLibEntry.c` and `transUI.c`):
  imports DOS text (code page mapping, tabs, page breaks) into a text
  transfer item and exports one to CR LF text. Not ported: the
  translation library semaphore and the options UI; no double-byte
  formats.

ctest `library.impex` (`Port32/Tests/Geode/impexobj.goc` and
`test_impex.c`, 197 checks): temp files, the metafile routines with
ascii; the format lists of an import and an export control built
off-screen; import of a DOS file through the import control; exports
checked byte for byte, overwrite asked and refused; errors answered
non-interactively (not ASCII, file gone, bad name, no libraries, hidden
errors); detach with an export pending (thread, blocks, waste folder,
geodes unloaded); the map control in export mode.

## 13bo. The graphic object library (`Library/GrObj`)

- **Where:** one `.goc` per asm file beside it in `Attr/`, `Body/`,
  `GrObj/`, `GrObjVis/`, `Guardian/`, `Head/`, `Main/`, `Pointer/`,
  `Shape/` and `UI/` (38 controllers). Each module has a manager
  (`attrManager.goc`, `bodyManager.goc`, `grobjManager.goc`,
  `grobjvisManager.goc`, `guardianManager.goc`, `headManager.goc`,
  `pointerManager.goc`, `shapeManager.goc`, `uiManager.goc`) with the
  `@classdecl`s and the `@extern method` lines of its classes, generated
  by class (the GrObjClass handlers of `Attr/attr.goc` and
  `attrStyle.goc` are declared in `grobjManager.goc`). No C files:
  `bodyC.asm`, `grobjC.asm` (the public C routines are the routines
  themselves), the class records, the empty `bodyCutCopyPaste.asm`, and
  what the 16-bit build does not assemble (`oldgroup`, `bodyTest`,
  `uiArrowheadControl`, `uiEditSpecialControl`). The controllers'
  objects come from the `.ui` files through `uic -g` (`grobjObjs`, prolog
  `grobjUIClasses.goh`). `grobj32.gp` keeps `grobj.gp`'s entry order
  (the `publish` lines as `export X as Y`); impex stays a noload library,
  found with `GeodeFind` and `ProcGetLibraryEntry` as the asm.
- **The contract:** `grobjInt.goh` (constants, the fixed point helpers,
  `GrObjApplySpriteAttrs`, the packed DOS16 transfer records) and
  `grobjProto.goh` (about 350 routines across files, 29 interface
  notes). The `GrObjMessageTo*` routines take the asm's `MessageFlags`;
  methods other files called directly are plain C routines; the stack
  borrowing routines are gone.
- **Data compatibility, per structure:** objects use the Port32 layout
  (relocated by the object system; the draw-order links `GOI_drawLink`,
  `GOI_reverseLink`, `GBI_drawComp`, `GBI_reverseComp`, `GI_drawHead`
  carry `@reloc`, and so do the outputs in `ATTR_GO_ACTION_NOTIFICATION`
  and `ATTR_GB_ACTION_NOTIFICATION`, which esp relocated from their
  type; the object gets `OCF_VARDATA_RELOC` when the output is set);
  the attribute element arrays have the kernel's element
  header and then the GrObj fields in DOS16 order; the transfer format
  (`GrObjTransferBlockHeader`, object transforms, defining data, the
  arc's `ArcBasicInit` with its word close type) is DOS16 packed; class
  pointers in transfer data are `EntryPointRelocation`s
  (`ObjRelocateEntryPoint`, 10 bytes DOS16); undo and memory-only data
  use the Port32 layout. The attribute arrays' elements are packed to
  DOS16 (section 14.2), so those of 16-bit documents are read as they
  are.
- **Undo with optrs:** an optr (64 bits) does not fit the flags of an
  undo action. `GrObjGlobalAddPtrUndoAction` adds a `UADT_PTR` action
  whose data is the undo message's own parameters (the UI keeps them in
  a DB item of the undo file); `GrObjGlobalUndoCallWithData` plays it
  back for GrObjClass and the body. The undo app type packs the undo
  message in the high and the free message in the low word, as DOS16.
- **Mouse:** the `MSG_GO_LARGE_*` messages take `MouseReturnParams *`
  as `MSG_META_LARGE_*`, so the floater's pointer image comes back
  through the body; the `MSG_GO_PTR_*`/`START_*`/`END_*` messages return
  flags only, as the asm returned only ax.
- **Header changes** (`grobj.goh`; 16-bit fixes where the C header
  disagreed with `grobj.def`, no 16-bit structure changed size):
  `GrObjActionNotificationType` (PASTED/DELETED swapped, 11 values
  missing), `GrObjTempStateAndOptFlags` field order, `GOVGCM_*`,
  `VWTAS_INACTIVE`, `BGBPAS_INACTIVE`, `GOADC_DEFAULT_FEATURES`, the wrap
  mask renamed `GOAF_WRAP` (the old name hid the enum),
  `MSG_GORC_ROTATE` takes dx.cx, `MSG_GB_CUSTOM_DUPLICATE_SELECTED_GROBJS`
  takes ss:bp, missing types and constants added
  (`InsertOrDeleteSpaceParams`, `GrObjBodyNotifyInstructionFlags`,
  `SplineGuardianMode`, `AREA_ATTR_*_SIZE`, …). Port32 forms: typed
  handles, `Message` fields, messages that return handles, pointers or
  carries (`MSG_GOAM_GET_*_ARRAY`, `MSG_GB_FIND_GROBJ`,
  `MSG_GO_COMBINE_*_NOTIFICATION_DATA` = carry,
  `MSG_GROBJ_ACTION_NOTIFICATION`, `MSG_GO_GET_POTENTIAL_GROBJECT_SIZE`),
  `MSG_GH_CALL_FLOATER` with a reply buffer,
  `MSG_GB_SEND_TO_SELECTED_GROBJS_SHARE_DATA` with message, parameters
  and size, `MSG_GOVG_CREATE_WARD_WITH_TRANSFER` with the transfer
  parameters. `vTextC.goh` gains `VisTextSubstAttrTokenParams` and the
  Port32 `MSG_VIS_TEXT_REGION_FROM_POINT`; `visC.goh` declares
  `VisEmptyClass`; `gTrigC.goh` `ATTR_GEN_TRIGGER_ACTION_CLASS`.
- **Below GrObj:** the kernel gained `ObjRelocateEntryPoint`,
  `ObjUnRelocateEntryPoint`, `CObjCallClassP` (the asm's
  `ObjCallClassNoLock`), `ECCheckLMemObject`, `ECLMemValidateHandle`,
  `ECCheckObject`, `ECCheckLMemOD`; the text library region from point
  and save/load of DB items with styles; uic text monikers given as data,
  class pointers from `word segment`/`word offset` pairs. A Vis content
  in the large document model drew nothing (the mask test of
  `visContentCommon.goc` was inverted).
- **Not kept** (asm slips; the files' comments have the full list):
  stale or garbage registers as parameters and results, leaked locks and
  blocks, a never-stopping selection callback, the nudge units' x/y swap,
  the non-interactive relative resize reading its deltas through an
  unset register, `MSG_GO_PTR_MOVE_ABS`
  writing the center into the chunk handle, a negative text height
  growth not sign-extended, `MSG_GB_DETACH_GOAM` sending to the cleared
  handle.
- **Kept quirks:** among others, the handle hit test's signed low word
  compare, a custom duplicate count of 0 runs 65536 times, a filled
  object blocks those below it in the priority list, the 16-bit
  arithmetic of the bitmap and text overlap tests.

ctest `library.grobj` (`Port32/Tests/Geode/grobjobj.goc`, 276 checks):
setup of attribute manager, body and head in a VM file; the shapes
drawn into a bitmap; attributes and shared elements; move, resize,
rotate, skew, flip, scale, nudge, align; selection, hit detection and
the priority list; creating and moving with the mouse through the
body; groups; undo and redo; copy, paste and duplicate; spline, bitmap
and text guardians; the document closed and reopened; styles;
controller notifications. Not covered: align to grid (needs a ruler),
impex export/import, custom duplicate, paste inside, quick transfer,
the transfer bytes, named styles, mouse rotate/resize.

## 13bp. The chart library (`Library/Chart`)

All modules are C; `chart.geo` builds without warnings on amd64 and
i686, and its imports all bind to the kernel, ui, math, text, grobj and
spline (no libc: `strcpy` became `LocalStringSize` + `memcpy`).

- **Where:** one `.goc` per asm file beside it in `Axis/`, `CBody/`,
  `CComp/`, `CGrObj/`, `CGroup/`, `CObject/`, `Legend/`, `PArea/`,
  `Series/`, `SGroup/`, `Title/`, `UI/` and `Utils/` (110 files). Each
  module with classes has a manager (`<module>Manager.goc`) with the
  `@classdecl`s and the generated `@extern method` lines of its classes
  (the `MSG_CHART_OBJECT_REALIZE` handlers of the SeriesGroup and the
  Legend classes are in `Series/`, as in the asm). No C files: `Main/`,
  `axisSpider`, `seriesSpider` (`SPIDER_CHART` is PIZZA only),
  `axisMisc`, `axisTicks`, `utilsTextObject`, `titleMessages` (not
  assembled) and the empty files. The chart template (`ChartUI`), the
  strings and the controllers' objects come from `UI/uiManager.ui`
  through `uic -g` (`chartObjs`, prolog `chartUIClasses.goh`, which
  includes `chartInt.goh` for the template's chart classes).
  `chart32.gp` keeps `chart.gp`'s entry order; `publish
  MSGCHARTBODYCREATECHART` is `export MsgChartBodyCreateChart as ...`.
- **The contract:** `chartInt.goh` (the classes, constants, records,
  memory structures, the `ChartData` access helpers) and
  `chartProto.goh` (the routines across files, interface notes). The
  internal messages take the registers of the asm handlers as
  parameters (including ones the `.def` files did not document: the
  gstate of `MSG_AXIS_DRAW_GRID_LINES`, the drawing state of
  `MSG_CHART_OBJECT_REALIZE`). Routines that sent a message to one
  object (`UtilCallChartGroup`, ...) became OD routines and `@call`;
  routines to many objects take a `ChartMessage` (GrObj's
  `GrObjMessageDesc`) or a callback.
- **Data compatibility, per structure:** chart objects and the
  ChartBody use the Port32 layout (relocated by the object system; the
  optr arrays of `ChartObjectMultipleClass` and the SeriesGroup's drop
  lines are relocated by their `_reloc` handlers). The chart data block
  made by the spreadsheet (`ChartData`) keeps the DOS16 bytes
  (unaligned words and 10-byte FloatNums at byte offsets; read and
  written only through helpers). Float numbers are FloatNum on the math
  library's FP stack, as in the asm.
- **Public header:** `CInclude/chart.goh` has Port32 forms of the body
  messages (`MSG_CHART_BODY_CREATE_CHART(retValue *, params *)`,
  `UPDATE_CHART` and the parameter structures with `VMBlockHandle`,
  `ATTACH(optr, Message)`, the internal body messages), the
  controllers' messages with their gadgets' prototypes, `@reloc
  CBI_comp`, `CBI_notificationOD` as an optr with `@noreloc`, and a
  working `CHART_UPDATE_ALL_UI`. The 16-bit goc output is unchanged.
- **Kernel below:** `GrPolarToCartesian` (Port32 C, §13k), for the
  pie series.
- **For the spreadsheet:** the document's GrObjBody is the ChartBody;
  the document needs an undo context (the body's suspend starts an
  undo chain). It builds the `ChartData` block in DOS16 bytes,
  `VMAttach`es it and sends `MsgChartBodyCreateChart` (the chart is a
  VM object block, `CCRP_chart`); `UPDATE_CHART(chart, data)` frees the
  old data block. The chart group's build always returns `CRT_OK`, as
  in the asm, so the spreadsheet checks the range itself
  (`GetRangeToChart`). `MSG_CHART_BODY_ATTACH(optr, Message)` names the
  deletion message, sent (not called) with the chart's
  `VMBlockHandle`; the output is cleared when the file is read again,
  so attach after every open and detach before closing.

ctest `library.chart` (`Port32/Tests/Geode/chartobj.goc`, 513 checks):
a ChartBody in a VM file with charts made from DOS16 chart data as the
spreadsheet makes them: the column chart's object tree, grobjs, data
attributes, values on the FP stack, axis ranges, units and label counts
worked out from `axisValue.asm`, column bounds and the drawn pixels
(series colors, frame, axes, labels); every type and some variations
(bar, line, area with drop lines, scatter with two value axes, pie with
its wedges' colors through `GrPolarToCartesian` and its percentages,
high-low, stacked and full stacked columns, one color with values),
each drawn and deleted; `UPDATE_CHART` with a negative value (the axis
crossing at zero); the legend, titles, title text, grid lines and tick
attributes set through the group's messages and through
`MSG_META_SEND_CLASSED_EVENT` as the controllers do; the type, group
flags and axis notifications on the application GCN lists; selecting a
column (its series and legend picture) and a legend picture; copy and
paste (ChartRect and ChartSplineGuardian arrive as RectClass and
SplineGuardianClass); the file closed and opened again (same grobjs,
same pixels, updated again); deleting a chart and the application's
notification. Not covered: the controllers' own UI (no generic tree),
moving and resizing grobjs with the mouse (the chart's reaction to
`GOANT_MOVED`/`RESIZED`), undo, spider charts (not built).

## 13bq. The spreadsheet library (`Library/Spreadsheet`)

Integrated: all groups are C (one `.goc` per asm file), the geode
`ssheet` builds without warnings on amd64 and i686, its exports match
`ssheet.gp`, and `library.ssheet` (below) passes on both.

- **Where:** one `.goc` per asm file beside it in `Spreadsheet/` (53
  files), `Ruler/` (5) and `UI/` (18). The managers have the
  `@classdecl`s: `Spreadsheet/spreadsheetManager.goc` (SpreadsheetClass,
  the library entry, the `CutPasteStrings` chunks the asm defined in
  CutCopy, Fill and Paste), `Ruler/rulerManager.goc`
  (SpreadsheetRulerClass) and `UI/uiManager.goc` (the 18 controllers,
  `EBCEditBarClass`, `SSDNTextClass`). No C files:
  `spreadsheetCutCopyDataChain.asm` (not included),
  `spreadsheetFormatDisplay.asm`, `spreadsheetFormatInit.asm`,
  `spreadsheetFormatMethods.asm` (all `if 0`; the format messages there
  are not messages of the class). The controllers' objects,
  `ControlStrings`, `StringsUI` and the tool monikers come from
  `UI/uiManager.ui` through `uic -g` (`ssheetObjs`, prolog
  `ssheetUIClasses.goh`, `-DGPC -DGPC_ART -DGPC_ONLY` as `local.mk`);
  the pictures are `Art/` (now built by the library's CMakeLists, no
  longer in `Library/CMakeLists.txt`'s list). `ssheet32.gp` keeps
  `ssheet.gp`'s entry order; the C stubs (`SPREADSHEETINITFILE`, the
  `SPREADSHEETPARSE*`, `SPREADSHEETNAME*` ... names) are `export ... as`
  of the C routines of `ssheet.goh`.
- **The contract:** `ssheetInt.goh` (constants, records, memory
  structures, the DOS16 document structures, the fatal errors, the
  globals, the `@extern chunk`s, the two text classes) and
  `ssheetProto.goh` (the routines across files, interface notes).
  Routines that had the instance in ds:si take `optr oself` and take
  the instance with `SpreadsheetInstOf` (`ObjDeref2`: the class is a
  master under VisComp) again after anything that may move the object
  block; the public routines with a `SpreadsheetInstance *` get the
  optr once (`MemPtrToHandle`). ss:bp frames (`CellLocals`, `PCT_vars`,
  `CutCopyStackFrame`, `PasteStackFrame`, `SpreadsheetChartLocals`) are
  pointers to Port32 structures; `CellLocals` starts with its
  `RangeEnumParams`, so a RangeEnum callback finds it at
  `RECP_params`. `PCT_vars` holds the parse library's C structures
  (13bj) and the C callbacks; `ParserCallback` is the one parse
  callback. Near/far pairs are one routine; handlers called as
  routines (`SpreadsheetGetExtent`, ...) are routines.
- **Data compatibility, per structure:** the cells (DB items:
  `CellCommon` ... `CellEmpty`, the `ReturnValue` union), the map block
  (`SpreadsheetMapBlock`, `SMB_bounds` at an odd word) and the name block
  (`NameHeader`, `NameStruct`) keep the DOS16 bytes (`SSHEET_PACKED`;
  `CellFormula` is 25 bytes with `CF_current` at 13); the formula
  tokens and dependency lists are parse's (13bj), the row blocks the
  cell library's (13bi), the format array math's (13bh), chart cells
  keep the chart's VM block and the chart data block is chart's
  `ChartData` (13bp). The style array is a kernel element array of
  `CellAttrs`, 40 bytes as in DOS16 (packed, section 14.2), in the
  document and on the clipboard alike. The row/column arrays are LMem VM blocks
  converted with the kernel's (chunks at `sizeof(LMemBlockHeader)` and
  `+ 2`). Memory only, Port32 layout: the instance data, the locals,
  the recalculation's cell lists, the notification blocks, the
  translation tables of paste.
- **Public headers:** `CInclude/ssheet.goh` has Port32 forms under
  `@ifdef GEOS_PORT32` (the 16-bit goc output is unchanged): the types
  the messages use before the class, the packed document structures,
  `VMFileHandle`/`VMBlockHandle`/`MemHandle`/`GStateHandle` in messages
  and instance data (`@noreloc SSI_chartBody`), prototypes for the
  messages marked "NEEDS PROTOTYPE" (from the asm handlers:
  `EVAL_EXPRESSION`, `GET_RANGE_BOUNDS`, `NOTES_ENUM` with a C callback,
  `HANDLE_SPECIAL_FUNCTION`, `FUNCTION_TO_TOKEN`/`_TO_CELL`,
  `FORMAT_FUNCTION`, `EVAL_FUNCTION` with pointer stacks, the name-list
  messages of the controllers, `REPLACE_TEXT_SELECTION`, the paste and
  export from a data file, the row/column at a position with a result
  structure), `CHART_RANGE(type, variation)` and
  `DELETE_CHART(VMBlockHandle)` as the chart body sends it, the missing
  `.def` values (`SF_NONZERO_DOC_ORIGIN`, `SDF_SHOW_FORMULAS`,
  `COLUMN_WIDTH_BEST_FIT`, the `MAX_CELL_*` sizes,
  `FUNCTION_ID_SPREADSHEET_CELL` = 0x8002 as the 16-bit build) and the
  asm-only routines it exports (`SpreadsheetCheckShortcut`, the style
  routines, `SpreadsheetClearRange`). `Objects/SSheet/sCtrlC.goh`: the
  controllers' messages with their gadgets' prototypes, the
  notification structures with flexible text arrays,
  `SSDNC_dataBlk` a MemHandle.
- **Tools:** uic continues a data line after a trailing comma also
  with a name (`word FALSE,` / `MSG_X`: the header triggers), and `-N`
  takes `<object>:<vardata>` for one object (the backspace trigger's
  six bytes of action data, added by `uiEditBar.goc`). The other uic
  outputs are unchanged.
- **Kernel and libraries below:** nothing missing found for the
  contract (cell, parse, math, ruler, chart, text, color, ssmeta are
  C). `MemPtrToHandle` is linear in the handles: the public routines
  use it once per call.

- **Final header decisions** (`CInclude/ssheet.goh`, CRLF, the 16-bit
  goc output unchanged): `MSG_SPREADSHEET_ENTER_DATA(textBlk, textLen)`
  returns a Boolean (TRUE: not entered, the asm's carry);
  `MSG_SPREADSHEET_FILL_SERIES` takes its parameters `= ss:bp`, so a
  queued or recorded message carries a copy; `CRF_PROTECTION` (0x01) is
  defined for Port32 also without `_PROTECT_CELL` (the library builds
  with it); `MAX_CELL_REF_SIZE` / `MAX_RANGE_REF_SIZE` each have their
  own `#ifndef`; the notes enum callback's result is ignored (the asm
  always goes on). goc: `@vardataAlias` no longer leaves the
  declaration's `;` in the `#define` (gcc output only; the Watcom
  output of 119 SDK_C files is byte-identical), so `uiEditBar.goc`
  uses `ATTR_GEN_TRIGGER_ACTION_THREE_WORDS` directly.
- **Behaviour of the asm worth knowing** (kept, the test checks it):
  - a name's relative references are relative to the name's cell
    (`NAME_ROW`, its token): "A1" in a name is useless from any cell;
    names need absolute references (`$A$1`);
  - the edit bar formats `+`, `-` and `&` with spaces (`=A1 + A2`), the
    other operators without (`=Total*2`);
  - error results are `CellError`s: `SUM` over text gives `CE_TYPE`
    (DerefCell's `PSEE_WRONG_TYPE`), 1/0 `CE_FLOAT_POS_INF`; the cells
    of a loop (also a cell on itself) `CE_CIRC_DEPEND`, a cell that
    refers to a loop `CE_CIRCULAR_REF`;
  - range dependencies live in the cells: a row inserted inside a
    range used by a formula gets an empty cell (`CT_EMPTY`) for it;
  - filling by month keeps the first cell's day (Jan 31, Feb 28,
    Mar 31); a series from a text that parses as a date makes text
    cells in that date format; case-sensitive sorting puts upper case
    first;
  - a chart update sends `MSG_META_SUSPEND`, the update and a
    *queued* `MSG_META_UNSUSPEND` to the body: until the queue runs
    the body is suspended, and a chart made in the same call has no
    grobjs yet;
  - the notifications are GCN status: an identical status is not sent
    again (the notes notification of an active cell without a note);
  - search (GPC): the wrap question is a `UserStandardDialog` whenever
    the active cell is not the start of the range; "not found" goes to
    the application (`MSG_GEN_APPLICATION_DO_STANDARD_DIALOG`); the
    reply object is asked `MSG_SRC_GET_NOTE_SEARCH_STATE`.
- **Port bugs the test found** (fixed): a note's DB item was allocated
  with `DBAlloc(file, DB_UNGROUPED, size)`, which keeps only the item
  (the asm's `DBAlloc` returns group and item): `DBAllocUngrouped`.
- **What GeoCalc (or any application) must do:** a VM document with
  `VMA_OBJECT_RELOC | VMA_SYNC_UPDATE | VMA_NO_DISCARD_IF_IN_USE`
  (GrObjBody's EC check) and an undo context on its process (chart
  creation and deletion start undo chains, as a GenDocument has);
  `SpreadsheetInitFile`, then per open the spreadsheet block
  duplicated, `READ_CACHED_DATA(file, map)`, `ATTACH_UI` with a
  `SpreadsheetSetupData` block naming the chart body, `VIS_OPEN`;
  closing: `WRITE_CACHED_DATA`, `VIS_REMOVE`, the body's
  `GB_DETACH_UI` and `VIS_REMOVE_NON_DISCARDABLE`, save, then
  `MSG_META_BLOCK_FREE` queued to the spreadsheet; the subclass handles
  `MSG_SPREADSHEET_ERROR`, `MSG_SPREADSHEET_DISPLAY_NOTE` and the
  application-function messages (the library has no handlers); the
  geode imports every library whose classes are in the document (also
  `text`, the attribute manager's text objects) and exports its own
  classes stored there (a body subclass), or the save fails
  (`CANNOT_UNRELOCATE`). Undo: the asm has none in the spreadsheet.
- **The test:** `Port32/Tests/Geode/ssheetobj.gp/.goc` with
  `Port32/Tests/Library/test_ssheet.c` (`library.ssheet`): 19 steps,
  535 checks: the file and attach, data entry and the edit bar,
  recalculation and dependencies, circular references, manual
  recalculation, formats, styles, borders, column widths and row
  heights, names, inserting and deleting rows and columns, clearing,
  protection, notes, the clipboard (copy, paste, a multiple paste, cut),
  fill and series (numbers, geometric, dates), sort, search, drawing
  with pixel checks (grid, borders, note marks, shown formulas),
  printing (pages, scale to fit, titles, centring), header and footer,
  charts (made, updated, deleted, made again), saved, closed and read
  again. The spreadsheet is a child of a test VisComp on a bitmap
  (`TParentClass`), no window system; the dialogs (search wrap, paste
  conflicts, quick paste, transfer size) are not reached.

## 13br. Applications; GeoCalc (`Appl/GeoCalc`)

GeoCalc is the first application in C: every asm file of the 16-bit
build has its `.goc` (documents, UI classes, process, names, split
views, charts, printing); `geocalc` builds and links without warnings
on amd64 (make) and i686 (ninja), and the ctest `app.geocalc` runs it
(below).

- **How an application is built.** `Appl/CMakeLists.txt` (after
  `Library` in the top-level `CMakeLists.txt`) has one
  `add_subdirectory` per application. An application is a geode like a
  library (13bq's pattern): `geos_uic(<app>Objs <main>.ui PROLOG
  <app>UIClasses.goh ...)` writes its whole UI (application, primary,
  menus, tool bars, the document/display/content templates, the
  strings and monikers) as goc, and `geos_geode(<app> GP <app>32.gp
  ...)` builds it with `type appl, process`, `class` (the process
  class), `appobj`, `stack`, `heapspace` and the libraries as the
  16-bit `.gp` (gpgeode reads them all). The moniker resources are
  `lmem read-only shared` (the asm declared them `ui-object`); the
  `.gp` lists every resource of the uic output (GeoCalc also has the
  `AppTC`/`AppTM`/`AppTCGA` moniker resources `geocalc.gp` did not
  name). The classes are exported in the 16-bit order (the state
  file and the documents name them).
- **How an application is started.** From the run tree (13bs): the
  program `geos` boots the tree's `geos.ini`, whose `[ui]
  execOnStartup` names `geocalc.geo` in `WORLD`. The ctest harnesses
  register embedded geode images (`GeodeRegisterImage`) instead and name
  them in `[ui] execOnStartup` or launch them with `UserLoadApplication`
  (the `library.ui.app` harness: `uahost`/`uiapp`). Its ui-object
  resources run on its UI thread (7.1), the documents, the spreadsheet
  and the grobj body on the process thread.
- **The GeoCalc contract.** `geocalcInt.goh` (build flags, fatal
  errors, constants, the tool bar and feature bits, the document
  structures, the nine classes with their messages and instance data),
  `geocalcProto.goh` (the routines across files: `GetDocSpreadsheet`,
  `GetSpreadsheetFile`/`Map`, `GetGrObjBodyOD`, `GetGrObjOAMOD`, the
  body's create/init/add/remove, `IsPtrTool`, `SetTargetLayer` with
  `SetTargetLayerOpt`, `UpdateDocumentState`, `DocumentMessage`,
  `CallErrorDialog`, `GrabParserError`, the EC check with its no-op
  macro, interface notes), `geocalcUIClasses.goh` (the uic prolog),
  `geocalc32.gp`, and the managers `Document/documentManager.goc`
  (GeoCalcDocumentClass, GeoCalcGrObjHeadClass), `Main/mainManager.goc`
  (GeoCalcProcessClass, `neverSaved`: the asm's process instance adds
  nothing) and `UI/uiManager.goc` (the other seven). Build as
  `local.mk`: no GPC, no `_SUPER_IMPEX` (no GeoCalcDocCtrlClass), no
  Jedi/Nike. Routines that had the document in ds:si take `optr doc`
  first; the asm's `VisCallFirstChild` on the document is a call to
  its spreadsheet (`GetDocSpreadsheet`); `GrSetAreaMask` is
  `GrSetAreaMaskSys`. No C files for `documentCtrl.asm` (all
  `_SUPER_IMPEX`), `documentChart.asm`, `uiTarget.asm`,
  `uiNotifyGroup.asm` (no code), `uiGeoCalcChartBody.asm` and
  `impex.asm` (`if 0`), `mainDocument.asm`, `mainHeader.asm`,
  `uiList.asm`, `uiFormat.asm` (not included).
- **What GeoCalc does with the spreadsheet** (13bq): its document file
  gets `VMA_OBJECT_RELOC | VMA_SYNC_UPDATE | VMA_NOTIFY_DIRTY` (the
  asm's) and `VMA_NO_DISCARD_IF_IN_USE` (GrObjBody's EC check); its
  process has an undo context (it ignores undo actions until
  `OPEN_APPLICATION` is through); the geode imports `text` (the
  attribute manager's text objects in the document) and exports its
  classes (GeoCalcGrObjHeadClass and the rest). A new file:
  `SpreadsheetInitFile`, the grobj body (`GrObjBodyUI` duplicated,
  attached to the file, `VMPreserveBlocksHandle`) in the map item.
  Each open: the spreadsheet block (`ContentUI`) duplicated,
  `READ_CACHED_DATA`, `ATTACH_UI` with a `SpreadsheetSetupData` block
  naming the body, `VIS_OPEN`, the body added as the document's last
  VM child. Each close: `WRITE_CACHED_DATA`, `VIS_REMOVE`, the body's
  `GB_DETACH_UI` and `VIS_REMOVE_NON_DISCARDABLE`, save, then
  `MSG_META_BLOCK_FREE` queued to the spreadsheet block.
  GeoCalcSpreadsheetClass handles `MSG_SPREADSHEET_ERROR`,
  `MSG_SPREADSHEET_DISPLAY_NOTE` and the application-function messages.
- **Data compatibility.** The document is the spreadsheet's (13bq) plus
  GeoCalc's map item `CalcMapBlock` (`GEOCALC_PACKED`): two VM block
  handles, the page setup (`CalcPageSetupData`), 16 reserved bytes,
  the flags and the split views' `SplitViewInfo`, 38 bytes as DOS16;
  documents before protocol 6.0 have the short map item
  (`CALC_MAP_BLOCK_OLD_SIZE`). Memory only, Port32 layout: the instance
  data, `GeoCalcDocumentUpdateData`, the print parameters.
- **UI from uic.** The corner trigger's action data (a whole-sheet
  `SpreadsheetRangeParams` for `MSG_SPREADSHEET_SET_SELECTION`) has no
  name of `ATTR_GEN_TRIGGER_ACTION_DATA` in C: it is left out of the
  uic output (`OMIT_VARDATA CornerTrigger:...`) and `uiDisplay.goc`
  adds it. The dialogs' `ATTR_GEN_VISIBILITY_DATA` (`word 0, mask
  GCGV_IMPORT`: the asm's cx:dx) is an optr in Port32 (`genC.goh`,
  as `copenButtonClass.goc` reads it): the GeoCalcGroupsVisible bit is
  its handle half. `mask GOAACFeatures` / `mask
  GrObjObscureAttrControlFeatures` (all features) are defined by the
  prolog as the asm records' masks, as Spreadsheet's `FunctionType`.
- **Tools and headers changed for it** (the other 23 uic outputs are
  byte-identical; the 16-bit goc output of the headers is unchanged
  but for blank lines; the ui, spool and uic ctests pass): uic writes
  a structure component's default as goc's (an object setting one is
  an error), joins a list of structures over several lines and writes
  each as its initializer, starts a new structure at `Type <...>`
  after a trailing comma, writes vardata that is only structures as an
  array (`HINT_GEN_CONTROL_SCALABLE_UI_DATA [n] = {...}`),
  `ATTR_GEN_VISIBILITY_DATA` as `ConstructOptr`, `lptr offset X` as the
  chunk X, a byte component with several values as an array, and maps
  the components of VisText, VisRuler, RulerShowControl,
  GenDocumentControl, GrObjBody and PrintControl to their C instance
  variables (several components in one variable, statics without one).
  Port32 parts of `CInclude` (CRLF kept): `genC.goh`
  (`ATTR_GEN_VISIBILITY_DATA` optr), `grobj.goh`
  (`GOC_GOAM_BODY_LIST_CHUNK_ARRAY_HEADER(count)` for a template's body
  list, 8-byte optrs), `spool.goh` (`PCI_docSizeInfo`'s union braces),
  `Objects/Text/tCtrlC.goh` (`TCI_tabList = {{0}}`; also silences
  uiboot's TabControl warnings).
- **The test** (`Port32/Tests/Appl/test_geocalc.c`, DISPLAY; the
  driver `Port32/Tests/Geode/gctest.goc`, a process of its own that
  sends GeoCalc's objects what the user would): boot with Motif on the
  host video driver, `[ui] execOnStartup = geocalc` (GeoCalc's New/Open
  dialog, menus and tool bars checked), a new document, numbers, text
  and formulas typed into cells, recalculation after a change, a chart
  made of a range, save, close, reopen (cells, formula and chart
  objects checked again), the document's display and model, printing
  to a PostScript file through the print dialog (`[printer]` "PS
  File", the file's pages and the cells' text checked), quit. GeoCalc
  quitting ends the UI (no app left: the system shuts down by itself),
  then spool and motif are unloaded. `SYSTEM/spool.geo` and
  `PRIVDATA/STATE` must exist as files (the spooler is loaded by name;
  the state file needs its directory). `GEOCALC_SHOT` writes the
  screen; step 1 (the New/Open dialog) differs from the DOS16 build
  (`geosrun.sh`, the ensemble target with GeoCalc as
  `defaultLauncher`) only in the dither phase of disabled tools (the
  host driver aligns the draw mask to the screen as VGA8/VGA24, the
  DOS16 run's VGA16 to the bitmap) and the mouse pointer.
- **Fixed below the application for it:** `GrTestRectInMask` is
  `TRRT_IN` while drawing to a graphics string (cells were missing in
  the print); the EPS export extracts path elements into a buffer of
  their own (the asm's `TGS_pathchunk`; text was corrupted) and keeps
  the element length over `EmitStartObject`; `MakeExitAppMoniker`
  tests `LMemReAlloc` for TRUE on failure ("Exit GeoCalc"); dialogs
  and menued windows leave the custom spacing hints to their gadget
  area (`WinSpacing`); the C video drivers start with the full
  256-entry default palette (`vidPalette`, as `currentPalette`; 8-bit
  monikers were black) and draw every bitmap pixel through the area's
  draw mask (disabled tools are dimmed); `OLMenuWinClass` converts a
  popup list's size hint at its button plus the down mark (the font
  list's width); the text library's uic and C have local.mk's
  `GPC_TEXT_STYLE GPC_SPELL GPC_ART GPC_DOS_LONG_NAME` (the GPC tool
  monikers, the long font list, the spell selection at the top, the
  file name filter) and a large text object takes column breaks.
  Earlier in the integration: `VMOpen` sets the file's exec thread
  (the opening thread runs its object blocks); GenControl and the
  view, ruler, text ruler and help controllers handle
  `MSG_META_ATTACH` under its object alias (the document control
  reads the launch block); `CombinationMoniker` (window list) and the
  field's fill bitmap test read the gstring elements packed (the C
  structures have a pad byte after the opcode); the display grabs the
  model at its document; a view sends to its vertical ring with
  itself as originator; a small text
  object's gstate already moved to its region is not moved again.
- **Open:** the DOS16 reference shows GeoCalc only as
  `defaultLauncher` (its `execOnStartup` fails in the ensemble target),
  so screens after the New/Open dialog are compared by hand; the EC
  warning `SPREADSHEET_SCROLL_RETURNING_BAD_OFFSET` is given as the asm
  gives it.

## 13bs. The run tree (`Loader/CMakeLists.txt`, `Loader/geos.ini`)

GEOS runs outside ctest from a run tree: a GEOS top directory laid out
as the 16-bit filetree (`Tools/build/product/bbxensem/bbxensem.filetree`)
lays out the product, with the program `geos` (`Loader/main.c`, 13i) at
its top. It is made by the install step of the build:

    cmake --build build-amd64 -j2
    cmake --install build-amd64 --prefix ~/geos   # or --component runtree
    cd ~/geos && ./geos

- **What goes where.** `geos_geode(... TREE <dir>)` installs a geode
  into the tree (component `runtree`): the libraries, the specific UI,
  the spooler and the stream drivers into `SYSTEM`; the drivers into
  `SYSTEM/VIDEO` (`hostvid`, `vidmem`), `SYSTEM/MOUSE` (`hostmse`),
  `SYSTEM/KBD` (`kbd`, `kbde_gr`), `SYSTEM/POWER` (`hostpwr`),
  `SYSTEM/SOUND` (`hostsnd`), `SYSTEM/FONT` (`truetype`) and
  `SYSTEM/PRINTER` (every printer driver); the translation libraries
  into `SYSTEM/IMPEX`; the applications into `WORLD`. Test geodes have
  no `TREE`. `Loader/CMakeLists.txt` adds `geos` and `geos.ini` at the
  top, the bitmap fonts of the filetree in `USERDATA/FONT`, its TrueType
  fonts (with their licences) in `USERDATA/FONT/TTF`, the English and
  German dictionaries, hyphenation and thesauri in `USERDATA/DICTS`, and
  the empty `DOCUMENT`, `PRIVDATA/STATE`, `PRIVDATA/SPOOL`,
  `USERDATA/HELP` and `USERDATA/TEMPLATE`.
- **`Loader/geos.ini`** (CRLF) has the settings of the product's
  template for what the port has: the generic and specific UI by file
  name (`ui.geo`, `motif.geo`), `[screen 0]` on `hostvid.geo` at
  1024x768 (a window; full screen with `GEOS_DISPLAY=fullscreen`),
  `[mouse]` `hostmse.geo`, `[keyboard] driver = kbd.geo` (the C kernel
  loads no keyboard without the key, 7.3), `[sound] synthDriver =
  hostsnd.geo`, `[system] font` and `power`, the `[uiFeatures]` and
  `[motif options]` of the DOS16 reference and `[ui] execOnStartup =
  geocalc.geo`: GEOS comes up with GeoCalc and its New/Open dialog and
  ends when GeoCalc is quit. The geodes have no GEOS file header (13c):
  the ini names them by their host file names.
- **The test** `runtree.boot` (Linux, a screen of its own where the
  display is X11, else the null surface; after
  `runtree.install`, which installs into `RTTOP` of the tests'
  directory): `Port32/Tests/Appl/runtree.cmake` renames the tree's
  `geos.ini` to `tree.ini` and writes a `geos.ini` that chains it
  (`[paths] ini`), adds `rtcheck.geo` (`Port32/Tests/Geode/rtcheck.goc`,
  copied to `WORLD`) to `execOnStartup` as a merged list
  (`execOnStartup.list = merged`, 13h) and keeps the host's printers
  out. Then it runs `geos` in the tree (through the emulator of a cross
  build). rtcheck waits until GeoCalc has its UI thread, its application
  is focusable and the New/Open dialog is up, checks the default video,
  mouse and keyboard drivers, writes `DOCUMENT/rtcheck.txt` and shuts
  GEOS down (`SST_CLEAN`); `geos` must exit with 0 and the file must have
  every check at 1.
- **dos32.** The DJGPP build installs the same tree (`geos.exe`, the
  DXE geodes); its names are DOS names already. `runtree.boot` copies it
  to a DOS disk (`Port32/tools/dosrun.sh` with `DOSRUN_TREE`: the tree
  to `D:\TREE`, `geos.exe` run there, the tree copied back) and boots
  it in DOS in qemu, on the null surface (no VESA yet), with the same
  checks; rtcheck's file comes back as `RTCHECK.TXT`.
- **Not yet:** VESA output for the dos32 tree; a desktop (GeoManager) as the
  default launcher; help files and templates of the product.

## 13bt. GeoDraw (`Appl/GeoDraw`)

GeoDraw is the second application in C, after GeoCalc's pattern (13br):
every asm file of the 16-bit build has its `.goc` (`Document/` the
document, its body, display, print, utilities and the 1.X conversion;
`Main/` the process; `UI/` the application, the primary's classes, the
Design Assistant (template wizard) and the GIF reader).
`BackupdocumentDocument.asm` is an old copy the 16-bit build does not
assemble and has none. The ctest `app.geodraw` runs it (below).

- **Build.** `drawInt.goh` is the contract (constants, `DrawMapBlock`
  and the GIF headers packed to DOS16, the classes); `drawProto.goh`
  the routines shared between files. `geos_uic(drawObjs UI/uiManager.ui)`
  and `geos_uic(drawDocObjs Document/documentManager.ui)` with
  `BITMAP_EDITING` and the prolog `drawUIClasses.goh`, which gives what
  uic writes as asm: the masks of the records named by `mask <record>`
  (all features of a controller) and the asm's 19-argument
  `GSSetTextAttr` (the template wizard's header moniker), whose
  `OpSetTextAttr` bytes are DOS16's. `ExtAttrDialog` (a GenInteraction)
  carries the GenControl hint
  `HINT_GEN_CONTROL_DESTROY_CHILDREN_WHEN_NOT_INTERACTABLE`, which goc
  takes on no other class: `OMIT_VARDATA` drops it (nothing reads it
  there). `DTF_END_DATE_FORMATS` (localize.def) is defined in
  `drawInt.goh`. `draw32.gp` names `styles` and `ansic` besides the
  libraries of `draw.gp`: the C code calls
  `StyleSheetOpenFileForImport` and the mem/str routines directly, and
  `impex` for the import/export controls' classes.
- **Threads** as GeoCalc's: the primary, the menus, controllers and the
  template wizard run on the UI thread; the document group
  (`DrawDocumentGroupRes`, an object resource), the documents, their
  bodies, attribute managers and rulers on the process thread.
- **Kept as in the asm:** the window suspension of a document's views
  reaches only the first child and its sibling; the map block of a
  document is used without a check for 0; the GIF reader always reads a
  global color table and keeps the asm's bit order for monochrome
  images; the header moniker of the template wizard is patched at the
  asm's byte offsets of its gstring. The Redwood (`_VS150`) code and
  the `if 0` parts have no C.
- **Dirty documents.** A document's VM file is in `VMA_NOTIFY_DIRTY`
  mode (GenDocument's `GDGA_AUTOMATIC_DIRTY_NOTIFICATION`). The kernel
  now does what the asm's `NotifyDirty` did (`VMem/vmemHigh.c`): the
  first change after an update (`VMDirty`, `VMAlloc`, `VMAttach`, the
  map blocks, `VMModifyUserID`, `VMPreserveBlocksHandle`) queues
  `MSG_META_VM_FILE_DIRTY` for the process that owns the file (always
  queued; the asm called the owner directly when it was the caller);
  an update that leaves the file clean arms it again. A new file is
  armed as in the asm: its first `VMSetDirtyLimit` (no limit set yet)
  queues `MSG_META_VM_FILE_AUTO_SAVE`, whose update arms it. GenProcess
  sends both on to the document group as the asm did
  (`MSG_GEN_DOCUMENT_GROUP_MARK_DIRTY_BY_FILE`, `..._AUTO_SAVE_BY_FILE`,
  `..._SET_DIRTY_LIMIT_BY_FILE` for `MSG_META_VM_FILE_SET_INITIAL_DIRTY_LIMIT`,
  which the kernel does not send: it has no dirty limits yet). The
  spreadsheet's own `MSG_META_VM_FILE_DIRTY` (as its asm) now arrives
  too. Before, a drawing never marked its document dirty.
- **The test** `app.geodraw` (`Port32/Tests/Appl/test_geodraw.c`, its
  driver `Port32/Tests/Geode/gdtest.goc`): booted as `app.geocalc` with
  `execOnStartup = draw`; up (the primary, the New/Open dialog), "New"
  clicked, the File menu opened and closed, the rectangle tool chosen
  and a rectangle dragged in the main view through the input manager
  (one grobj in the body, the document dirty), saved as
  `DOCUMENT\GDTest`, closed, opened again (the grobj there), printed to
  a PostScript file (one page, the document's title), quit; the UI
  shuts down after it. `GEODRAW_SHOT` writes screenshots as
  `GEOCALC_SHOT` does. The screens match the DOS16 reference (the
  ensemble target's GeoDraw under `geosrun.sh`) but for the width: at
  640 pixels the text tool bar wraps to a second row.
- **1.X documents:** `documentConvert.goc` loads the convert library
  (13bx) by its file name to bring a 1.X document, which CvtTool has
  made a 2.0 VM file, to the 2.0 format (`ConvertDrawDocument`).
- **Not yet:** the templates of the Design Assistant
  (`USERDATA/TEMPLATE`) are not in the run tree.

## 13bu. The native PDF printer (`Library/Trans/Graphics/Vector/PDF`, `Driver/Printer/PDF`)

Upstream #1302: PDF 1.5 written directly from the gstrings of a print
job, through the spooler's stream, without PostScript or a host tool.
Two geodes, both `pdf.geo` as in the 16-bit build: the backend
`pdf.lib` in `SYSTEM` and the printer driver `pdf.drvr` (device "PDF
(Native)") in `SYSTEM/PRINTER`. `geos_geode` got `FILE` for that: the
driver's target is `pdfdrv`, its file `pdf.geo`.

- **The library** is the C of the 16-bit build. `pdfStream.c` stands
  for `pdfStream.asm`: the stream write (`DR_STREAM_WRITE`, a short
  write is an error), and what it read from the kernel's structures
  (`Internal/gstate.h`, `Internal/fontDr.h`): the dash pairs, the
  super/subscript displacement rounded as each font maker does, a
  window for a saved GState, the outline flag, a glyph's path
  (`DR_FONT_GEN_PATH` of the font's maker) and the TrueType face (the
  header chunk of the font info block).
- **Port32 changes** in the shared C: handles, the stream token and the
  strategy have types of their own (`PdfHandle`, `PdfToken`,
  `PdfStrategy` in `pdfWriter.h`; `word` and a far routine on DOS16,
  32-bit and `DriverStrategy *` here); `GrLoadGStringPtr` for
  `GST_PTR`; `GrGetAreaPattern`/`GrGetTextPattern` return the
  `GraphicPattern`, packed into the word the asm entry returned; the
  path transform callback is called directly (code does not move).
  `CInclude/pdf.h` declares the six exports for the driver.
- **The driver** is PrintCom's entry, info, no-styles and no-color code
  and the five files of the asm in C: a job is a document of pdf.lib
  (its context in `PS_expansionInfo`), only to a file
  (`PPT_FILE`); the escapes set the page transform, play the gstrings
  and answer `DR_PRINT_ESC_GET_OUTPUT_FORMAT` with `POF_PDF`, so the
  print dialog offers a `.PDF` file.
- **The test**: `app.geodraw` prints a second time with the PDF printer
  the default: one page, `%PDF-1.5`, its `startxref` at the `xref`
  table. `qpdf --check` finds no errors, and the page renders as the
  PostScript of the same document.

## 13bv. The shell library (`Library/Shell`)

`shell.lib` (Include/shell.def, `CInclude/shell.h`) in C, the
dependency of the file managers. One `.goc` per asm file (none for the
managers that only include, `Init/initMain.asm` without code and the C
stubs `bufferC.asm`, `dialogC.asm`); `Icon/iconManager.goc` declares
`IconListClass` and `IconDisplayClass` (`CInclude/Objects/shellC.goh`,
new) and lists their `@extern method`s. `shell32.gp`: the exports of
`shell.gp` in the same order, `ShellReportFileError` for the stub
`SHELLREPORTFILEERROR`. `mkmf.lst` in each module keeps the C out of the
DOS16 build.

- **`CInclude/shell.h`** gets a Port32 part with the C prototypes (the
  asm passed registers; the stubs of `bufferC`/`dialogC` were the only C
  entries). `ShellBuffer` keeps word offsets into the block
  (`SB_offset`, `SB_nextLine`, `SB_bufferEnd`). Two fixes for all
  builds: `ExtendedTokenFlags` and `ShellDefineTokenFlags` are Esp
  records, the first field the highest bit; the header had them from bit
  0 up.
- **The dirinfo file** (`@DIRINFO (GeoManager)`) stays a DOS16 VM file
  on every host: `DirInfoFileHeader` and `DirInfoFileEntry` (9 bytes)
  packed to their DOS16 sizes; `DIFH_posArray` always holds the chunk
  handle as the file has it, `SHELL_LMEM_DOS16_DELTA` lower than in
  memory (option (a) of 14.2); `ShellDirInfoPosArray` and
  `ShellDirInfoSetPosArray` convert. The open routines return a
  `ShellDirInfoResult` and fill a `ShellDirInfo` (file, locked map
  block, array optr) instead of the asm's registers. `ShellSetPosition`
  and `ShellGetPosition` stay a fatal error, as the asm ("doesn't
  work").
- **`FileQuickTransferHeader`** (`CInclude/fmtool.goh`): `FQTH_nextBlock`
  a `MemHandle`, `FQTH_diskHandle` a `DiskHandle` on Port32.
- **Changes against the asm**: `ShellBufferOpen` opens the file once (the
  asm opened it twice and kept the second handle);
  `MSG_ICON_LIST_SET_TOKEN_OF_FILE` sets the token (the asm had the call
  commented out); `ShellDefineTokens` calls the callback the flags ask
  for (the asm never did).
- **HostFS**: the desktop info and the password are read and written in
  part, as the DOS16 IFS driver did (`dosVirtual.asm`: no least size to
  get, at most the attribute's size to set, the rest kept); the first
  word of the desktop info is the object type of
  `ShellSet/GetObjectType`.
- **The test** `library.shell` (`Geode/shtest.goc`): the buffer over 60
  lines across refills, the paths, the path buffers, token, object type
  and header flags of a file, a dirinfo file made, filled, opened again
  and searched, then read here as bytes (protocol, the entries' chunk
  handle 4 lower, the window, five 9-byte entries), and tokens defined
  from a moniker list with the callback and their icons loaded.
  `ShellReportError` and the classes need an application thread: they
  come with GeoManager.

## 13bw. GeoManager (`Appl/FileMgrs2/GeoManager`)

The file manager in C, beside its asm: only the GeoManager build of
`CommonDesktop` (`GMGR`, the token `DESK`); the other file managers of
FileMgrs2 (NewDesk, GeoLauncher, ZManager ...) have no C. The C is
CommonDesktop's, one `.goc` beside each asm file of the modules of the
16-bit Makefile, the conditionals of the asm decided for GMGR;
`cutilFileOpRedwood.asm` and `cdeskdisplayTitledTrigger.asm` are not
part of GeoManager. `GeoManager/manager32.gp` and `CMakeLists.txt`
build it; `mkmf.lst` keeps the C out of the DOS16 build.

- **Headers.** `cdesktopInt.goh` has the constants and records of
  `cdesktopConstant.def` and the modules' `.def` files (Esp records
  with their masks computed), `cdesktopClasses.goh` the classes in the
  asm's instance order (uic -g writes by position),
  `cdesktopGlobal.goh` the dgroup variables (defined in each module's
  manager `.goc`), `cdesktopProto.goh` the routines called across
  files. The objects of a folder's duplicated templates are had by the
  chunk constants of goc (`FOLDER_OBJECT_OFFSET` = `FolderObject`).
- **The UI**: `geos_uic` over `CommonDesktop/CUI/cuiMain.ui` with
  `GMGR`, the monikers of `CommonGM`. Three things uic -g learned for
  it: the byte sizes of `CBitmap` and `RGBValue` in a gstring (labels
  after them), a `KeyboardShortcut` record as a word
  (`GOC_KeyboardShortcut`, `CInclude/input.h`), and `byte 'LAUN'` as
  the bytes of the characters (a token). `CInclude/chunkarr.h` gets
  `GOC_ChunkArrayHeader`, `CInclude/disk.h` `DiskCopyFlags`.
- **Registers to C.** A carry result is a `Boolean` (TRUE = carry set)
  or an error; `^lcx:dx` an `optr`. The register glue of the asm
  (`ObjMessageCall`, `ObjMessageFixup` ...) is `@call`/`@send`.
  `BroadcastToFolderWindows` and `SendToTreeAndBroadcast` take a
  recorded event (`@record null::...`) and the MessageFlags.
  `DesktopErrorReporter` takes a lookup routine in place of the asm's
  table address (`DesktopErrorTable`, `CopyDiskErrorTable` ...): the
  tables are switches, their strings being chunks of GeoManager's
  resources.
- **Changes against the asm**: `MarkWindowForUpdate` greys no file for
  a copy (the asm's name register held the redraw mark by then, so it
  greyed none); `CreateFolderWindowCommon` returns whether a window was
  made (the asm's carry was left by a later compare).
- **CMain stubs** (Port32: no X yet): DOS launchers (`cmainLauncher`,
  `cmainCreateLauncher`: no launcher app, no `GeodeFindResource` for
  Port32 geodes) report `ERROR_MASTER_LAUNCHER_MISSING`; the kernel's
  `DosExec` returns `ERROR_UNSUPPORTED_FUNCTION`, `DiskFormat`
  `FMT_ERR_DRIVE_CANNOT_BE_FORMATTED` and `DiskCopy`
  `ERR_SOURCE_DRIVE_DOESNT_SUPPORT_DISK_COPY` (HostFS drives are host
  directories, not disks), so the format and copy boxes end in their
  error box.
- **`CInclude/disk.h`**: `DiskCopyCallback` (`DCC_*`) and `DiskCopyError`
  as the kernel numbers them (the SDK's `CALLBACK_*` and errors from
  `0xd0` were wrong), `FMT_ERR_CANNOT_FORMAT_TRACK` added, `DiskCopy`
  takes the drives and the `DiskCopyFlags` as the asm does.
- **More changes against the asm**: `MSG_DESKTOP_UPDATE_FREE_SPACE` is
  queued plainly (the kernel has no `MF_CUSTOM`, so no duplicate check);
  `displayIsMaximized` means maximized everywhere (the asm tested it
  inverted in `CreateNewFolderWindow`); the folder of
  `FileOpFileList`'s `MSG_GET_CURRENT_FILE` is an optr (the FQT block,
  the entry's offset) the caller locks.
- **Shell objects**: `MSG_SHELL_OBJECT_{MOVE,COPY,DELETE,THROW_AWAY}`
  take the locked FQT header; their `_ENTRY` messages take the header
  and one entry and return 0 or the error the asm had in ax with the
  carry (`DELETE_ENTRY`: non-zero to stop); `CHECK_TRANSFER_ENTRY`
  gets the files left (the asm's cx) and returns TRUE to refuse.
- **Tools and the Tree**: the Tools menu finds its libraries by FileEnum
  in `SP_SYSTEM\FILEMGR` and builds the triggers with a local
  instantiate (`GenInstantiateIgnoreDirty` is not exported to Port32
  applications); `MSG_TM_REBUILD_IF_ON_DISK` does nothing.  A tool's
  moniker is an optr in the tool library's static table, resolved with
  `GeodeResolveOptrAt` (kernel, `geodesC.c`, now exported).  The tool
  libraries are C: FolderEd and OpenWith (goc as in the 16-bit build),
  Linktool and CvtTool (from asm: `linktool*.goc`, `cvttool*.goc`;
  CvtTool, "Upgrade 1.X Document", 13bx).  The drive
  tools build their gstring monikers byte by byte (the packed
  `GR_DRAW_BITMAP_OPTR` element).  The tree buffer's entries are named
  by offset (`TREE_ENTRY(tb, off)`); the drag regions are chunks of
  `DragIconResource`, passed as `CQTRI_region` (the block and the
  region's offset there, `DragIconRegionOptr`).  `CIFI_extra1` (the
  source's true disk) is a word: Port32 compares the low word of the
  32-bit disk handle.  Changes against the asm: `MSG_META_PTR` over no
  folder clears the feedback (the asm read past the buffer);
  `MSG_UPDATE_FREE_SPACE` compares the disk (the asm the free space's
  low word); a deleted parent of the old selection falls back to the
  root in `MSG_UPDATE_TREE`; the recover box's cancel frees its FQT
  block.
- **`ClipboardTestItemFormat`** is TRUE when the item has the format,
  as the SDK's C binding (section on the clipboard).
- **Meta-based classes**: ShellObject, DeskVis, Folder and Tree come
  from MetaClass and have no master part, so their instance data is
  reached with `ObjDerefMeta` (`ObjDeref(o, 0)`), not `ObjDerefGen`
  (the Tree and DeskVis code used the Gen master offset before).
  `MSG_META_GET_TARGET_EXCL` returns the target through its pointer
  argument; goc does not check the argument count, so two calls
  without it got a Boolean as the target (`MSG_WINDOWS_CLOSE_TARGET`,
  the disk rename box).
- **The Folder**: its buffer's records are named by
  offset (`FOLDER_RECORD(fb, off)`, NIL `0xffff`); the routines that
  walked the display or select list with a callback and the carry
  take a `FolderChildCallback` returning TRUE to stop. Helpers that
  send messages take the folder's optr and dereference it again after
  each call. Changes against the asm: `BuildDisplayList` drops the
  stray `cx` the asm ORed into `FR_state`, retries the token lookup
  after the application installed its token, and unlocks the buffer
  and hides the hourglass when the sort fails. `LocalIsSpace` is the
  kernel's routine in all of GeoManager, as is `LocalIsUpper`
  (`localize.h` makes them macros for `isspace` and `isupper`, which a
  geode cannot import).  More changes against the asm: the quick
  transfer's `CQTRI_strategy` is 0 (as the Tree's); `LaunchGeosFile`
  frees the launch block when out of memory; `OpenAssociatedDataFile`
  sizes its buffer for parameters and a full path; `FolderScanFiles`
  frees an empty FileEnum block; the recover box's cancel frees its
  file list; `CheckIfBatComExe` frees the ini block;
  `CreateFileListBufferReturnError` copes with a folder without a
  buffer; `ClipboardDoneWithItem` only after an item; the lasso's
  cleanup only with its GState; `FolderStartFileOperation` tests the
  real select list (the asm read the folder block through the file
  list's chunk); `FolderRescanFolderEntry` unlocks the buffer when a
  record is dropped. Printing loads `spool.geo` from `SP_SYSTEM`, calls
  `SpoolGetNumPrinters` by its entry (13) and records
  `MSG_PRINT_CONTROL_INITIATE_OUTPUT_UI` without a class, so GeoManager
  imports nothing from the spooler. Not ported: the NewDesk, BA and
  ZMGR paths.
- **Method tables**: goc builds a class's methods from the file with
  its `@classdecl`, so each `*Manager.goc` carries the `@extern method`
  lines of the methods the module's other files define (a group like
  `MSG_A, MSG_B` written as one line, as its definition: one function
  named after the first). Without them a class had no methods (the
  folder never opened). Desktop (a process) handles `MSG_META_ATTACH`
  as `MSG_META_ATTACH_PROCESS`, DeskApplication as
  `MSG_META_ATTACH_OBJECT`, to get their parameters.
- **Threads**: the UI objects run on the UI thread, the Folder and
  Tree on the process. `MSG_GEN_DISPLAY_CLOSE` of a DeskDisplay sends
  `MSG_FOLDER_CLOSE` / `MSG_TREE_CLOSE` (the asm's `ObjMessageFixup`,
  no call): calling deadlocked with the folder calling the application
  to leave its active list. The active and file change lists are
  joined with the typed `MSG_META_GCN_LIST_ADD/REMOVE` (the
  `GCNListParams` struct of the SDK is not the kernel's argument
  layout, so the Tree was never on the active list, missed
  `MSG_META_DETACH` and stayed on the file change list after exit;
  `uiEdit`, `uiExpress` and `helpUtils` of the UI had the same).
- **Drawing**: `GrGetMaskBounds` is TRUE when there is a mask in Port32
  (the asm's carry the other way round); `MSG_DV_DRAW` returned at
  once before. `BuildDiskAndPathNameFromVarData` builds
  `C:[volume] \path` as the asm (drive, volume, `FileConstructFullPath`
  of the disk). The folder icons (`nFDR`, `nDOS`, ...) come from the
  product's token database, which the run tree installs in PRIVDATA
  (`Tools/build/product/bbxensem/Images/TOKEN_DA.000`, as the 16-bit
  filetree); GeoManager defines only its own tokens.
- **Test**: `app.geomanager` (`Port32/Tests/Appl/test_geomanager.c`,
  driver `Geode/gmtest.goc`) starts GeoManager as the UI does, opens
  the DOCUMENT folder (Quick View), checks its window, state, select
  all (three files by name, `Sub` a folder) and the three view modes,
  creates a folder (File > Create Folder: the box, a name enabling
  Create through `ATTR_GEN_TEXT_SET_OBJECT_ENABLED_WHEN_TEXT_EXISTS`,
  the directory on the disk and, by the file change notification, a
  fourth item in the window), closes it; opens the tree window (Tree > Show Tree Window: the
  drive one level deep, DOCUMENT and WORLD at level 1), expands all
  (SUB appears) and closes it; then quits through the confirm box and checks GeoManager
  and the UI are gone. `GEOMANAGER_SHOT` / `GEOMANAGER_SHOT_AT` take
  screenshots of the steps. Its tree has the reference's settings: the
  fonts (University, GeoManager's font of the names, embedded beside
  Berkeley), the product's token database and the `[fileManager]`
  `filenameTokens` (the TXT icon), upper case names as DOS shows them.
  `Port32/tools/gmref-cmp.sh` puts step 3 beside the original 16-bit
  GeoManager (geosrun.sh in QEMU; the Document button clicked with
  `GEOSRUN_MONITOR` mouse moves): the folder's content is the same
  pixel for pixel but for the RGB565 rounding of the original's 64K
  colours; the drives, the volume and the desktop around are the host's.

## 13bx. 1.X documents: the convert library (`Library/Convert`) and CvtTool (`Library/FMTools/CvtTool`)

The 1.X Document Converter (`convert.geo`) is in C beside the asm
(`convert32.gp`, one C file per asm file). Its entries keep the order of
`convert.gp`; their prototypes and numbers (`CONVERT_ENTRY_*`) are in
`CInclude/Internal/convert.goh`, which GeoDraw's `documentConvert.goc`
and CvtTool now share. A Port32 geode is loaded by its host file name,
so `CONVERT_LIB_PATH` is `convert.geo` in SP_SYSTEM there.

- **HostFS**: a file whose 200-byte header has the 1.X signature
  (`'G'|0x80 'E' 'O'|0x80 'S'`, `GFTO_VM`) is a GEOS file of type
  `GFT_OLD_VM` (`file.h`; the SDK's `GFT_LINK` is the same value),
  as on DOS16: FEA_FILE_TYPE says so, FEA_NAME is the old header's
  long name (at 32), a rename writes it there, and the data begin at
  byte 0 (the converter reads the old header itself). Other attributes
  are not there (ATTR_NOT_FOUND). GeoManager's `cmainFileOps` and the
  kernel's `fileIO` take the name from `file.h`.
- **ConvertVMFile**: as the asm: the new file a temporary one in the
  same directory; its 2.0 attributes (token, creator, protocol,
  release, notes, flags, type) from the old header in one
  FEA_MULTIPLE; the 24-byte VMFileHeader; the blocks copied in 32K
  pieces with the header moved by 184 bytes (`CVM_POS_ADJUST`); the
  DB ids of 1.X (0x1111 ...) the ones of 2.0; `VMHO_mapExtra` the DB
  map block; the old file deleted (made writable first) and the new
  one given its name. The old `VMAO_PRESERVE_HANDLES` is 0x10 (the
  asm record has a pad bit first). Added: a sanity check of the old
  header's `lastHandle`. Memory from `MemAlloc`, not the C library
  (the library imports no ansic).
- **The rest** (`ConvertDrawDocument`, `ConvertGString`, the text,
  GeoWrite, Scrapbook and GeoDex conversions) is ported by the 1.X
  offsets of the asm structures (`OLD_*` in the sources). 1.X objects
  are DOS16 LMem chunks: a chunk handle is moved by
  `CONVERT_LMEM_DOS16_DELTA` and an unrelocated DOS16 handle
  (`ConvertOldRelocHandle`) becomes a VM block by its resource index.
  The asm's join sent with `MSG_GO_SET_LINE_END` is kept. The GString
  conversion is table driven like the asm (one routine per 1.X
  opcode, `convertGStringTables.goc`), with bounds checks the asm did
  not have; a damaged string gives `GSCS_DAMAGED_GSTRING`. Graphics in
  an old text transfer item are lost (as with
  `TextFinishWithClipboardObject` of the port). The text library
  exports `TextMapDefaultCharAttr` / `TextMapDefaultParaAttr` for it
  (the asm got them by glue).
- **CvtTool** ("Upgrade 1.X Document" in GeoManager's Utilities menu):
  the selected files, folders recursively (FileEnum of `GFT_OLD_VM`),
  converted one by one with a box that can stop it; an error box per
  file that fails. The menu order of the tools is the directory order
  of SYSTEM/FILEMGR, as on DOS.
- **Test**: `library.convert` (`Port32/Tests/Library/test_convert.c`)
  builds a 1.X VM file by hand (two blocks, a free one, a DB map; old
  attributes) and checks the type, the conversion of a read-only file,
  every attribute, the bytes of the new file, VMOpen, the block list
  and its deletion, and that a converted file is refused. Its step 4
  converts and opens every 1.X VM file of a real GeoWorks Ensemble 1.2
  DOCUMENT tree (`$GEOS12_DOCS`, by default
  `~/mars/.tmptest/geos12/inst/GEOWORKS/DOCUMENT`: 51 files, skipped
  when absent; these files are never in the repository).
  `app.geodraw` opens a converted 1.2 GeoDraw document
  (`CLIP_ART/OFFICE.000`) in GeoDraw, which converts its graphics.

## 13by. GeoWrite (`Appl/GeoWrite`)

The word processor (`write.geo`) in C beside the asm, as GeoDraw (13bt):
one .goc per asm file the module managers include with local.mk's
switches (`INDEX_NUMBERS`, `ENABLE_CALC_MARGINS_KEY`); none for
`mainAbbrev`, `uiPrint`, `uiFixed`, `uiRowColumn` and `uiSuperIC`, which
are built only under switches that are off (`_ABBREVIATED_PHRASE`,
`_DWP`, `PZ_PCGEOS`, `_BATCH_RTF`). `uiWriteDC` is all `_SUPER_IMPEX`:
its C file has only the class. No mailbox (no fax). `writeInt.goh` has
the .def files, `writeProto.goh` the routines shared between files
(their C conventions in its comments), `write32.gp` the parameters.

- **Documents** stay DOS16: the map block, the section, article, flow
  region and article region arrays and the GIF headers are packed to
  their DOS16 sizes (`WRITE_PACKED`, checked with `GEOS_DOS16_SIZE`).
  The map block and the element array templates of `documentData.asm`
  and `documentData.ui` are written in C in `documentData.goc` (uic -g
  cannot write the latter); their chunks keep the asm names, which the
  other files take with `@extern chunk`. Master page numbers are plain
  (the asm passed them doubled).
- **uic / goc**: uic got `-H` (a resource's header type, goc's
  `@header`: `MasterPageTempUI` has `MasterPageBlockHeader`, which the
  asm wrote by hand), the two halves of VisLargeText's draft region
  size, a dword optr written as a number, `UN_OPTR process` and
  `word offset X, 0` vardata (an optr in asm order). goc writes `{0}`
  for an instance array without a default (gcc only).
- **Changes against the asm** (comments at each): registers the asm
  left undefined are zero (the page size report's margins, the text
  height notify, a context found nowhere); an unchecked free, a 16-bit
  divide that would trap and loops over a missing element are guarded;
  messages with pointers are `@call`ed (`MSG_GB_SET_BOUNDS`, the
  section name, the 1.X text transfer, whose parameters the asm lost);
  Change Page Setup asks the title page question once (the asm asked
  first with leftover registers); `RecalculateSection` passes the
  section to `SetMPDisplayName` (the asm passed a VM block).
  Kept: the asm's "page == numPages" test in Delete Page, the
  footer's string in Edit Master Page's question, the recalc trigger
  not disabled with automatic recalculation, the 16-bit wrap frame
  centre.
- **Libraries**: VisText has its relocation handler (`VisTextReloc`:
  a read object loses its gstate, timer, focus/target and pending
  flags); `MSG_VIS_CLOSE` stops the cursor notification timer, ends a
  selection and aborts a quick transfer as the asm; the ruler's region
  offset adds the gstate translation for small text objects only;
  linked views follow a scroll and a new scale (13 CView). ssmeta (merge) and compress
  (help files) are loaded by host name and called by entry number, as
  convert (13bx).
- **Text wrap** (graphics with a wrap type): GeoWrite makes each
  article region's path from what the body draws (a window-less gstate:
  `GrGetPathRegion` now works in the gstate's own coordinates, as the
  asm, through a stand-in window; `GrGetMaskBoundsDWord` without a
  window is the bounds of the clip paths) and tells the text
  (`MSG_VIS_LARGE_TEXT_REGION_CHANGED`, now in C with
  `MSG_VIS_TEXT_INVALIDATE_RANGE`). The text library uses the path
  (`VLTRAE_region`, 13z): `LargeRegionLeftRight` scans its swaths for
  each line (y and height), `TA_GetParaAttrForLine` keeps the margins
  inside them, `T_EnsureCorrectParaAttr` fetches them for every line
  of such a region and the height callback again when a line grows;
  the true height and the page-mode top are the path rectangle's, a
  point is tested against the path, and the area below the last line
  is cleared a swath at a time.
- **Printing master pages**: a graphic on the first section's master
  page is printed on its page (`app.geowrite` step 25: a rectangle in
  the top margin, filled and framed in the PostScript; step 35 takes it
  away again).
- **Test**: `app.geowrite` (`Port32/Tests/Appl/test_geowrite.c`,
  driver `Geode/gwtest.goc`): GeoWrite up with the New/Open dialog, a
  new document, the File menu, text replaced and typed through the
  keyboard, the ruler following the view with its zero on the margin,
  saved, closed and opened again, 90 lines making a second page and
  region, a rectangle with "wrap around" over the top left that the
  text flows beside (more lines, fewer again once it is gone), zoomed
  to 150% and back with the ruler's view along, printed to PostScript
  through the print dialog (the text and a rectangle of the master
  page in the file), a converted GeoWorks 1.2 document
  (`RESUME#1.000` of `$GEOS12_DOCS`, skipped when absent) opened with
  its text, quit.
  `GEOWRITE_SHOT` / `GEOWRITE_SHOT_AT` take screenshots.
  `Port32/tools/gwref-cmp.sh` puts step 1 beside the original 16-bit
  GeoWrite (geosrun.sh in QEMU without KVM: with KVM the original stops
  with a general protection fault, which Loader32 prints as "cannot
  load strings file"): the tool column and the toolbars are the same pixel for pixel (a
  tool item, such as the 100% zoom or a text style, draws its picture
  top left at its insets, not centered, as the asm passes it its
  `OLItemExtraRecord` for `DrawMonikerFlags`), the dialog but for the
  focus (the original
  application has none when the screen is dumped). Not yet compared:
  a document; the original says "You cannot have more than 99
  untitled documents" (DC-01) on New in the geosrun.sh tree, although
  a 16-bit test application creates VM files of that name in DOCUMENT
  there with the document control's access flags.

## 13bz. The Scrapbook (`Appl/ScrapBk`)

The Scrapbook (`scrapbk.app`, installed in `WORLD/Desk Accessories` as
the filetree's `layoutWorldDeskAcc`) in C beside the asm: `scrapbk.goc`
for `scrapbk.asm`, built as local.mk without `GPC` and
`SLIDE_SHOW_FEATURE` (no `ScrapBookDocumentClass` and compression of
`NO_BACKUP`, no `_REMEMBER_LAST_SCRAP`, no slide show).
`scrapbkInt.goh` has its classes and structures, `scrapbk32.gp` the
parameters (ansic for the C library's routines).

- **Documents**: the map block is a `ScrapBookIndexHeader` and a word
  VM block per scrap, as DOS16; a scrap is a `ClipboardItemHeader` and
  its formats' chains as the clipboard keeps them in VM files (13ab).
  That header holds optrs and is the port's, so a scrapbook written by
  the port is the port's. A 1.X scrapbook is converted by the convert
  library (`ConvertOldScrapbookDocument`, 13bx).
- **uic**: `-C <chunk>` (`geos_uic(... CHUNKS ...)`) takes a data chunk
  from the prolog, which defines `GOC_CHUNK_TYPE_<chunk>` and
  `GOC_CHUNK_<chunk>`: ScrapText's element arrays (`ScrapCharAttrElements`,
  `ScrapParaAttrElements`, `ScrapStyles`) have label arithmetic across
  the macros of their headers and a `StyleElementHeader` whose C size
  is not the DOS16 one, which uic cannot write as C.
  `scrapbkUIClasses.goh` writes them, packed, with the element macros
  of `CInclude/Objects/Text/tElements.h` (generic.uih and tCommon.def
  in C; also used by GeoWrite's `documentData.goc` and the text
  library's UI). An Esp character constant of several characters
  (`documentTokenChars = "'scbk'"`) becomes one C character each.
- **Changes against the asm** (comments at each): the block of
  `MSG_SCRAPBOOK_PASTE_APPEND_TO_FILE` is a `ScrapBookAppendFileInfo`
  (name, `DiskHandle`, path: the browser's `FileInfo`); the name block of
  a renamed scrap is freed (the asm kept it); a paste with no open file
  lets the clipboard item go; the paste event sent to the caller
  application is owned by the caller (the asm gave it to the UI).
- **Specific UI**: a reply bar not under a dialog (the Scrapbook's
  "Copy to Clipboard" and "Close" in the primary) has one more line of
  top margin (`DoReplyBarMargins`, `OLRBF_UNDER_DIALOG`).
- **Test**: `app.scrapbook` (`Port32/Tests/Appl/test_scrapbook.c`,
  driver `Geode/sbtest.goc`): the Scrapbook up with its new default
  document ("Page 1 of 1 (Empty)"), the paste triggers enabled by text
  on the clipboard, Paste, a second text with Paste at End, Next, a
  scrap renamed and kept on Previous, Copy (the clipboard item the
  Scrapbook's, with the scrap's text), Delete, saved, closed and opened
  again, quit. `SCRAPBOOK_SHOT` / `SCRAPBOOK_SHOT_AT` take
  screenshots. `Port32/tools/sbref-cmp.sh` puts step 1 beside the
  original 16-bit Scrapbook: the window is the same but for the focus
  (the original application has none when the screen is dumped); the
  reference's task bar shows the application's name, as it was built
  before the task bar showed document titles.
- **Not yet**: 16-bit 2.x scrapbook documents (their
  `ClipboardItemHeader` with 16-bit optrs), the import through the
  Import dialog, a gstring or bitmap scrap drawn in the view, the page
  list shown in the primary, the user level dialogs.

## 13ca. GeoDex (`Appl/GeoDex`)

GeoDex ("Contacts", `geodex.app` in `WORLD`) in C beside the asm, one
`.goc` per `.asm` (the module managers hold the variables and the
`@classdecl`s), built with the switches of local.mk and the ensemble
target: no `GPC`, `PZ_PCGEOS`, `FAX_SUPPORT` (`mainClavin.asm`), DBCS or
ink (`dbInk.asm`). `geodexInt.goh` has the constants, structures and
classes, `geodexProto.goh` the routines that cross the modules (the
asm's register parameters made C parameters; a carry returned is a
`Boolean`), `geodex32.gp` the parameters.

- **Documents**: the records are DB items of one group, as DOS16:
  `DB_Record`, `PhoneEntry`, `TableEntry`, `QuickViewEntry`,
  `PhoneTypeNameItem` and the map item `GeodexMapBlock` are packed to
  their DOS16 sizes (checked by `GEOS_DOS16_SIZE`): a document of the
  16-bit GeoDex opens in the port, and the original shows the records
  the port added to it (`app.geodex.doc16`, `dxref-cmp.sh` with
  `DXREF_DOC`). A new document has GeoDex's release (6.0.0.1, from the
  `.rev` file, as the original's) and protocol 2.0 in its header.
- **uic**: an object's `hptr` field (`LettersComp`'s bitmap blocks) is
  written as `GOCR_UNRELOC_HPTR(GOCR_RES_<RESOURCE>)` (`geosport.h`),
  relocated by the class (`@reloc ..., handle`); a
  `VisTextDefaultCharAttr` record as `GOC_VisTextDefaultCharAttr(...)`
  (`tCommon.h`); `ATTR_GEN_APPLICATION_ADDITIONAL_TOKENS` with one
  token as an array; a gstring macro argument whose `<` is not closed
  ends at the end of the line, as Esp's scanner ends it.
- **Kernel routines**: `localize.h` makes `LocalIsAlpha` a macro for
  `isalpha`, which a geode cannot import; `geodexInt.goh` takes the
  kernel's routine (as GeoManager `LocalIsSpace`).
- **Flags as the asm**: `colorFlag` and `cga` are `TRUE` (-1) or
  `FALSE`; the card's drawing tests their sign (a 1 drew the black and
  white bitmaps on a colour screen).
- **Dialing**: the serial driver is loaded at the first dial
  (`LoadSerialDriver`, `serial.geo`) and called through `DriverRegs`; no
  `driver` line in the .gp; freed when the application closes
  (`FreeSerialDriver`), as the asm's imported driver went with it.
  Without a modem in geos.ini the dial ends with `ERROR_NO_MODEM`,
  nothing goes to a port.
- **Import and export**: `ui.goh` declares
  `MSG_META_DOC_OUTPUT_IMPORT_FILE` and `_EXPORT_FILE` with their
  `ImpexTranslationParams` (ss:bp, `ieCommon.h`); GeoDex imports on the
  first, as the asm. `MSG_ROLODEX_CREATE_EXPORT_TRANSFER_ITEM` exports.
- **Calendar lookup**: the text library has
  `MSG_VIS_TEXT_GET_SELECTION_OPTR`, `_BLOCK`, `_VM_BLOCK` and
  `_DB_ITEM` in C; `VisTextGetReturnStruct.VTGRS_handle` is a dword in
  Port32 (a MemHandle), the block parameter a `MemHandle`. The OPTR
  message had its parameters' types and names swapped in `vTextC.goh`.
- **Changes against the asm** (comments at each): the phone handles of
  an import are all cleared (the asm cleared one); `DBDirty` after the
  items changed in place (phone types, dial tables); empty text blocks
  and the confirm box's number block are freed; the loops of a zero
  count run zero times (the asm's `loop` 65536); reads stop at the end
  of a table or record; `RolodexHandleCR` frees its text blocks;
  `RolodexDelete` returns on an error without the asm's stray push;
  `SetViewMode` (UI thread) sends `MSG_ROLODEX_CHANGE_VIEW` to the
  process; `MSG_GEN_MAKE_FOCUS` is `MSG_META_GRAB_FOCUS_EXCL`.
  `LettersCompClass` tests ink with `MSG_VIS_FIND_CHILD_AT_POSITION`, as
  `VisCompMakePressesInk` (not in the port's UI) would.
- **Test**: `app.geodex` (`Port32/Tests/Appl/test_geodex.c`, driver
  `Geode/dextest.goc`): GeoDex up with its default document (the card,
  the letter tabs, the map), two records typed and saved with New,
  Previous and Next in sorted order, View > Both with the name list,
  exported (the completion back to the driver), saved, closed,
  imported into a new document through the document group
  (`MSG_GEN_DOCUMENT_GROUP_IMPORT_NEW_DOC`: two records; the name
  field's selection into a block), opened again (two records in the
  map), quit. `app.geodex.doc16` does the same from an empty document
  of the 16-bit GeoDex (`Data/contacts16.000`); `GEODEX_DOC` takes
  another.
  `GEODEX_SHOT` / `GEODEX_SHOT_AT` take screenshots.
  `Port32/tools/dxref-cmp.sh` puts step 1 beside the original 16-bit
  GeoDex: the window is the same but for the focus and the pointer.
- **Not yet**: printing and the dial paths are not tested; the
  calendar lookup itself (IACP to Calendar, which is not ported).

## 13cb. The configuration library (`Library/Config`)

`config.geo` (the Pref classes and the device lists of Preferences and
its modules, the Calendar, the savers) in C beside the asm, one `.goc`
per `.asm` assembled by the managers, built as `config.gp` without
`TOC_ONLY`, `DO_DOVE` (no `PrefValueZeroPadClass`), DBCS or the GPC/NDO
switches. `configInt.goh` has the constants, the fatal errors and the
internal classes `PrefMonthListClass` and `PrefDayPickerClass`;
`Pref/prefInt.goh` and `Toc/tocInt.goh` the routines that cross files;
`Pref/prefManager.goc` the `@classdecl`s, the `Strings` resource and the
list of the methods. `config32.gp` keeps the entry numbers of
`config.gp`; the asm's register routines and their C stubs
(`TocFindCategory`/`TOCFINDCATEGORY` ...) are one C routine under both
names. It imports `color` (the 16-bit glue took it from `colorC.def`'s
`UseLib`: `PrefColorSelectorClass`'s Pref level is `ColorSelectorClass`)
and `ansic` (the C string routines).

- **`config.goh`**: `MSG_PTDC_GET_MONTH_YEAR` was missing (so the GPC
  messages after it had numbers one too low, in the 16-bit build too);
  `PrefColorSelectorClass`, `PrefBooleanClass` and
  `PrefTimeDateControlFeatures` were missing; `PIDLI_array` is a
  `ChunkHandle` (it was an `optr`, two bytes too many against the
  asm's); `MSG_PTDC_MONTH_CHANGE`/`_YEAR_CHANGE` are the status
  messages they are sent as, `MSG_PTDC_GET_DATE` returns the date,
  `MSG_PREF_PORT_ITEM_FREE_DRIVER` takes the driver, `ATTR_PREF_VALUE_WRAP`
  is `void` (only its presence counts). Handles are `Handle`,
  `TimerHandle`, `DiskHandle`, `VMFileHandle` (the same words in the
  16-bit build); `PTDCI_timer` is a handle and an ID in Port32.
  `TocUpdateAddCallback` gets the name and the files array and returns
  the element (Port32 only). The 16-bit goc output of the C modules of
  `Library/Pref` differs only there.
- **Device lists**: "GEOS device driver list" in `PRIVDATA\PREF`, a VM
  file of protocol 7.0 as DOS16's: the map, the disks (a name array),
  the categories (a chunk array of `TocCategoryStruct`), the files of a
  category (a sorted name array: a huge array of `TocFileStruct` data
  and names), with the data's DOS16 bytes (`GEOS_DOS16_SIZE`,
  `Toc/tocInt.goh`). `ConfigEntry` opens it (makes it if it is missing,
  old or `[pref] forceDeleteTocOnceOnly` says so) and closes it.
- **Not yet**: the devices of extended device drivers
  (`TocLoadExtendedInfo`, `TocMapPrinterInfo`): the asm read the
  driver's `DriverExtendedInfoTable` resource from its file
  (`GeodeSnatchResource`), which the port's geodes cannot give without
  being loaded; their categories get the files only. The Pref modules
  `PrefContainerClass` loads are C routines (`PMET_FETCH_UI` returns the
  optr); none is ported yet. The UI of `PrefTimeDateControl` is not
  compared with the original yet (Preferences' date and time module is
  not ported).
- **Changes against the asm** (comments at each): string list buffers
  (`RemoveStringFromBuffer` moved the end back two bytes short;
  overrunning strings skipped), selections copied before they are
  stored back into the object's own block, old chunks of the original
  state freed, `PrefStringItem` keeps its string in its own instance
  data (the asm wrote through `Pref_offset`), `PrefInteraction`'s
  swallowed `IC_INTERACTION_COMPLETE` returns FALSE, `PrefContainer`
  and `PrefDialog` send `MSG_PREF_INIT` the application's features and
  level, the TOC's changed huge array elements are dirtied and its map
  item unlocked, `PrefPortItem` checks the mouse port number.
- **Tools**: `uic -g` writes the fields of a variant superclass
  (PrefValue's minimum and maximum, `GenValue`'s), as the asm output
  did, and `VisTextDefaultParaAttr` records
  (`GOC_VisTextDefaultParaAttr`); goc's two vardata initializer errors
  had each other's text.
- **Test**: `library.config` (`Port32/Tests/Library/test_config.c`, the
  application `Geode/cfgtest.goc`): a PrefValue, two PrefItemGroups (of
  GenItems and of PrefStringItems, `PIFF_USE_ITEM_STRINGS`), a
  PrefBooleanGroup and a PrefText of the category `cfgtest` loaded from
  the ini file, changed and saved (the ini file has the new values),
  a change reset; a PrefTimeDateControl built with today's month and
  year; the device list's category of `MVID` made from `SYSTEM\VIDEO`
  with `vidmem.geo` in it. `CONFIG_SHOT` takes a screenshot.

## 13cc. Calendar (`Appl/Calendar`)

Calendar (`geoplanner.app`, `geoplan.geo` in `WORLD`) in C beside the
asm, one `.goc` per `.asm` that its module managers include in this
build (geoplan.gp and local.mk: `NO_PEN_SUPPORT`, no ink).  No C file
for the files whose code is all under switches the build leaves off:
the mailbox and SMS files (`HANDLE_MAILBOX_MSG`), the Calendar API
(`CALAPI`; `mainApi.goc` keeps the API messages' empty handlers), the
main menu (`MAIN_MENU`), `dayplanUtils.asm`, the Holiday module
(`PZ_PCGEOS`), the Week module and CDPlayer (no code in this build).
`calendarInt.goh` has the model (constants, the classes with their
messages in the asm's order and their instance data in the order uic
-g writes it, the variables), `calendarProto.goh` the routines that
cross files, `calendar32.gp` the parameters.  The module managers have
the variables and the `@classdecl`s; the `@extern method` lists of a
class are in the manager that declares it.

- **UI**: `UI/uiManager.ui` through uic -g.  The prolog
  (`calendarUIClasses.goh`) has the chunks uic does not write: the
  three `EventTableHeader`s of the day plan and the search, and the
  error table (`ErrorArray`: its `CustomDialogBoxFlags` records).
  Omitted from the objects: a GenItemGroup attribute the asm put on
  `MonthValueObject` (a GenValue; goc refuses it) and the alarm box's
  layer ID (`UN_HPTR AlarmTemplate`, a handle), which `AlarmToScreen`
  adds at run time.  The month's font is University (`Universi.fnt`).
- **Documents**: a VM file of DB items, as DOS16's: the year map, the
  day maps, the events, the repeat map and the repeating events, with
  their DOS16 bytes (`CALENDAR_PACKED`, a `GEOS_DOS16_SIZE` check each:
  `EventStruct` 28, `RepeatStruct` 22 ...).  A document of the 16-bit
  Calendar opens, and the original shows the events the port wrote
  (`Port32/tools/calref-cmp.sh`, `CALREF_DOC`).
- **Messages**: register parameters became C parameters in the asm's
  meaning (date words `(month << 8) | day`, times `(hour << 8) |
  minute`, group and item words); a carry is a `Boolean`; two returned
  registers a `dword` with the first in the high word
  (`MSG_CALENDAR_UPDATE_EVENT`: 0 when no event was made, else
  group:item; `MSG_YEAR_GET_MONTH_AND_YEAR`: the year high, the month
  low).  A few results without asm names have structures
  (`DayPlanInsertETEResult` ...).  `MSG_MONTH_DRAW_EVENTS` hands the
  day plan its print range in a static (one print job at a time): the
  asm queued a stack copy, a call from the UI thread would deadlock on
  the print control.  `MSG_DP_SCROLL_INTO_SUBVIEW`, which a DayEvent
  queues, takes its `MakeRectVisibleParams` at `ss:bp`, so the event
  carries the structure (§5): a pointer to the sender's stack went
  stale in the queue, and on the 32-bit hosts the view scrolled away
  and dropped the new event's selection.
- **Changes against the asm** (comments at each): loops on a zero count
  (`GetDaysEvents`, `BufferFreeMem`) ran 65536 times; DB items changed
  without being dirtied (`MSG_DE_RETRIEVE_TEXT`, `RepeatInitFile`,
  `RepeatStore`, `RepeatDelete`); a stale segment after `LMemReAlloc`
  (`AddOverflowEvent`); reads past a table (`QuickAdd`, `DeleteHeader`,
  `RemoveOverflowEvent`); `QuickGoto` wrote the date to the stack at an
  offset of a handle; uninitialised make-rect-visible flags; leaked
  blocks (the engine's state block, empty selections, empty repeat
  texts); the snooze past 23:55 kept hour 24; `YearTrackScrolling`
  cleared the month instead of the day; a selection from December to
  January took the chunk after `Month12`; `DisplayErrorBox` returned
  the message number when errors are off.  Kept for the original's
  behaviour: `DayEventFupKbdChar` takes only key releases.
- **Not ported (switches off)**: to-do list, ink, date on the title bar,
  time display, RTCM alarms, GPC, holidays, event IDs, mailbox and SMS.
- **Test**: `app.calendar` (`Port32/Tests/Appl/test_calendar.c`, the
  driver `Geode/caltest.goc`): up with its document, the year on today,
  the day plan; Edit > New Event, "Dentist" typed and written to the
  database; saved, closed, opened again with the event; quit.
  `app.calendar.doc16` the same on an empty document the 16-bit
  Calendar wrote (`Data/schedule16.000`).  `Port32/tools/calref-cmp.sh`
  shows the start beside the original's (the window is the same; the
  title of the task bar and the desktop differ).

## 13cd. Text File Editor (`Appl/TEdit`)

The Text File Editor (`tedit.app`, `tedit.geo` in `WORLD/Desk
Accessories`) in C beside the asm: `tedit.goc` for `tedit.asm`, with
`SPELL_CONTROL` (local.mk) and without `FAX_SUPPORT` (prodFeatures: no
mailbox, no `TEMailboxPrintControlClass`), SBCS.  `teditInt.goh` has
the classes, `tedit32.gp` the parameters; the libraries the asm took
through `UseLib` (text, spool, spell) are named there.

- **UI**: `tedit.ui` through uic -g.  The prolog
  (`teditUIClasses.goh`) has the one chunk uic does not write in C, the
  empty region array of `TETextEdit` (a `ChunkArrayHeader`).
- **Documents**: DOS text files (native, no GEOS header), read and
  written in blocks of 4000 bytes as the asm: code page to GEOS with
  CR-LF to CR, linefeeds and control characters other than tab, CR and
  page break dropped (a Ctrl-Z at the end without a warning); back to
  the code page with each CR followed by an LF and a CR-LF at the end.
  Port32's `FileRead` returns the bytes read and leaves a short read
  in the thread's error, as the asm's carry with
  `ERROR_SHORT_READ_WRITE`.
- **Paste**: `TELargeTextClass` replaces the transfer item's text block
  by block of its huge array, smart quotes made plain and other
  characters DOS lacks underscores (with a notification).
- **Printing**: as the asm (URW Mono 12, one page per region of the
  paper less the printer's margins); the asm passed the character
  attribute calls an uninitialised range, the port the whole text (the
  text has one character attribute).  Not tested yet.
- **Test**: `app.tedit` (`Port32/Tests/Appl/test_tedit.c`, the driver
  `Geode/tetest.goc`): up; `DOCUMENT\readme.txt` (code page 437, CR-LF,
  a closing Ctrl-Z) opened, its GEOS text checked; a line typed through
  a user replacement, the document dirty (the text's user-modified
  notification to the process, which marks the text's document);
  saved, the file's bytes checked on the host; closed; quit.
  `Port32/tools/teref-cmp.sh` shows the start beside the original's.

## 13ce. Clock (`Appl/Clock`)

The Clock (`clock.app`, `clock.geo` in `WORLD/Desk Accessories`) in C
beside the asm, one `.goc` per asm file: `clock.goc` (the process),
`clockApplication.goc`, `clockLocationList.goc`, `clockRegion.goc` and
`visClock.goc` with the faces `visDigitalClock.goc`,
`visSkeletonClock.goc`, `visHermanClock.goc` and `visAnalogClock.goc`.
`clockInt.goh` has the classes of `clock.def` and the `.def` files it
includes, `clock32.gp` the parameters (the color library, which the
asm took through `UseLib`, for the color selector).

- **UI**: `clock.ui` (with the faces' `.ui` files and the monikers of
  `Art/`) through uic -g.  The prolog (`clockUIClasses.goh`) declares
  the classes with their instance variables in the order of the `.ui`
  (uic writes them by position); the part counts the `.ui` uses as
  array sizes (`VisDigitalClockColor`, `VisHermanBodyPart`,
  `VisAnalogClockColor`) are macros beside anonymous enums.  The
  analog face's pattern and hands are gstrings in chunks
  (`BoundedGString`), their colors set by an escape
  (`GR_CLOCK_COLOR_ESCAPE`) the drawing answers from the instance.
- **Windows**: each face opens a window of its own on the field, on
  top (`LAYER_PRIO_ON_TOP`, `WIN_PRIO_ON_TOP`), owned by the process.
  Analog and skeleton are shaped by a parameterized region made by
  drawing into a path (`clockRegion.goc`: `GrGetPathRegion`, odd-even)
  and stored in the clock's block; the skeleton's is the text of the
  current time, made anew each tick unless the window is obscured
  (screen saver, another field), and its window's color is the text
  color.  Moving goes through `ImStartMoveResize` with a copy of the
  region.
- **Herman**: the regions of the face are static tables with their
  bounds; the pupils a 5x5 monochrome bitmap placed with
  `GrQuickSine`/`GrQuickCosine`, not a transformation.
- **Color parts**: the entries of a face's part list are text monikers
  made from the part strings (`MSG_GEN_REPLACE_VIS_MONIKER`, `VMST_OPTR`,
  `VMDT_TEXT`, as the asm), not copies of the strings as monikers.
- **Attach**: the faces and the application handle
  `MSG_META_ATTACH_OBJECT` (the active list's attach with its
  parameters); `MSG_CAPP_SET_CLOCK` attaches the new face with zeros.
- **uic**: a size hint written as one structure of its type
  (`CompSizeHintArgs <<SST_..., n>, <...>, n>`, ModeList) gives its
  fields with the `SpecWidth`/`SpecHeight` records; a `typeComp` value
  of several structures (Herman's `colors`) is an array in braces of
  its own.  The prolog defines `GOC_Rectangle` and `GOC_Point` for the
  analog face's gstring chunks.
- **Color selector**: `CS_DEFAULT_FEATURES` of `colorC.goh` is
  `colorC.def`'s (all features but the filled list, so with the
  Custom... trigger); the header had the filled list instead of
  `CSF_OTHER`.
- **Test**: `app.clock` (`Port32/Tests/Appl/test_clock.c`, the driver
  `Geode/clktest.goc`): up with the options and the digital clock (a
  minute interval); the faces switched (Herman 72x68 with its color
  parts named, analog 36 across with a region, skeleton with a
  region), each in its window and the one before gone; digital again
  with seconds (the interval a second, the format with seconds shown);
  the options banished: the Clock is not focusable any more and, the
  test having no launcher, the field has no focus and the UI shuts
  down with the Clock (as GEOS does without a launcher).  The digital
  faces' URW Sans is the Nimbus TrueType font as the product has it
  (`nsansre`, `nsansbo`, `[FontMapping]`).
  `Port32/tools/clkref-cmp.sh` shows the start beside the original's:
  the options box the same; the rest of the screen differs by the
  desktop of the original's launcher (both put the digital clock at
  the lower right, under the task bar).

## 13cf. Calculator (`Appl/BigCalc`)

The Calculator (`bigcalc.app`, `bigcalc.geo` in `WORLD/Desk
Accessories`) in C beside the asm, one `.goc` per asm file of
`bigcalcMainCode.asm`: the manager `bigcalcMainCode.goc` (the
`@classdecl` lines, the engines `discardOnSave`, and the `@extern
method` lines), `bigcalcProcess.goc`, `bigcalcCalc.goc`,
`bigcalcMath.goc`, `bigcalcApplication.goc`, `bigcalcFiniteState.goc`,
`bigcalcPCF.goc`, `bigcalcHolder.goc`, `bigcalcMemory.goc`,
`bigcalcUnaryCvt.goc`, `bigcalcBuildPCF.goc`,
`bigcalcBuildFixedArgsPCF.goc`, `bigcalcBuildVariableArgsPCF.goc`,
`bigcalcFixedArgsPCF.goc` and `bigcalcVariableArgsPCF.goc`
(`bigcalcDCtrl.asm` has no code in this build).  `bigcalcInt.goh` has
the model, `bigcalcUIClasses.goh` the uic prolog, `bigcalc32.gp` the
parameters (math, parse; the test embeds cell, which parse uses).  The build is the PC one:
`_RPN_CAPABILITY`, `_SCIENTIFIC_REP`, `_STATISTICAL_FORMS` on; Nike,
Penelope, Dove, Responder, `DO_PIZZA` and the new conversions off.

- **Numbers**: all arithmetic on the math library's stack (`FloatNum`,
  80-bit software float as section 13 math), never a host double; the
  display formats with `FloatFloatToAscii_StdFormat` from the stack.
  The decimal places of Options > Customize (default 2; 0 is as many
  as fit, `DECIMAL_PRECISION - 2` = 13, without trailing zeros).
- **Engines**: the infix, RPN and unary engines are objects
  (`CalcEngineClass` and subclasses); the process passes the
  operations on by their number (`MSG_BC_PROCESS_PLUS -
  MSG_BC_PROCESS_CLEAR_ALL` = `MSG_CE_PLUS - MSG_CE_CLEAR_ALL`) through
  `CObjMessageP`, as the asm did.  The infix engine's operator stack is
  an LMem chunk of `INFIX_OPERATOR_STACK_SIZE` + 2 words (below).
- **Worksheets** (the pre-canned functions): a template resource
  duplicated (`ObjDuplicateResource`) and filled from the data chunks
  of `bigcalcData.ui` (fixed arguments: lines of description, number,
  unit; variable arguments: a list); the formula with `$n` replaced by
  the line's number goes through the parse library
  (`ParserParseString`, `ParserEvalExpression`) and the result back
  into the calculator.
- **uic**: rules added for this `.ui` (`Tools/uic/outgoc.c`): a
  trigger's action data of 4 or 6 bytes is `TRIGGER_ACTION_DATA` of
  two or three words; a data chunk `<n> dup(0)` is a zeroed byte
  array; a joined multi-line `<...>` structure ends at `|` (the Esp
  line separator); a bare chunk name in a `word` list is
  `OptrToChunk(@Name)`.
- **Text filter**: `MSG_VIS_TEXT_FILTER_VIA_BEFORE_AFTER` takes the
  `VisTextReplaceParameters` as a pointer on Port32, no registers
  (`CInclude/Objects/vTextC.goh`; goc takes `ss:bp` only alone), the
  calculator's display and memory filters subclass it.
- **asm bugs fixed** (each commented): the infix operator stack could
  write one word past its block (two words more); the conversion
  moniker's text length (the whole structure, not the string); the
  variable arguments list compared its count without the new item
  (Calculate stayed off with just the least number of arguments); the
  formula copy without its
  NUL.  The filter's beep on a refused key never sounded in the asm;
  kept silent.
- **Test**: `app.bigcalc` (`Port32/Tests/Appl/test_bigcalc.c`, the
  driver `Geode/bctest.goc`, typing and clicking as the user): up on
  0 with the paper tape (`[bigcalc] papertape`); 12+30= is 42.00; 1/3
  is 0.33, with all places 0.3333333333333; 50% is 0.5; STO, C/CE,
  RCL; the tape holds 12.00 and 42.00; the tape off; RPN (Enter and
  Swap usable, = not; 6 Enter 7 x is 42); infix (2+3== is 8); the
  Sales Tax worksheet (5 children; 200 at 8.25% is 16.50, the display
  16.5) and Close; quit.  The test embeds the LED and Bison fonts.
  `Port32/tools/bcref-cmp.sh` shows the start beside the original's.

## 13cg. Character Map (`Appl/Charm`)

The Character Map (`charm.app`, `charm.geo` in `WORLD/Desk
Accessories`) was C already (Blue Marsh Softworks, Rabe-Soft): its four
`.goc` files are built as they are, `charm32.gp` beside `charm.gp` with
the same libraries, resources and exported classes. `app.goh` defines
`DESKTOP`, `ZOOMER` and `OMNIGO` together, so the last one's sizes win,
as in the 16-bit build.

- **Port32 fixes in the sources**: the warnings of a 32-bit compiler
  (the characters compared with `NULL`, the shift-state mask shifted as
  a negative `int`, results of `@call` left unused, unused
  parameters). The `@CHAR_ATTR_ELEMENT_ARRAY_HEADER` macro of
  `vTextC.goh` now initialises `TEAH_unused` (the same bytes).
- **Kernel**: Charm's `EC()` checks call `ECVMCheckVMFile` and
  `ECVMCheckVMBlockHandle`, which the C kernel lacked:
  `VMem/vmemEC.c` (after `vmemEC.asm`) checks the file by its handle,
  a block by its header entry, a memory handle by the VM block it
  holds. There is no VM file override in Port32.
- **Fonts**: the map is URW Mono. In the product it is the Nimbus
  TrueType font, mapped by `[FontMapping] NimbusMono = 23040` of
  `geos.ini`; without that entry the map falls back to another font and
  the font tool shows no name.
- **Test**: `app.charm` (`Port32/Tests/Appl/test_charm.c`, the driver
  `Geode/chtest.goc`):
  - up;
  - "A" typed on the map: the current character, the characters to
    copy and the codes text (`065dez  41hex  101okt`);
  - cursor right: "B" replaces it;
  - a click into the top left box: the space;
  - More Options "allow multiple characters" applied: its note comes
    up and is dismissed; "x" and "y" picked with Enter are appended;
  - Copy: text on the clipboard, owned by the map;
  - quit.

  `Port32/tools/chref-cmp.sh` shows the start beside the original's.
  The frames and the controls are in the same places. The original
  does not finish drawing the map in QEMU (TCG) within 200 seconds
  (the hourglass stays), so the map itself is compared only with the
  port's own shots.

## 13ch. Performance Meter (`Appl/Perf`)

The Performance Meter (`perf.app`, `perf.geo` in `WORLD/Desk
Accessories`) in C beside the asm, one `.goc` per asm file that
`perf.asm` assembles:

- `perf.goc`: the class and the variables;
- `fixedCommonCode.goc`: the timer, the color list, the strings;
- `init.goc`: open and close, the state data, the drivers, the colors;
- `calc.goc`: the statistics;
- `draw.goc`: the graphs, values and captions;
- `user.goc`: clicks and the settings.

`perfInt.goh` has the constants, records and structures of `perf.asm`
and the process class. `perf32.gp` has the parameters and the
libraries geos, ui, color and ansic. The swap library is not taken: its
`SwapMap` is in `perfInt.goh`. `perf.ui` goes through uic -g;
`PerfUIStrings` is a data block there, so `perf32.gp` declares it
`lmem` (as `ui-object` the loader would relocate it as objects).

- **StatType**: an index (0 .. 13), not the asm's byte offset.
  `PerfStatStruc` is an array of 14 words indexed by it, and `PSS_x`
  names an index. The state data (`StartStateData` .. `EndStateData`)
  is the structure `PerfStateData`, saved and restored as a block.
- **Arithmetic**: 16-bit as the asm's registers, with the same
  roundings. A division that would overflow in the asm (an idle count
  above 65535 times the divisor, a ratio of a size larger than the
  total, no handles per pixel) gives the largest value or 0 instead of
  a trap.
- **CPU usage**: the kernel counts the time it waits with nothing to
  run, in microseconds (`threadThread.c` `Dispatch`, `SS_idleCount`).
  `SGIT_TOTAL_COUNT` is a second of it (1000000; it used to return the
  ticks since the start). The usage is the idle count against the total
  divided by 1000, the asm's path for a large total.
- **Memory meters**: the asm walked the heap through the handle table
  (`SGIT_HANDLE_TABLE_SEGMENT`, the blocks' `HM_prev`/`HM_next`). Port32
  has no such heap, so the walk is gone and the fragmentation is 0.
  The totals come from `SGIT_PHYS_MEM_TOTAL` and `SGIT_PHYS_MEM_USED`,
  as in the asm, which overwrote its walk's totals with them. Both are
  0 in Port32, so the meters show 0. The 16-bit real-mode kernel
  returned 50 bytes for the total, so the reference shows 0 too.
  `CInclude/sysstats.h` now names the `SGIT_` values 24 .. 30 that
  `sysstats.def` has.
- **Swap meters**: the swap drivers are found by token ("MEMD") through
  `GeodeForEach`. That is now in the C kernel (`geodesHandle.c`) with a
  C callback (`GeodeForEachCallback`: the geode and a data pointer, TRUE
  to stop). A driver's map comes back from `DR_SWAP_GET_MAP` as a
  pointer in `DR_dsSi`. Port32 has no swapping, so there is no swap
  driver, and swapping in and out is 0.
- **PPP meters**: `SYSTEM\SOCKET\ppp.geo` through `GeodeUseDriver` and
  its strategy (`DriverCall`) with the byte counts. The PPP driver is
  not built yet, so they stay 0 (they are off by default).
- **Icon**: the asm's drawing into the icon is `if 0` (busted in 2.0),
  so it is left out together with the routines only it called, and the
  short chart names of `PerfUIStrings`.
- **Test**: `app.perf` (`Port32/Tests/Appl/test_perf.c`, the driver
  `Geode/pftest.goc`). The driver reads the values the meters keep
  through the variables `perf32.gp` exports for it (`perfState`,
  `numericLast`, `statArray`, `curNumGraphs`, `timerHandle`). Steps:
  - up with eleven meters on a timer, the view's document 569 x 46;
  - the meters updated: CPU usage 0 .. 100 %, the timer's 60
    interrupts a second with their graph height, context switches;
  - Settings: three meters (CPU, Interrupts, Free Handles), the view
    sized to them (153 x 46), the free handles counted;
  - captions and values off (153 x 24);
  - the meters off: no timer;
  - quit.

  `Port32/tools/pfref-cmp.sh` shows the meters running beside the
  original's. The frame, the view and the buttons are in the same
  places. The original stops after the first meter's background and
  is still there after 300 seconds in QEMU (TCG): it hangs at the first
  caption in URW Roman, as Charm's map in URW Mono (13cg). Both are
  TrueType text of the 16-bit font driver.

## 13ci. Screen Dumper (`Appl/Dump`)

The Screen Dumper (`dump.app`, `dump.geo` in `WORLD/Desk Accessories`)
in C beside the asm, one `.goc` per asm file of the build: `dump.goc`
(the process: its state, the UI's messages, the annotation log, the
dump), `input.goc` (the input monitor), `clipboard.goc`, `eps.goc`,
`epsTiff.goc`, `fps.goc`, `psc.goc`, `tiff.goc`, `pcx.goc`, `gif.goc`,
`jpeg.goc`, `jpegerr.goc` and `bmp.goc`, beside the C files of the
16-bit build (`gif_c`, `jpeg_c`, `bmp_c`, `chkcol`).  SBCS.
`dumpInt.goh` has the classes and the state, `dump32.gp` the
parameters.

- **Libraries first**: the Breadbox libraries the GIF and JPEG output
  need are built for Port32: `extgraph` (bitmaps and palettes; the
  fields of a huge bitmap's header found through `sizeof
  (HugeArrayDirectory)` and `CBitmap`, `ExtGraph/hugebm.h`, not at the
  16-bit offsets; the gstring parser a C callback), `giflib` (its file
  structures packed) and `ijgjpeg`.  `jmorecfg.h` under `GEOS_PORT32`
  calls the IJG methods directly (`MCALL` drops the routine argument,
  `MASSIGN` assigns); `jpeglib.h` has `JPEG_SET_ERROR_HANDLER`, a
  `__builtin_setjmp` in the caller's frame on a block the library's
  error exit jumps back through (the asm's `_set_error_handler` of
  `jpegerr.asm` saved the registers instead).
- **Input**: `InputMonitor` sits at `ML_DRIVER + 1` on the input
  manager's thread.  Print Screen, Ctrl-F10..F12 and the fire buttons
  dump at once; Ctrl-Shift-Tab freezes the screen: a transparent root
  window over it whose gstate (`MM_INVERT`) takes the video driver's
  exclusive (`GrGrabExclusive`).  Frozen, all input is swallowed (state
  keys pass): F1 shows the dumper, F3/F4 dump the window under the
  pointer (`WinLocatePoint`, now exported by the kernel beside
  `WinLocatePointC`; 0 for none), F5 shows a box, the cursor and keypad
  keys move or size it (Alt eight times as far), the mouse draws it, F6
  dumps it, F8 the screen, Escape thaws.  `InputThaw` releases the
  exclusive and invalidates what was not drawn meanwhile
  (`WinInvalTree`).
- **The dump**: `DumpCommon` on the process thread: the file
  (`<base name with the number for %>.<suffix>` in the chosen
  directory), the format's prologue, the area by `GrGetBitmap` in
  slices of about 8K, the screen thawed, the epilogue, the number
  advanced (it wraps at 100), the annotation box if logging is on.
- **Formats**: the list offers the clipboard (a complex bitmap of the
  slices drawn into a gstring, "Screen Dump" with the area's size),
  GIF, JPEG (quality 75) and BMP (24 bits, rows padded with zeros);
  the latter three need a 24-bit screen (`chkcol` disables them
  otherwise) and build a huge bitmap in the clipboard file the last
  slice writes out.  EPS, full-page PostScript, TIFF and PCX are ported
  byte for byte (mono and 4-bit screens only, as the asm) but not in
  the list.  The file structures are written byte by byte or packed
  (`BITMAP_FILE` 14 and `BITMAP_INFO` 40 bytes, `GifHeader` 13).
- **The asm's bugs fixed**: the slices of the GIF, JPEG, BMP and
  EPS/TIFF output and the clipboard's last slice were never freed; the
  C halves unlocked the huge array by a pointer past its element and
  freed the temporary bitmap twice after an error; BMP rows read past
  their end for the padding; TIFF had no bound on its 64 strips and
  changed its IFD in place (a palette dump left later dumps a palette,
  a dump without one the colour map field without its tag); PCX took
  the slice's height from a register never set and read past the
  slice's last mono line; F2 and F7 (never written) and a window dump
  without a window left the screen frozen; the JPEG error handler's
  block was kept; `extgraph`'s palette pointer was its count.
- **uic -g**: `word handle X` / `word offset X` hint data is one optr
  (`ATTR_GEN_TRIGGER_ACTION_OPTR_AND_WORD`), `WWFix n` a `WWFixed`
  `{ fraction, integer }`, `length T` the elements of an array type,
  `word 0, 0` of an `..._OBJECT` vardata a null optr.
- **Test**: `app.dump` (`Port32/Tests/Appl/test_dump.c`, the driver
  `Geode/dmptest.goc`, the keys sent to the input manager as
  `MSG_META_KBD_CHAR`): up (the clipboard format, the 24-bit formats
  enabled); Print Screen to the clipboard (one graphics string format,
  640x480, named); GIF and Print Screen (`dump00.gif`: GIF87a 640x480),
  JPEG and Ctrl-F10 (`dump01.jpg`: SOI, EOI, SOF0 640x480), BMP and a
  19x19 box made on the frozen screen with Ctrl-Shift-Tab, F5,
  Alt-Shift-Right, Alt-Shift-Down and F6 (`dump02.bmp`: its headers and
  1194 bytes); the dump number after each; quit.  giflib ends the image
  with its zero block and writes no `;` trailer, as the 16-bit dumps.
  `Port32/tools/dmpref-cmp.sh` shows the start beside the original's.

## 13cj. Banner (`Appl/Banner`)

GeoBanner (`banner.app`, `banner.geo` in `WORLD/Extras`) in C beside the
asm, one `.goc` per asm file: `banner.goc` (the process, the primary's
question on close, the banner's small handlers, the text of one font,
style and color), `bannerUI.goc` (the controls), `bannerDraw.goc` (the
preview, the sizes, the drawing) and `bannerPrint.goc` (the document
name, the check for text, the printing in sections).  `bannerInt.goh`
has the classes of `bannerConstants.def`, `banner32.gp` the parameters
(text for the text messages the asm took through `UseLib`).  SBCS, not
`PZ_PCGEOS`.

- **UI**: `banner.ui` through uic -g.  The prolog
  (`bannerUIClasses.goh`) has the text's character attributes
  (`TUICharAttr`, `CHAR_ATTR_SS_FONT_SIZE_STYLE_COLOR`), a chunk uic does
  not write in C.  The style control's `TSCFeatures <...>` record is
  `GOC_TSCFeatures` (`Objects/Text/tCtrlC.goh`), which uic -g now writes
  for that type (`Tools/uic/outgoc.c`); before, the braces made the
  prohibited features 0.
- **Methods in other files**: the file of `@classdecl` declares them
  (`@extern method BannerClass, MSG_...;`); without that goc leaves them
  out of the class's table and the messages go to the superclass.
- **Arithmetic**: the asm's widths and heights are WBFixed (`dx.ah` of
  `GrCharWidth`, `GrCharMetrics`, `GrFontMetrics`), kept as 1/256 point
  (`BannerWBF`); where the asm compared the fractions as signed bytes
  the port does too; the positions in the printed document (DBFixed)
  are a `long long` of 1/256.  The byte divisions (`div cl`) are byte
  quotients.  The state block is the asm's 5 bytes (effects, state,
  font), packed.
- **Large characters**: the banner's point sizes (some 360 points in
  the preview) give region characters (`FBF_IS_REGION`) of the TrueType
  driver; `Driver/Video/VidCom/vidcomChars.c` draws them now
  (`CharLowRegion`: the region at the pen rounded to the pixel plus
  `RCD_xoff`, `RCD_yoff`, through the window's mask).  Before, text of
  more than about 125 pixels was not drawn at all.
- **Quirks kept**: `MSG_BANNER_SET_SPECIAL_EFFECT` takes the styles of
  the banner's low byte and keeps the old border or effect only with a
  new effect or border (a double height alone drops both, as the asm;
  the double height list is in no tree); the saved state's styles go
  through it after the saved effects.
- **Test**: `app.banner` (`Port32/Tests/Appl/test_banner.c`, the driver
  `Geode/bntest.goc`, URW Roman and URW Sans as the Nimbus TrueType
  fonts): up; "GEOS" typed (the user-modified notification, the
  preview after the timer) at the point size that fills the paper;
  Thin Border, Large Shadow, 3D Effect, No Effect through their lists
  (each smaller to leave room, no effect the border's size again);
  bold and URW Sans as their controllers send them; printed into a
  gstring (`MSG_PRINT_START_PRINTING`, the print control's dimensions
  without a printer: pages ending with `GR_NEW_PAGE`, the preview's
  sizes back afterwards); quit.  `Port32/tools/bnrref-cmp.sh` shows the
  start beside the original's (keys of the QEMU monitor did not reach
  the original's text, so the preview is compared empty).

## 13ck. Preferences manager (`Appl/Preferences`)

PrefMgr (`prefmgr.app`, WORLD) and the modules Keyboard, Geos, Sound,
Date & Time and Task Switcher (`Library/Pref/Prefkbd`, `Prefos`,
`Prefsnd`, `Preftd`, `Prefts`; SYSTEM/PREF) in C beside the asm: one
.goc per asm file, the classes of the .def files in `<x>Int.goh`, the
UI by uic -g with a prolog `<x>UIClasses.goh`, the parameters in
`<x>32.gp`.  `Appl/Preferences/Common` (`commonUtils.goc`,
`prefPrinter.goc`) is built into PrefMgr.

Modules.  PrefMgr scans SP_SYSTEM\PREF through the TOC library
(`TocUpdateCategory`, the files' sorted name array; a new file's
token and moniker come from `GeodeUseLibrary` and the module's entry
`PMET_GET_MODULE_INFO`).  Each module's trigger is built at run time
with the destination `ConstructOptr(process, moduleNumber)`: the
process gets the module number as the chunk of `oself` (in the asm:
`si`).  The kernel delivers a message to a process -- its core block,
which owns itself -- to the process's class whatever the chunk
(`KernelDeliver`).  Opening a module: `GeodeUseLibrary` of its file
(path SYSTEM\PREF), `PMET_FETCH_UI` (`optr GetPrefUITree(void)`, entry
0), the tree's block duplicated (`ObjDuplicateResource`, owner the
process) and added as the application's last child, then
`MSG_GEN_SET_USABLE`, `MSG_PREF_INIT`, `MSG_GEN_LOAD_OPTIONS` and
`MSG_GEN_INTERACTION_INITIATE`.  Closing (the dialog's visibility
notification): the block freed, then `MSG_PREF_MGR_FREE_LIBRARY`
after the input queue was flushed (`MSG_META_OBJ_FLUSH_INPUT_QUEUE`),
`GeodeFreeLibrary`.  The entries: `GetPrefUITree` first,
`GetModuleInfo` (`void _pascal (PrefModuleInfo *)`) second, then the
classes.  Port32 modules do not keep their file open, so removing a
disk frees nothing.

The module numbers are as wide as before (word); `PMF_OTHER` and
`PMF_INTERNAL_1..3` are in `config.goh` now (the built-in Text, Modem
and Printer dialogs).  The serial driver of the Modem dialog is loaded
by name (`GeodeUseDriver("serial.geo")` in SP_SYSTEM) only when a port
is set; the test never does.

uic: a literal `0` member of a mapped class's data is an empty field
(`PrefTocList`: `tocFlags`, `tokenChars 0 0`); `SBCS <...>` lines of
string data are kept, `DBCS <...>` ones dropped.

Kernel: a message to a process with a chunk goes to the process's class
(`KernelDeliver`); `HandleModifyOwner` of a VM file gives its DOS file
the new owner too (the UI's token database, created when PrefMgr defined
the modules' tokens, was closed twice at the UI's exit).  A module's
methods reach the objects of its dialog through `oself`'s block
(`ConstructOptr(OptrToHandle(oself), OptrToChunk(@X))`): PrefMgr runs a
duplicate of the UI resource, and `@X` is the template.

Asm bugs fixed on the way: the module check of a file change compared
only one word of the FileID; the dictionary list looped 65536 times
with no dictionaries; the modem name locked a null block when empty;
the printer dialog checked the wrong port item, deleted an edited
printer before the new name was verified, freed stack it had not taken
with no printers, and sent `MSG_PREF_SET_INIT_FILE_CATEGORY`
asynchronously with a stack buffer; Sound left the thread's directory
SYSTEM\SOUND and wrote stack garbage as driver names when the driver
was not found.

Test: `app.prefmgr` (Port32/Tests/Appl/test_prefmgr.c, driver
Geode/pmtest.goc): its own geos.ini (`[prefmgr] features = 65280`,
`[spool] hostPrinters = false`), GEOS_AUDIO=null; up with the 3
built-in and 5 module triggers; each module loaded, its dialog up,
closed, freed; the keyboard delay applied and `[keyboard]
keyboardTypematic` read back from the kernel and from the file after
the quit, the restart question
answered No (the keyboard's own apply writes `keyboardTypematic` all
the same, as in the asm); a change reset; the Text dialog; quit.
`Port32/tools/prefref-cmp.sh` compares the main window and the
Keyboard dialog with the 16-bit reference.

## 13cm. Preference modules: international, PrefPntC, fonts

`Library/Pref/Prefintl` (system/pref/prefintl.geo) is C beside the asm;
`Library/Pref/Preffont` (preffont.geo, C already) builds for Port32;
`Library/Pref/PrefPntC` is C now too (13cp).  Each has a
`<mod>32.gp` beside the 16-bit `.gp` (the libraries of the asm's
`UseLib` plus `ansic`) and a `CMakeLists.txt` (`TREE SYSTEM/PREF`,
`PROTOCOL 2.0`: the .rev files have no protocol line, PrefMgr wants
`PREF_MODULE_PROTO` 2.0 and `GeodeUseLibrary` checks it).

- **International**: `prefintl.goc` (the module entries),
  `prefintlDialog.goc` (`PrefIntlDialogClass`), `prefintlCustomSpin.goc`
  (`CustomSpinClass`), the classes in `prefintlInt.goh`, the UI
  `prefintl.ui` through `uic -g` (prolog `prefintlUIClasses.goh`).  The
  Japanese parts (`DO_PIZZA`, Gengo) are not built, as in the product.
  The asm's udata (the format edited, original and current values, the
  buffers) are statics: the module is a single library.  Where the asm
  walked `FormatElement1..8` and `IntlExample2..7` by chunk handle
  arithmetic the port has tables; `CustomSpin` keeps it for its
  monikers (`CS_firstMoniker + value * 2`: uic and goc keep the chunks
  of a resource in their order, checked in the generated header).  The
  values go through the kernel's `LocalGet/Set*` (numeric, currency,
  quotes, measurement, date/time formats), which write `[localization]`
  of the ini file (the separators and formats as data entries).
  `PrefIntlFormatsChanged` (exported) tells whether Close would offer
  the restart.
- **Asm bugs fixed**: `RemovePrecedingText` walked back over the text
  before a dropped token with no limit at the start of the buffer (it
  stops there now); the token parser read past the end of a format
  that ends in a cut-short token; `ApplyQuotes` set the restart flag
  even when nothing changed (its `jz` meant as `jnz`; the quotes are
  still written, as the asm did).
- **Fonts**: `preffont.goc` as it was, with the Port32 pointer fixes: the
  quick transfer region an optr (`ConstructOptr(region, 0)`, not a
  `dword`), the font name moniker source `(VisMonikerSource)(uintptr_t)`
  (both truncated pointers on amd64), and the warnings of the gcc build
  (unused parameters and results, switch defaults, a fallthrough).
- **uic**: a `data` chunk whose `byte` operand is a quoted string with C
  escapes (`'...\r\rError Code: PR-04'`) came out as one multi-character
  literal; `Tools/uic/outgoc.c` expands it character by character, an
  escape as one byte, as Esp reads it (prefintl's error strings).
- **Test**: `library.pref.intl` and `library.pref.font`
  (`Port32/Tests/Appl/test_pref_intlfont.c`, driver
  `Geode/pmctest.goc`): the module copied to `SYSTEM/PREF` of the test
  tree (its own `geos.ini`) and brought up as PrefMgr does
  (`GeodeUseLibrary`, `PMET_FETCH_UI`, the tree duplicated onto the
  application's UI thread, added, usable, `MSG_PREF_INIT`, options
  loaded, initiated).  International: currency example in both
  dialogs; number format edited (thousands ".", decimal ",", list
  ";", three digits, metric), OK: `LocalGetNumericFormat`,
  `LocalGetMeasurementType` and the ini entry changed; the long date's
  weekday made short then Cancel (reset: the gadgets and example back);
  again with OK: the long format and the related ones (condensed, no
  weekday) and the ini; the time made 24 hour without am/pm: the
  related formats.  Fonts: the outline fonts listed (Cooper Black over
  the TrueType driver), one put on the font menu, applied (`[system]
  fontmenu` the font ID), deleted, reset from the ini.  The module is
  freed when the application closes: freeing the duplicated block goes
  through the queues with the module's classes.
  The quit goes by a timer: a step that queued it could still be in the
  application's code when the geode is gone.
  `Port32/tools/prefcref-cmp.sh` shows both dialogs beside the
  original's (16-bit PrefMgr in QEMU with only that module).  So far
  the original did not get there: Return did not open International,
  and Fonts started to come up and then failed under DOS ("too many
  open files", geos.str not loadable), so only the port's side is
  meaningful for now.
- **PrefPntC**: ported after `Library/ParentC`, see 13cp.

## 13cn. Preference module: ConfigUI

`Library/Pref/ConfigUI` (`configui.geo` in `SYSTEM/PREF`, the
"Configure UI" module) is C beside the asm, one `.goc` per asm file:
`configui.goc` (the module entries, `ConfigUIDialogClass` with the
apply of the specific UI, launcher, fonts, task bar and background
options, the color scheme selector and sample, the font areas, the
scheme list, the section list), `configuiProgList.goc` (the lists that
keep their items in an array of their own, `ConfigUIListClass`, and
the programs run on startup, `StartupListClass`), `configuiFileAssoc.goc`
(the file manager's associations of `[fileManager] filenameTokens`,
`FileAssocListClass`, and the token database's icons,
`IconTokenListClass`) and `prefMinuteValue.goc` (a `PrefValue` in
minutes whose ini entry is in seconds).  `configuiInt.goh` has the
classes and constants of `configui.def`, `configui32.gp` the
parameters (`geos ui config color text ansic`), `CMakeLists.txt`
`TREE SYSTEM/PREF`, `PROTOCOL 2.0`.

- **UI**: `configui.ui` (with its section files) through `uic -g`; the
  prolog `configuiUIClasses.goh` includes `configuiInt.goh` and
  `Internal/specUI.h` (the `DCO_*` constants) and defines
  `UIExpressOptions` as its mask (`mask UIExpressOptions` names the
  record, as GeoDraw's prolog).  `Tools/uic/outgoc.c`: a
  `GenFilePath` of `<SP_APPLICATION, 0>` is the disk alone (an empty
  path), and in a structure value outside a data macro a chunk of the
  file is its handle (`PrefEnableData <TRUE, AutosaveSpin>` becomes
  `OptrToChunk(@AutosaveSpin)`, Esp's value of a chunk);
  `configuiAdvanced.ui` writes `PED_flags` (0, the same bytes for
  Esp).
- **Port32**: the objects of the module's tree are reached in its
  duplicated block (`ConstructOptr(OptrToHandle(oself),
  OptrToChunk(@X))`); the instance data of the `Pref*` subclasses are
  in the Pref master part (`ObjDerefPref`, not `ObjDerefGen`); the
  field's window comes from `MSG_SPEC_P32_GUP_QUERY(GUQT_FIELD)` (the
  asm's `MSG_GEN_GUP_QUERY` with the window in bp); `LocalIsSpace` is
  `isspace`, which `ansic` does not export: the association parser
  tests blanks itself.
- **Asm bugs fixed**: the scheme list's find loop ran one element too
  many; the font sample's ranges were uninitialized (the whole text
  now); `PrefMinuteValue` load passed the remainder of `div bl` in the
  high byte (the quotient alone now); the associations' moniker past
  the array kept the array locked; a startup program's moniker had no
  room for its null; an association's mask longer than a DOS name
  overflowed; an icon token shown as text was not null-terminated;
  "Use Icon" with nothing selected stored what was in the registers;
  an icon the token database has no moniker for replaced the moniker
  with what was in di; the program names were looked for (and a
  program's token read) with the thread left in WORLD or the program's
  directory (`FilePushDir`/`FilePopDir` now); a new icon list leaked
  the old one; an association without an icon was saved with the four
  nulls of its token, which cut the line (it is not saved now).
- **Test**: `library.pref.configui`
  (`Port32/Tests/Appl/test_pref_configui.c`, driver
  `Geode/cfuitest.goc`): `configui.geo` in `SYSTEM/PREF` of the test
  tree (its own `geos.ini`), brought up as PrefMgr does.  The driver's
  objects are run by its process thread, as PrefMgr's (`object`
  resources): the module's copy is too, and adding it to the
  application calls it back (the keyboard mnemonic path); with the
  application on a UI thread the two threads would wait for each
  other.  Loaded: launch model 2, autosave 300 s as 5 minutes, one
  startup program, two associations sorted (a file name before a
  mask).  Advanced section: launch model single, autosave 7 minutes,
  the startup program removed (Remove enabled only with a selection).
  File managers: `*.DOC` added between them, `*.TXT` selected (its
  program shown by its token, no program of it in WORLD).  Apply asks
  whether to restart (every setting wants one): the step queues the
  apply, the test answers Yes from its own thread (`CFUAnswer`) while
  the process waits in `UserDoDialog`; the C kernel's `SST_RESTART`
  returns.  The ini file: `launchModel` 1, `autosaveTime` 420, no
  `execOnStartup`, the associations with `*.DOC` left out (no icon).
  Then the launch model changed in the Applications section and the
  dialog reset (Cancel): the applied value back.  The reset goes through
  the specific UI to the built sections only, as in GEOS.
  `Port32/tools/cfuiref-cmp.sh` shows the dialog beside the original's
  (PrefMgr with only this module, opened from the keyboard).

## 13cl. Preference modules: video, mouse, look, computer, background

`Library/Pref/Prefvid` (system/pref/prefvid.geo), `Prefmous`
(prefmous.geo), `Prefcomp` (prefcomp.geo) and `Prefbg` (prefbg.geo) are
C beside the asm, one `.goc` per asm file, the classes in
`<mod>Int.goh`, the UI through `uic -g` (prolog `<mod>UIClasses.goh`),
a `<mod>32.gp` (the asm's `UseLib` libraries plus `ansic`) and a
`CMakeLists.txt` (`TREE SYSTEM/PREF`, `PROTOCOL 2.0`).  `Preflo`
(Lights Out) is still asm only: it needs the saver library
(`Library/Saver`, not ported yet).  Only the non-`GPC_VERSION` UI is
built (no TV gadgets of `prefvidGadgets.asm`).

- **The duplicated UI**: PrefMgr duplicates the module's UI resource;
  the asm reached the module's objects by their offsets in `ds` (the
  duplicate).  In C `@X` is the template resource, so the modules use
  `MOBJ(@X)` (`<mod>Int.goh`): the chunk of `X` in the block of
  `oself`.  Helpers that reach objects take an `optr oself`.
- **Computer**: `prefcomp.goc` (module entries, the memory items, the
  parallel ports), `prefcompSerialValue.goc` (`PrefCompSerialValueClass`,
  the "Off"/"?" states of the asm).  The library loads `serial.geo` and
  `parallel.geo` at its entry (`LCT_ATTACH`; gpgeode has no "driver"
  imports) and frees them at `LCT_DETACH`; no driver: the load fails.
  The ports go through `DR_SERIAL_DEFINE_PORT/STAT_PORT` and
  `DR_PARALLEL_STAT_PORT/SET_INTERRUPT` (`DriverCall`).  On a non-DOS
  host the serial driver's "base" is the unit (1..8), so the asm's I/O
  bases (0x3f8 ...) do not define a port there.
- **Video**: `PrefVidDialogClass` saves the large pointer at once; a new
  device asks for the restart (`MSG_PREF_DIALOG_CONFIRM_REBOOT`), must
  be there (`MSG_PREF_TOC_LIST_CHECK_DEVICE_AVAILABLE`), then the
  driver is saved (`PrefSaveVideo`), `[system] continueSetup` and
  `setupMode` = `MODE_AFTER_PM_VIDEO_CHANGE` (2) written and the system
  restarted.  `PrefVidDeviceListClass` selects the default driver's
  device when the ini file names none.  The device tables come from
  the drivers' `DriverDevices` (§7.2); a driver without one is not
  listed and nothing is selected; the module copes with it.
- **Mouse**: the dialog sets the double-click time (`ImSetDoubleClick`)
  and the acceleration (`DR_MOUSE_SET_ACCELERATION`) as they are
  chosen; the driver dialog saves, unloads and loads the mouse driver
  (`UserLoadExtendedDriver`, `SP_MOUSE_DRIVERS`) and has the user click
  its test trigger (`UserDoDialog`), else the old driver comes back.
  `[secondMouse]` in pen mode, as the asm.
- **Background**: the dialog follows the clipboard (paste trigger),
  pastes a graphics string into a new `USERDATA\BACKGRND` file (token
  `BKGD`, `FieldBGMapBlock`, `backgrnd.h`) and has the field draw anew
  (`MSG_GEN_FIELD_RESET_BG` through `MSG_GEN_GUP_CALL_OBJECT_OF_CLASS`);
  the list converts a 1.X background (`ConvertGString` of the convert
  library) before it is saved.  The asm converted on a thread of its
  own and dispatched the UI's messages meanwhile; the port converts on
  the UI thread.
- **uic -g** (`Tools/uic/outgoc.c`): `EC <...>` data lines are left
  out and `NEC <...>` kept (the port builds non-EC); a structure
  component set by the object (ColorSelector's `color`) is written as
  an initializer of its byte, word, dword and bit field components;
  `char NAME,0` with `NAME` a string equate of the asm (`backgrnd.def`)
  is the C header's string macro; `ATTR_PREF_TOC_LIST_EXTRA_ENTRY_*`
  with fewer fields than `PrefTocExtraEntry` gets 0 for the rest; the
  rule that writes a bare chunk name in angle brackets as
  `OptrToChunk(@X)` does not apply inside a structure or gstring data
  macro (`GOC_TextRunArrayHeader` wants the chunk name).
- **goc**: a variable-sized vardata string must be declared
  `@vardata char[] NAME;` (`char NAME[]` makes goc size the entry wrong:
  `OVS_SIZE_OF_VAR_DATA_ENTRIES_GREATER_THAN_VAR_DATA_AREA`); fixed for
  `ATTR_PREF_TOC_LIST_INFO_KEY` in `CInclude/config.goh`.
- **Asm bugs fixed**: `PrefVidDeviceListLoadOptions` took the name
  table's chunk handle for its address and selected whatever was in
  `ax` when the name was not in the list; `PrefMousTriggerStartSelect`
  returned no `MouseReturnFlags` for an ignored single click.
- **Tests**: `library.pref.prefcomp`, `.prefvid`, `.prefmous`,
  `.prefbg` (`Port32/Tests/Library/test_pref_mod.c`, the module the
  argument) boot Motif with a private ini file and run
  `Port32/Tests/Geode/pfmbtest.goc`, which loads the module from
  `SYSTEM\PREF` as PrefMgr does (the UI duplicated for the
  application's UI thread, `MSG_PREF_INIT`, `MSG_META_LOAD_OPTIONS`,
  initiated), works its gadgets, applies (the ini file) and resets,
  then removes the UI, frees the library when the application closes
  and quits by a timer.  The parallel port is a file of the test tree;
  the serial ports have no device; no real display switch, no driver
  change.  `Port32/tools/prefbref-cmp.sh` puts Computer and Background
  beside the original PrefMgr's (in QEMU the original stops with DOS'
  "too many open files" while PrefMgr builds its table of contents, so
  only the port's screens come out for now).
- **Open**: Lights Out (the saver library first); the video device
  list (device tables of the video drivers, the TOC reading them); a
  typed "Off" in a serial value is not "modified" (the C `GenValue`
  decides that by comparing values, not by the asm's carry); the
  restart flows (video device, mouse driver test) are not covered by
  the tests (they would need answers to the dialogs).

## 13cp. Parental control (`Library/ParentC`, `Library/Pref/PrefPntC`)

`Library/ParentC` (system/parentc.geo, "KidGuard") and the preference
module `Library/Pref/PrefPntC` (system/pref/prefpntc.geo) are C beside
the asm, one `.goc` per asm file (`parentcManager.goc` the classes,
`parentControl.goc`, `parentcURLs.goc`; `prefpntc.goc`), the shared
declarations in `parentcInt.goh` / `prefpntcInt.goh`, the UI through
`uic -g` (prologs `parentcUIClasses.goh`, `prefpntcUIClasses.goh`;
ParentC's with `GPC_ONLY` as local.mk has it for every product but
NDO2000), `parentc32.gp` / `prefpntc32.gp` (the asm's `UseLib`
libraries plus `ansic`) and a `CMakeLists.txt` (`TREE SYSTEM`; the
module `TREE SYSTEM/PREF`, `PROTOCOL 2.0`).  The pictures stay with the
Art loop of `Library/CMakeLists.txt`.

- **API** (`CInclude/parentc.goh`, export order of `parentc.gp`): the
  classes (`ParentalControlClass`, `WWWDynamicListClass`,
  `ModifyPrefTextClass`, `WWWSiteTextClass`) and the routines.  The
  asm's register entries (`PCEnsureOpenData`, `PCCloseData`,
  `PCFindURL`, `PCStoreURLs`, `PCDataDeleteItem`) and the upper-case C
  stubs are the C routines (`ParentalControlEnsureOpenData` ...) under
  those names (`export X as Y`).  `PCMapBlock`/`PC_MAP_BLOCK` (the
  file's map block) are in the header.
- **Trigger data**: the web site dialog's Add, Change and Delete
  triggers get the duplicated dialog block as
  `ATTR_GEN_TRIGGER_ACTION_DATA`; Port32's GenTrigger passes that as the
  parameters, so `MSG_PC_SET_WEBSITES`, `MSG_PC_DELETE_WEBSITE` and
  `MSG_PC_MODIFY_WEBSITE` take `MemHandle block = cx`.
- **Ini file** `[PCtrl]`: `BWS`, `BWSL` (limited counts only with
  `BWS`), `EML`, `NWS`, `CHT`, `IM`, `FTP` (the `AccessFlags`), `TURN`
  (KidGuard on, `AF_PCON`; written by the password dialogs only),
  `drowssap` (the password, `UserEncryptPassword`) and `FS` (the fixed
  web sites, always in the list).  The master password is today's
  `DTF_SHORT` date (8 characters) encrypted, typed as it is.  Changes
  go out with `GCNListSend(..., GCNLSF_FORCE_QUEUE)`:
  `GWNT_PARENTAL_CONTROL_CHANGE` (the flags) and
  `GWNT_PARENTAL_CONTROL_WEBSITE_LIST_CHANGE` (`PCWLCT_*`).
- **Web site file**: `PRIVDATA\pctrl.vm`, a VM file whose map block
  holds a huge array of URLs (without a null, sorted without regard to
  case).  Port32's `VMOpen` reports `VM_OPEN_OK_READ_WRITE_NOT_SHARED`
  where the asm looked for `VM_OPEN_OK_BLOCK_LEVEL` (else it deleted the
  file); the port checks `VM_CREATE_OK` and the map block instead.
- **Module**: PrefMgr duplicates the module's UI, so it reaches its
  objects with `MOBJ(@X)` (13cl); the switch asks for a new password
  (On) or the password (Off) through the `ParentalControl` object of the
  tree, the levels box changes the flags after the password check.
- **UI fixed for it**: `OLPopupWinClass` `MSG_GEN_DESTROY_AND_FREE_BLOCK`
  takes every object of the block off `GAGCNLT_WINDOWS` as the asm
  (`CleanUpObjBlockForNukage`), not only the popup: a dialog of the
  block that `UserDoDialog` brought up (the "Invalid Password!" box)
  stayed on the list and the next modal change notified a freed object.
  `OLCtrlClass` passes `MSG_GEN_MAKE_APPLYABLE`/`_NOT_APPLYABLE` up the
  visual tree (visSpec.asm has `VisClass` do it; goc gives `VisClass` no
  Gen messages): a delayed text with a moniker sits in such a composite,
  and the Modify box's Change trigger stayed disabled.
  `GOC_VisTextCharAttr` (`CInclude/Objects/Text/tCommon.h`) takes an
  empty `textStyles` (`CHAR_ATTR_FONT_SIZE`).
- **Asm bugs fixed** (marked "asm:"): `PCEnsureOpenData` deleted the
  file and tried again on any `VMOpen` error, without end, and left the
  thread in PRIVDATA (no `FilePushDir`); the list's moniker query wrote
  a null into the huge array behind the element (and put the byte back;
  the port copies the element); `MAKE_ITEM_VISIBLE`
  locked element 0xffff when nothing was selected; `PCDataDeleteItem`
  took any position; `PntCtrlSetSelection` called its superclass with
  its own message (a no-op, left out).
- **Tests**: `library.parentc` and `library.pref.prefpntc`
  (`Port32/Tests/Library/test_parentc.c`, the argument `lib` or
  `prefpntc`) boot Motif with a private ini file and run
  `Port32/Tests/Geode/pctest.goc`: the routines (flags, ini keys, the
  file and the fixed sites, the notifications), then the library's
  dialogs through a `ParentalControl` object of the application (Set
  Password with differing texts, then right; Enter Password wrong, then
  the master code; the check for email and its cancel for the web; the
  web site list: add, delete, modify, fixed sites not editable).  The
  module is loaded as PrefMgr does (as pfmbtest): KidGuard on, levels
  changed, the password check, off, and a cancelled Set Password.  The
  dialogs run in `UserDoDialog` on the UI thread; a step only queues
  what brings one up and the test answers it from its own thread
  (exported `PCFind`, `PCSetText`, `PCTrigger`, `PCSelect`,
  `PCCommand`), reaching only the application object and the dialog's
  block, which `UserDoDialog` lets through.  (pctest rather than
  pfmbtest: the module needs those answers.)
  `Port32/tools/pntcref-cmp.sh` puts the module's dialog beside the
  original PrefMgr's (run once: the original stopped while PrefMgr
  started, "cannot load strings file (geos.str)", the DOS "too many open
  files" of 13cl; only the port's side came out).
- **Open**: none of the users (BbxBrow, BIM, the chat, news, FTP and
  mail clients) is ported yet; at the introductory UI level the levels
  box warns through `UserStandardDialogOptr` (not covered by the
  tests).

## 13co. Saver library and Lights Out (`Library/Saver`, `Library/Pref/Preflo`)

- **Files**: `Library/Saver` (saver.lib, longname "Lights Out", TREE
  SYSTEM): one `.goc` per `.asm` (`saverApplication`, `saverInput`,
  `saverPassword`, `saverRandom`, `saverCrypt`, `saverVector`,
  `saverFades`, `saverBitmap`, `saverUtils`, `saverStrings`),
  `saverInt.goh`, the password dialog through `uic -g`
  (`saverUIClasses.goh`), `saver32.gp` with the exports in `saver.gp`'s
  order (the upper-case C stubs as aliases).  `Appl/LOL` (lol.geo, the
  Lights Out Launcher, SYSTEM/SYSAPPL).  `Library/Pref/Preflo`
  (preflo.geo, SYSTEM/PREF).
- **How savers start**: (1) the UI's `MSG_META_ATTACH_PROCESS` reads
  `[ui] screenBlanker` (default true) and `screenBlankerTimeout`
  (minutes, default 15) and turns the input manager's saver on
  (`LoadScreenBlanker` in `userMain.goc`, the asm's
  `UserLoadScreenBlanker`; it was missing in C); the system object's
  `MSG_META_ACK` turns it off while the UI goes.  (2) `[ui]
  execOnStartup = lol.geo` starts the launcher; it reads `[Lights Out]
  enabled` (missing: true) and `specific`, builds the launch block with
  `SaverCreateLaunchBlock(SP_SYSTEM, "\SAVERS\<specific>")`, has the UI
  process load the saver (`MSG_USER_LAUNCH_APPLICATION`) and quits.  (3)
  The saver application (token "SSAV") with extra data 0 is the master:
  it installs itself with the input manager (`MSG_IM_INSTALL_SCREEN_SAVER`,
  begin `MSG_SAVER_APP_START`, end `MSG_SAVER_APP_STOP`) and puts the
  Save Screen / Security Lock triggers into the express menus.  (4)
  After the delay the input manager sends START: a window over the
  screen at priority 1 in the top layer, the wakeup monitor; SET_WIN to
  the subclass, which draws.  Input (keys, buttons, a pointer that
  moves) sends STOP: UNSET_WIN, the window closed; with
  `SSF_LOCK_SCREEN` the password dialog comes up instead, the saver
  drawing in its view, until the right password.  (5) Preferences
  changes savers over IACP: a connection to 'SSAV' with a launch block
  whose extra data is `SED_NOT_JUST_TESTING`; the master's
  `MSG_SAVER_APP_CHANGE_SAVER_IF_NOT_ME` loads the new one and quits.
- **ABI**: `RandomToken`, `EncryptionMachineToken` are `MemHandle`
  (32 bits); `MSG_SAVER_APP_GET_WIN_COLOR` returns a word (color in the
  low byte, `WinColorFlags` in the high byte) instead of ax:bx;
  `SaverApplicationGetOptions` stores options of 1, 2 or 4 bytes (the
  `SAOD_size` of the table: enums are 4 in C).  `saver.goh`'s
  `GAI_states` default cleared nothing (`|` before `&`, precedence):
  fixed under `GEOS_PORT32`, as `GI_attrs`'s.  `ui.goh` gets
  `ALF_NO_ACTIVATION_DIALOG` (public in `alb.def`), `eMenuC.goh`'s
  `CEMCIP_SAVER_SCREEN_LOCK` its missing `=`.  The net library is not
  ported: "use network password" stays off (`usenet` never true;
  `SPCheckNetwork` reports no net).  The encryption is the asm's, bit
  for bit (the carry lost in the key add too), so passwords in ini files
  stay valid; the password is encrypted with itself as the key.
- **Preflo**: `uic` cannot write `ATTR_GEN_PATH_DATA` with a path nor
  `PrefEnableData` with an object in C: `OMIT_VARDATA` in CMake, and
  `MSG_PREF_INIT` adds them before the superclass (`\SAVERS` under
  SP_SYSTEM for the list; the enable data of the on/off list and the
  network item group).  Its classes are in the Pref master group:
  instance data through `ObjDerefPref` (`ObjDerefGen` hit the Gen part:
  a child link corrupted).  The key is "use net" in preflo.ui but
  "usenet" in the library (as in the asm; with no net it does not
  matter).
- **Asm bugs fixed**: `SaverVectorUpdate` (stochastic) returned no
  point; `SaverRandom(0)` divided by zero (returns 0); the key of the
  encryption divided by zero for an empty one; `SaverFadeWipe` without
  a side looped for ever, a tiled bitmap of size 0 too;
  `SaverDrawBGBitmap` destroyed the gstring with the gstring as the
  gstate; the protocol check of the background file compared the minor
  number always true (only the major now); the C stubs of the fades
  named their parameters in another order than the header (the
  header's order: top, left, right, bottom).
- **Tests**: `library.saver` (`Port32/Tests/Library/test_saver.c`)
  boots Motif with `[ui] execOnStartup = lol.geo`, `screenBlanker` on
  and a 1 minute delay; the launcher starts
  `Port32/Tests/Geode/svtest.goc` (SYSTEM/SAVERS), a
  `SaverApplicationClass` that draws with the helpers (random numbers,
  a bouncing vector, the pattern fade and the wipe): the helpers
  (random determinism, vectors, the encryption both ways, the options of
  1/2/4 bytes), the master installed (delay 1), saved (the window, its
  faded and wiped pixels), woken by the pointer, a password written as
  Preferences writes it, Security Lock, a wrong password ("Incorrect
  password" shown), the right one (unlocked).  `library.pref.preflo`
  (`test_pref_mod preflo`, steps 51–53 of pfmbtest): the list from the
  test tree's SYSTEM\SAVERS, svtest chosen and 5 minutes applied (`[Lights
  Out] specific`, `[ui] screenBlankerTimeout`, the input manager's
  delay), a password typed twice and applied (stored encrypted as the
  library does).  Both pass on amd64 and djgpp.
  `Port32/tools/prefloref-cmp.sh` puts the dialog beside the original's:
  with FILES=200 in a copy of the DOS image the original PrefMgr comes
  up (the "too many open files" of 13cl was FILES=40); the layout
  matches, the data differs (the ensemble's ini and savers).
- **Open**: none of the savers in `Appl/Saver` is ported yet; their
  option UIs (VM files or libraries in SYSTEM\SAVERS, matched by
  FEA_NOTICE) are untested; network passwords wait for the net library.

## 13cq. Setup (`Appl/Preferences/Setup`)

The Graphical Setup (`setup.app`, SYSTEM/SYSAPPL as in the reference
tree) in C beside the asm: one .goc per asm file the build includes
(`setup.goc` has the classes, the variables of `setupVariable.def` and
the printer ports of `Common/prefVariable.def`), the classes and
constants of the .def files in `setupInt.goh`, the UI by uic -g with
the prolog `setupUIClasses.goh`, the parameters in `setup32.gp`
(libraries geos, ui, spool, text, config, ansic).  It shares
`Appl/Preferences/Common` with PrefMgr; that code now includes its own
`commonInt.goh` instead of PrefMgr's header.

Start.  When `[system] continueSetup` is true the UI loads setup
(`LoadApplicationWithErrorMessage("setup.geo", ALF_NO_ACTIVATION_DIALOG,
0, FALSE)`: it must load or the system shuts down) at the end of its
`MSG_GEN_PROCESS_OPEN_APPLICATION` instead of going on with
`MSG_USER_CONTINUE_STARTUP`; setup sends that message to the UI's
process when the user leaves the last screen
(`MSG_SETUP_REENTER_GEOS`), clears `continueSetup` and quits.  The asm
loaded it by its long name ("Graphical Setup"); Port32 geodes have no
long names, so the UI loads it by its file name, found in
SP_SYS_APPLICATION.  `[system] setupMode` picks the first screen as in
the asm (the whole setup: the introduction).  The restart for a new
video driver or interface (`SysShutdown(SST_RESTART)`) returns at once
in the C kernel; nothing of the test goes there.  The converter of 1.X
documents is loaded by its file name too (`cvttool.geo` from
SYSTEM\FILEMGR); the serial and parallel drivers by
`GeodeUseDriver("serial.geo")` / `("parallel.geo")` when setup opens.

uic: a string in data may be given in single quotes (Esp's `'...'`) as
well as in double ones, and both become C character constants with
their quotes and escapes (`\xNN`, octal) intact, so `'\x01'` and
`'LAUN'` no longer give multi-character literals.  Labels inside text
data are not kept by uic: the positions setup uses (the text runs of
the restart, mouse and printer texts) are #defines in the prolog, and
the run and paragraph attribute chunks uic cannot write
(`VideoRestartStyleElements`, `MouseTestResultsParaAttrs`,
`PrinterTestResultsRulers`, `PrinterSerialParaAttr`) are given by the
prolog through `GOC_CHUNK_<name>` (CHUNKS of `geos_uic`).
`ATTR_SETUP_TEXT_DEFAULT_PARAM` holds an optr: the class relocates it
(`@reloc`).  `SetupColorBoxClass` is a master class as in the asm; its
instance is reached by its own master offset, not the generic one.

UI library: `VisClass` passes `MSG_META_FUP_KBD_CHAR` to its parent
(the asm's `VisCallParentEnsureStack`); without it a key that a
scrolling list in a view did not use (ENTER) never reached the dialog,
so ENTER on setup's mouse and printer lists did nothing.

System information (`sysinfo` at the top, written when the last screen
comes up): what only real-mode DOS had is UNKNOWN or NONE (the DOS
version, conventional and extended memory, the kernel's code segment,
the BIOS, video ROM and BIOS data dumps); the kernel is no geode, so
its release and protocol are UNKNOWN; swap drivers have no swap map.
CONFIG.SYS and AUTOEXEC.BAT are read from the root of COMSPEC's drive
(else the system disk), the old copies from SYSTEM, as in the asm.

Asm bugs fixed on the way: the mouse port list was selected with
port - 1 though its identifiers are SerialPortNums (0, 2, 4, 6), and
setting the selection sends no status, so the mouse stayed on COM1;
the check against the canned serial numbers compared the stack frame,
so they were never refused; `SetupUpgradeLoadLibrary` left the
directory pushed when FILEMGR was missing; the interface list took a
carry that `MSG_GEN_ITEM_GROUP_GET_SELECTION` does not return and
indexed with GIGS_NONE; setup started without `continueSetup` quit
before passing the open on, but the application object is quitting
until it attaches and drops that quit: setup stayed loaded, unseen.
Now it opens (no screen comes up) and then quits.

Test: `app.setup` (Port32/Tests/Appl/test_setup.c, driver
Geode/sutest.goc): its own geos.ini (`continueSetup = true`, `[spool]
hostPrinters = false`), GEOS_AUDIO=null, setup.geo as a file of
SYSTEM/SYSAPPL, no mouse or printer drivers in the tree.  The keys go
to the input manager as the keyboard driver gives them: ENTER through
the introduction, the video test and the color test; the mouse list:
none, ENTER, its screen, ENTER; the printer list: none (its only
entry), ENTER; the serial number typed, ENTER, shown, ENTER; the last
screen (sysinfo checked on the host), ENTER.  Then setup is gone, the
UI went on (its clipboard file), `continueSetup` is false in the
kernel's .ini and in the file, the serial number is in the file, and
setup started again with `continueSetup` false goes by itself.  The
screens stay up under the next one, as in the asm (ESC goes back).
The video list is never opened (no display is switched), no serial or
parallel port is touched.  `Port32/tools/suref-cmp.sh` compares the
first four screens with the 16-bit reference.

Open: the host mouse driver is no extended driver, so the mouse list
shows only its fixed entries (none, generic, DOS, ...) and the mouse
test screen is not reached by the test; the generic entry names
GENMOUSE.GEO, which Port32 does not have.  No printer driver is
installed by the test.

Comparison: the 16-bit original stops as its UI starts setup in QEMU
(Loader32's text for any fault, "cannot load strings file
(geos.str)"); the same tree without `continueSetup` comes up, so the
script writes only the port's screens for now.

## 13cr. DOS host services (`ghal_dos`, dos32)

The DOS drivers of PC hardware (video, keyboard, mouse, Sound Blaster)
are ported onto a few dos32 services in `ghal.h` instead of their 16-bit
DPMI and BIOS calls (GHAL-Concept.md 4.6). Implemented in
`Ghal/Dos32/ghal_port_dos.c` for DJGPP and Open Watcom; the other hosts
return `GHAL_ERR_UNSUPPORTED` (`ghal_dos_ptr`: `NULL`).

| 16-bit | dos32 |
|---|---|
| `int 10h`, `int 33h` ... from protected mode (DPMI 0300h) | `ghal_dos_int(vector, ghal_dos_regs *)`: the DPMI register block, carry in bit 0 of `flags` |
| a segment of the first megabyte (`A000h`, `B800h`, `40h`) | `ghal_dos_ptr(linear)`: a C pointer |
| DOS memory block (DPMI 0100h/0101h) | `ghal_dos_mem_alloc(size, flags, &m)` / `ghal_dos_mem_free`: `ptr`, `segment`, `phys`; `GHAL_DOS_MEM_DMA`: no 64K boundary in it |
| physical memory (DPMI 0800h) | `ghal_phys_map(phys, size, &p)` / `ghal_phys_unmap` |
| `in ax, dx` / `in eax, dx` | `ghal_io_in16/32`, `ghal_io_out16/32` |
| real-mode callback (DPMI 0303h; the event handler of `int 33h` 000Ch) | `ghal_dos_callback_alloc(fn, ctx, &seg, &off)` / `ghal_dos_callback_free(seg, off)`: up to four; DJGPP only (Watcom: `GHAL_ERR_UNSUPPORTED`) |

- Pointers are plain C pointers. DJGPP reaches memory outside the
  program through near pointers: the first call switches them on
  (`__djgpp_nearptr_enable`, the data segment's limit becomes 4G); linear
  address *a* is *a* + `__djgpp_conventional_base`, which does not move
  (`_CRT0_FLAG_NONMOVE_SBRK`). Watcom under DOS/32A is flat and
  zero-based.
- A callback's `fn(ghal_dos_regs *, ctx)` runs like a `GHAL_IRQ_HW`
  handler (in the IRQ context, no blocking); the registers are the
  real-mode caller's, the callback returns with RETF (DJGPP's
  `_go32_dpmi_allocate_real_mode_callback_retf`). Freed at exit.
- `ghal_cleanup_add(fn, ctx)` / `ghal_cleanup_remove(fn, ctx)` (`ghal.h`,
  every host, up to 16) undo what a driver did to the machine when GEOS
  ends without the driver's exit: at `ghal_exit`, after a fault no handler
  took, at `exit()`. Last added runs first, each once. vga16 sets the
  video mode it found again this way, the INT 33h mice reset the DOS
  mouse driver. On dos32 the error lines written while one is pending are
  written once more after them, as the mode switch clears the screen.
- ctest `ghal.dos` also calls a callback through a real-mode stub (a far
  call at an interrupt vector) and checks the cleanup order.
- The INT 33h mouse drivers (`Driver/Mouse/GenMouse`, `ctm`, `ctmabs`)
  share `Driver/Mouse/mouseInt33.c`; ctest `driver.mouse.int33` runs them
  on the DOS mouse driver of the dosrun image (MOUSE.EXE on QEMU's PS/2
  mouse, packets put into the 8042).
- ctest `ghal.dos`: int 12h against the BIOS data area, a real-mode
  buffer filled by int 10h/1017h, DMA buffers, the text screen and the
  VESA frame buffer of QEMU's VGA mapped, the PCI host bridge's IDs by
  32-bit port I/O; on the other hosts the stubs.

## 13cs. Mine Sweeper (`Appl/Games/Mine`)

- `msweep.geo` (`msweep.gp` in the 16-bit build, `mine32.gp` here) in C
  beside the asm, one `.goc` per asm file: `mine.goc` (the process, the
  application's options, the field's initializing and new game, the
  sounds' allocation), `input.goc` (the levels, the mouse, the sound
  buffers), `output.goc` (the clock, the mine count, the drawing),
  `vgabmp.goc` and `monobmp.goc` (the tiles). The tiles and the tables
  by a tile's byte are made from the asm's `db` lines by
  `Port32/tools/asmbitmaps.awk` and checked in (no Python or asm in
  the build). The UI is `mine.ui` as it is (uic -g); the classes of
  `mine.asm` are in `mineInt.goh`.
- A tile's byte is the asm's: `MINE_EXPOSED` 0x20, `MINE_FLAGGED` 0x10,
  `MINE_ISAMINE` 0x0e, plus the count of mines around it once
  uncovered. The click's recursion (the asm's recursive
  `MSG_META_START_SELECT` with `ThreadBorrowStackSpace`) is a C
  function (`MineTile`) with the same order: the tile uncovered, its
  neighbors counted, the tiles around a tile with none, then the
  tiles-left count (post-order, so the win is the outermost call's),
  then the tile drawn.
- Differences from the asm: the sounds are made with `SoundAllocMusic`
  from word arrays (as `Appl/Breadbox`'s games) and freed on detaching;
  `UserStandardSound` gets tempo 1 (the asm's `dx` there was a tile
  row); a click outside the field is ignored (the asm would index out
  of the array); the timer handle is cleared when the timer is stopped
  by a new game (the asm stopped it twice).
- Methods of `MineFieldClass` outside `mine.goc` are declared there
  with `@extern method` (goc puts no entry in the class's table
  otherwise: the level list's apply message was lost).
- The game exports its state (`MineArray`, `MineArraySize`,
  `TilesLeft`, `MineTime`, `MineTimerHandle`) for the test.
- Test `app.msweep` (`Port32/Tests/Appl/test_msweep.c`, driver
  `Geode/mntest.goc`): started by the UI; flags on and off; the first
  click against a model of the game written in the driver (a queue
  flood fill, the counts); the clock running and stopping; a mine
  ending the game; a new game; every safe tile winning it, with the
  high score's name box dismissed by the driver (the game's thread
  waits in `UserDoDialog`); the levels (sizes, mines, the field's
  bounds); the expert's field; quit. `MINE_SHOT` writes PPM shots.
  Passes on amd64, i686, arm64, armhf and djgpp. The mono tiles are
  built but not run (the test display is color).

### 13cp. Pyramid (`Appl/Games/Pyramid`)

- `pyramid.app` in C beside the asm: `pyramid.goc` (`pyramid.asm`: the
  process, opening with the table's color, the game's cards and the
  options of the init file, closing, saving the options),
  `pyramidGame.goc` (`pyramidGame.asm`: PyramidClass, the game: deal,
  geometry, the choice of cards, nuking, the hand, undo),
  `pyramidDeck.goc` (`pyramidDeck.asm`: PyramidDeckClass). The classes of
  `pyramid.def` are in `pyramidInt.goh`; the UI is `pyramid.ui` as it is
  (uic -g, with `cards.uih`). `pyramid32.gp` has the parameters
  (`library cards`); the 16-bit build keeps `pyramid.gp`.
- The asm's walks over the game's children (`ObjCompProcessChildren`
  with registers kept from child to child) are loops with
  `MSG_VIS_FIND_CHILD_AT_POSITION` from the 5th child (the tableau);
  the running card count of `RESTORE_STATE` is the message's argument
  and result. The 28 decks' positions come from a loop over the rows
  (the asm's `deckPositionTable` with the row and the place in it), the
  same numbers. `NotifyParentsOfResurrection` read another deck's
  instance data through its handle; it is a message of the deck,
  `MSG_PYRAMID_DECK_RESURRECT_PARENTS` (new, internal).
- `PyramidClass` and `PyramidDeckClass` are subclasses of master
  classes: `pself` has the instance data of `GameClass`/`DeckClass` as
  well (`pself->GI_cardWidth`), as in `Appl/Breadbox/Cards`.
- The two apply messages (`MSG_PYRAMID_SET_SUM_TO`,
  `MSG_PYRAMID_SET_GAME_OPTIONS`) are declared with
  `GEN_ITEM_GROUP_APPLY_MSG` / `GEN_BOOLEAN_GROUP_APPLY_MSG` as the
  lists send them; the first reads the list, the second passes the
  selected booleans on to the decks as the asm's `cx` did.
- Methods outside `pyramid.goc` are declared there with `@extern method`.
- Test `app.pyramid` (`Port32/Tests/Appl/test_pyramid.c`, driver
  `Geode/pyrtest.goc`, with the cards library and its default deck):
  started by the UI; the deal (28 cards face up, 24 in the hand, the
  pyramid as a model written in the driver says: a deck can be chosen
  when both decks below it have no card); the geometry; the hand
  clicked and undone; a pair that sums to 13 found among the decks the
  user could click, clicked through the card's select (the first
  inverted and chosen, both nuked, undone); two that do not go
  together; Hide Covered Cards (the covered cards face down, the
  uncovered turned up, the undo turning them down again, a new game
  with it); Sum to 14; the hand run through and Cycle Through Deck; the
  28 cards nuked, the dialog of the win answered by the driver, the new
  game with the winner's back; quit. `PYR_SHOT` writes PPM shots.
  Passes on amd64, i686, arm64, armhf and djgpp (no warnings).

## 14. Open

1. **Loading geodes in the kernel** (`GeodeLoad` on `ghal_module`, §7.1).
   Open:
   - the protocol a library needs (glue took it from the library's
     `.ldf`; `GML_proto*` is 0.0, "any", for now);
   - reading the library list without a first load with dummy imports
     (a note or section the loader can read before it resolves
     imports).
2. **DOS16 file formats** (decided 2026-12-08 for the structures of
   data; object blocks stay open). A structure kept in documents, VM
   files, help files or transfer items whose size or field offsets
   differ from DOS16 only by alignment is packed to the DOS16 layout on
   every Port32 host (`GEOS_PACKED`, `CInclude/geosport.h`; `#pragma
   pack(push, 1)` for Open Watcom in the headers its dos32 kernel build
   reads; `GEOS_DOS16_SIZE` checks each size at compile time). No
   converters: such data is read and written as it is, on every host.
   - Packed (size before, natural alignment on i386, and after = DOS16):
     `WordAndAHalf` 4/3, `WBFixed` 4/3, `RefElementHeader` 4/3,
     `NameArrayElement` 4/3, `StyleSheetElementHeader` 6/5,
     `StyleElementHeader` 20/19, `TextRunArrayElement` 6/5,
     `TextStyleElementHeader` 22/21, `VisTextCharAttr` 42/38,
     `VisTextParaAttr` 74/72 (`VisTextMaxParaAttr` 274/272),
     `VisTextType` 12/10, `VisTextNameArrayElement` 12/11,
     `VisTextGraphic` 56/50 (`VisTextGraphicGString` holds a
     `TransMatrixDOS16`, 28 bytes: `DWFixedDOS16` translation, converted
     with `TransMatrixToDOS16`/`FromDOS16`; `VTGV_type` a word),
     `TextTransferBlockHeader` 136/134, `FieldInfo` 8/7, `LineInfo`
     30/25, `VisLargeTextRegionArrayElement` 40/34, the GrObj attribute
     elements (`GrObjBaseAreaAttrElement` 22/20,
     `GrObjGradientAreaAttrElement` 30/28, `GrObjBaseLineAttrElement`
     28/26, `GrObjFullLineAttrElement` 78/76, `GrObjStyleElement`
     22/21) and the spreadsheet's `CellAttrs` 41/40 (its clipboard
     converters `CellAttrsToDOS16`/`FromDOS16` are gone). The TrueType
     cache's `FontBuf` changed with `WBFixed`: cache minor version 5.
   - Rules: the `.goh` headers pack under `@ifdef GEOS_PORT32`, so the
     16-bit goc output is unchanged; no address of a member of a packed
     structure is passed as a typed pointer (`-Waddress-of-packed-member`
     is on: copy the member); memory-only structures keep the host
     layout.
   - **Chunk handles in data.** The file's chunk handles are 4 lower
     than in memory (`LMEM_DOS16_DELTA`). The ported code keeps chunk
     handles in VM data only in `DBII_chunk` (DB item blocks) and
     `HAD_dir` (huge arrays), both shifted by the kernel; the fixed
     chunks of element-array VM blocks (`VM_ELEMENT_ARRAY_CHUNK`,
     `GROBJ_VM_ELEMENT_ARRAY_CHUNK`, the spreadsheet's row, column and
     style arrays) are the in-memory constants and agree through the
     LMem conversion. `TRAH_elementArray` in a text DB item is ignored
     on loading; `FP_nameHan`/`FP_nameOff` are unused (0). So no general
     relocation of chunk handles is needed. When an unported library
     keeps real chunk handles in its data (Breadbox Basicdb, the Shell's
     DIRINFO, Mailbox, Html4Par, GeoWrite's master pages), the choice
     is per field: (a) shift the known field by `LMEM_DOS16_DELTA` where
     the block is read and written (as `DBII_chunk`; cheap, local), or
     (b) a `VMSetReloc` routine of that file that shifts the fields of
     its block IDs (for files with many such blocks). (c) A 16-byte
     LMem header in memory (no delta at all) would need a 16-bit
     `LMBH_handle` and was decided against (2026-11-11).
   - **Transfer element blocks.** The 16-bit asm cleared `HF_LMEM` on
     the element blocks of transfer items, so DOS16 files (clipboard,
     scrapbooks) have them without `VMBF_LMEM`. `VMReadBlock` reads a
     block without the flag as LMem when its header is that of an LMem
     block of a VM file (`LMemIsDOS16VMImage`, `lmemCode.c`); all 1050
     such blocks of the product's documents pass, none of their other
     blocks does.
   - Open: object blocks of 16-bit documents (64-bit optrs, class
     pointers in instance data) are not read; structures that hold
     handles or optrs (not only alignment) need their own decision.
   - Tested: ctest `library.text` step 63 opens the product's 16-bit
     help file `DIRLS11.000` (element and name arrays checked field by
     field, a PKZIP-compressed page loaded into a text object, its runs
     and attributes), copies its character attribute array into a new
     file and compares the bytes with the DOS16 chunk, and writes a run
     array and an element whose bytes are compared with the DOS16
     offsets; `kernel.vm` reads an LMem block without `VMBF_LMEM`.
3. **The DBCS string functions.** GEOS's `stdio.h`, `string.h` and
   `stdlib.h` are `ansic.geo` (section 13bf) and `math.geo` (13bg), not
   the host's C library. Open: the DBCS entries of `ansic.gp`.

## 13ct. GeoLadder and the Breadbox games (`Appl/Games/GeoLadder`, `Appl/Breadbox/{Arcade,FunPak,EntPak,Cards}`)

The games that are C (goc) already are built as they are, the 16-bit
sources shared; `Appl/Breadbox/CMakeLists.txt` has `geos_c_game()`.
17 games: noid, paddle, munch, vacman (Arcade), battle, column, follow,
maze, mine, treas (FunPak), blkbox, hiho, magic, row4, scode (EntPak),
frcell, spider (Cards), and GeoLadder (`geoladder32.gp` exports `g` for
its test driver).

- **gpres** (`Tools/gpres/gpscan.c`) follows `@include <...>` of local
  files too (the art `.goh` files that start `ICON`, `SONG_*`, ... are
  included with angle brackets) and skips `@if 0 ... @endif`.
- **Kernel**: `RelocChunkPart` finds the top byte of an unrelocated
  handle as the last differing byte (a resource number below 256 has a
  zero second byte); a resource that the .gp calls an object block but
  that only holds data has no chunk flags and nothing to relocate;
  `InitFileReadDataBuffer` takes a size of 0 as the 16-bit kernel did.
- **ansic** exports the `ctype.h` routines (`Library/AnsiC/ctype.c`);
  the 16-bit C compilers linked their own table.
- **hostvid** reports a large display (`DS_LARGE`, as the 16-bit SVGA
  drivers) at 800x600 and more; Spider refuses a standard display.
- A static table of optrs (`optr Pictures[] = {@A, ...}`) holds
  unrelocated optrs (section 6): where the optr is used as an argument
  or its handle is read, `GOCR_RESOLVE(...)` (Row4, BlkBox, SCode).
- Source fixes: `&array` for pointers to arrays, `NULL` for a message or
  handle (`0`), optr arguments `NullOptr`, `= IC_APPLY` for scalar
  attributes.
- Tests: `app.ladder` (own driver `ladtest`: menu, difficulty, help, a
  game played, ranking list file of 114 bytes) and `app.breadbox.<game>`
  (one program `test_bbgames`, driver `bbgtest`: application and primary
  on the screen, a key, quit; Spider on an 800x600 display, the card
  games with the cards library and its deck). They pass on amd64 and
  djgpp. Not played: the games' own rules (only GeoLadder).
- Open: game rules tests of the Breadbox games (Taipei has its own, 13cu),
  i686/arm64/armhf (no geode builds there).

## 13cu. Taipei Mahjongg (`Appl/Games/Taipei`)

Taipei (`taipei.app`, Jason Ho 1995) in C beside the asm, one `.goc` per
asm file: `taipeiManager.goc` (the process class), `taipei.goc` (the
tile: a Vis object with a type, an index and a place; it draws its
shape and its picture, is selected, hidden, unhidden, flashes for a
hint), `taipeiContent.goc` (the board: it makes the 144 tiles as
children, finds the tile under a click, pairs, undo, cheat, hint, the
clock), `taipeiInit.goc` (open and close, the application class, the
shuffle of the types) and `util.goc` (the seconds as a time in a text
object).  `taipei32.gp` has the parameters (the 16-bit build keeps
`tiles.gp`); `taipeiInt.goh` has the classes and constants of
`taipei.def`.  `taipei.ui` goes through `uic -g` with the board and
the 42 tile bitmaps of `taipeiBitmap.ui`.

- **BoardInfo** (`taipeiConfig.ui`: a chunk array of 144
  `BoardConfigBlock`s in `DataResource`) is C data: `taipeiBoard.goh`,
  made once by `Port32/tools/taipeiboard.awk` and handed to uic as a chunk
  of its own (`CHUNKS BoardInfo`).  `TaipeiRandomizeIndexArray` shuffles the
  types in the resource, as the asm did.
- **Bitmaps**: the chunks of `BitmapResource` come out of uic as bytes
  (a `Bitmap` header and the PackBits data).  The type-to-bitmap table is
  made at the call (the optrs of a static table would hold unrelocated
  handles, section 6).
- **Children**: `ObjCompProcessChildren` with a callback in C finds the last
  child under the point (the tile on top); the tiles are made with
  `ObjInstantiate` in the content's block and added `CCO_FIRST` as in the
  asm, the last index first.  `VisSendToChildren`, `VisFindParent` take the
  place of `VisSendToChildren` and `VisCallParent` of the asm.
- **Messages with registers**: `MSG_TAIPEI_TILE_SET_INFO` took a
  `BoardConfigBlock` on the stack and takes its fields as parameters;
  `MSG_TAIPEI_CONTENT_ONE_TILE_SELECTED` takes the tile's chunk handle
  and type (`cx`, `dx`).
- **Test**: `app.taipei` (`test_taipei.c`, own driver `taitest`): it plays
  the game and compares it with a model of its own (the board and the
  places of the tiles, the types, which tiles are free, the tile on top
  at a click, a pair also of two seasons or two flowers, undo with a
  tile selected, the hint's flash and its revert, the clock, no-cheat and
  cheat, the same game and a new one, a game won by cheating, the box
  and its New Game).  The deal is random: the test deals again until it
  has free tiles that make a pair and free tiles that do not.
- **Munch**: its levels (`MUNCHDAT.000/LEVEL_DA.000`) are installed as
  `USERDATA/MunchData/Level.dat`, where the game opens them
  (`FileSetCurrentPath(SP_USER_DATA, "MunchData")`); `app.breadbox.munch`
  has them in its run tree.

## 13cv. Access point library (`Library/AccPnt`)

- **Files**: one `.goc` per `.asm` (`accpntUtils`, `accpntApi`,
  `accpntCApi`, `accpntControl`, `accpntList`, `accpntManager`),
  `accpntInt.goh`, `accpnt.ui` unchanged through `uic -g`
  (`accpntUIClasses.goh`), `accpnt32.gp` with the entry numbers of
  `accpnt.gp` (register-only asm entries are `skip`, the C stubs
  `ACCESSPOINTX` aliases).  The edit triggers of the asm (`_EDIT_ENABLE`
  is FALSE there) are not ported.
- **Database**: the init file, as in the 16-bit library: category
  `accpnt` (`contents`: one section `IIIITTTT` per entry, id and type;
  `prevID`; `contents.disabled`; `active<type>`; the dialing options) and
  `accessPointIIII` per entry.  Changes are announced on GCN list
  `GCNSLT_ACCESS_POINT_CHANGE` (`GWNT_ACCESS_POINT_CHANGE`).
- **Standard properties** are small integers passed as the property
  "pointer" (`APSP_*`, plus `APSP_AUTOMATIC`).  A real string may lie
  below 64K on dos32 (DJGPP programs load low), so only values below
  0x100 (and 0x4000..0x40ff) count as standard.
- **Return values**: `Boolean` is a byte; callers that declare an `int`
  return see garbage in the upper bits on i386 (the test types them
  `unsigned char`).
- **Controller**: `AccessPointControlClass` (a GenControl with the list
  `AccessList`, an ID map chunk array `AccessPointIDMap`; selection kept
  in `ATTR_ACCESS_POINT_CONTROL_SELECTION`) follows the change notices;
  `MSG_ACCESS_POINT_CONTROL_UPDATE_SELECTION` takes the selection count
  in `bp` (added to `CInclude/accpnt.goh`).
- **Tests**: `library.accpnt` (database, API, locks, dialing options,
  phone strings, persistence) and `library.accpnt.ui` (the controller in
  an application: type, selecting, new and deleted points); green on
  amd64, i686, arm64, armhf and djgpp.

## 13cw. Network utilities library (`Library/NetUtils`)

- **Files**: `hugelmem.goc`, `queue.goc`, `random.goc`, `address.goc`,
  `netutilsManager.goc`, `netutils32.h` (the C interface for the socket
  library and the network drivers), `hugelmemInt.h`, `netutils32.gp`
  with the entry numbers of `netutils.gp`.  The register entries of
  `hugelmemC.asm` and the EC checks (`hugelmemEC.asm`, `queueEC.asm`) are
  not needed in C; the native entries and the upper-case C stubs are the
  same C functions.  The queue routines have no C stubs in the asm: their
  C form (optr of the queue, `NULL` plus a `QueueErrors` value instead of
  the carry flag) is defined by `netutils32.h`.
- **HugeLMem**: as the asm (map block with the table of data blocks, a
  data block is skipped while it is locked, the map is `MemPLock`ed,
  waiting for free space with a timeout, the callbacks when half of the
  empty blocks go back, destroying with chunks left marks it and the last
  `HugeLMemFree` destroys it).  `HugeLMemWaitFreeSpace` takes a C
  function pointer.
- **Queues**: ring buffer in a chunk, doubling with `RESIZE_QUEUE` up to
  the maximum length, halving while a quarter is at least the initial
  length.
- **Random**: the 16-bit generator of the asm bit for bit (a seed of 0
  would stay 0: the seed is made 1).
- **Test**: `library.netutils` (green on amd64, i686, arm64, armhf,
  djgpp).

## 13cx. Socket library and loopback driver (`Library/Socket`, `Driver/Socket/Loopback`)

Stage 1 of the network stack: datagram sockets over the loopback driver.

- **Files**: one C file for each asm file of the library
  (`socketManager`, `socketMisc`, `socketControl`, `socketLink`,
  `socketLoad`, `socketPacket`, `socketStrategy`, `socketConnection`,
  `socketApi`, `socketCApi`, `socketError`, all `.goc`), `socketInt.goh`
  (what they share), `socket32.gp` with the entry numbers of `socket.gp`
  (the register-only entries `SocketGetSocketOption`,
  `SocketSetSocketOption`, `DomainNameToIniCat`, `DomainNameDone` are
  skipped; the C stubs are the C routines under their upper-case entries).
  The driver: `loopback.c`, `loopbackUtil.c`, `loopbackManager.c`,
  `loopbackInt.h`, `loopback32.gp` (protocol 7.2).
- **State**: C structures instead of the asm's LMem chunk arrays (no file
  has that layout): a table of sockets (a `Socket` is the index), lists of
  ports and domains; the flows, the locking and the driver interface are
  those of the asm.  The packets are HugeLMem chunks of `netutils` with
  the headers of the asm (`CInclude/Internal/socketDr.h`, now packed to
  the DOS16 sizes: `MbufHeader` 8, `DatagramHeader` 14).  The control
  lock is one binary semaphore, released before every call into a driver
  and every wait, as the asm releases its reader/writer lock.
- **Driver interface** (`CInclude/Internal/socketDr.h`): a socket driver
  is a C driver (`Boolean strategy(word, DriverRegs *)`, ABI 7.2) with
  the register use of `socketDr.def`: `DR_SOCKET_*` and `SCO_*` have the
  numbers of the `.def` files; the client strategy the library hands the
  driver is in `DR_farPtr`, packets are an handle in `DR_dx` and a chunk
  in `DR_bp` (`SCO_RECEIVE_PACKET`: `DR_cx` and `DR_dx`); a packet that
  no socket takes is freed by the library and the sender gets no error.
  `SocketDriverInfoStruct` is the driver table.
- **Loading**: `[socket] domains`, `[<domain>] driver` (a file in
  `SP_SYSTEM/socket`) and `driverType` (0 data, 1 link, default link); a
  domain with no user is closed after `[socket] driverCloseDelay`
  seconds by a thread (`RemoveDomainThread`) and loaded again on the next
  use.
- **Datagrams**: bind (a port in use, bound twice, in a domain, implicit
  ports from `[socket] minImplicitPort`/`maxImplicitPort`), send with an
  address or to the connected address, receive with the sender's address,
  timeouts in ticks, truncation, peek, interrupt from another thread,
  close; both driver types (a link driver's packets carry a
  `LinkDataPacket`).
- **Sequenced sockets (stage 2a)**: streams and sequenced packets over a
  link driver (connection control packets `CCO_OPEN/ACCEPT/BEGIN/REFUSE/
  CLOSE/CANCEL` in `LPT_CONNECTION_CONTROL` link packets, link reference
  counts, `SocketCloseLink` on a thread) and over a data driver
  (`ALLOC_CONNECTION`, `DATA_CONNECT_REQUEST`, `SCO_CONNECT_*`,
  `DISCONNECT_REQUEST`, attach/reject): listen, check listen, accept,
  connect (from any thread), names, send, receive (a stream joins, a
  packet does not), peek, options, check ready, close send, close
  (linger), reset, interrupt.  Urgent data is coded but cannot be tested
  with the loopback driver (it never issues `SCO_RECEIVE_URGENT_DATA`).
- **Load on message (stage 2b)**: `SocketAddLoadOnMsg[InDomain]` /
  `SocketRemoveLoadOnMsg[InDomain]` keep a `LoadRequest` at the port (with
  its listen queue) and the string of the DOS16 format under `[socket]
  LoadOnMsg` (24 hex digits: port, domain size, disk size, path size, load
  type, each little endian; the domain; the hex of `DiskSave`; the path);
  the library reads the key when it starts (`UserDiskRestore`).  A
  connection to a port nobody listens at starts the program
  (`GeodeLoad` below `\` of the disk, or `UserLoadApplication`) with the
  control lock let go; a link driver's connection is refused when that
  fails, a data driver's waits in the queue.
- **Domain and medium queries (stage 2b)**: `SocketGetDomains`
  (`[socket] domains`), `GetDomainMedia`, `GetAddressMedium`,
  `CheckMediumConnection`, `GetMediumAddress`, `GetAddressController`,
  `GetAddressSize`, `Resolve`, `CreateResolvedAddress`, `OpenDomainMedium`,
  `CloseDomainMedium`, `SetMediumBusy`, `InterruptResolve`,
  `ResolveLinkLevelAddress`, through `DR_SOCKET_GET_INFO` and the other
  driver functions of `socketDr.def` (registers as in `socketApi.goc`; the
  size of a resolved address is in `DR_cx`, the buffer size in `DR_ax`).
  The loopback's `DR_SOCKET_RESOLVE_ADDR` now returns the address size (the
  asm's `rep movsb` left 0 there, so a resolved address was 0 bytes long).
- **Interim stubs** (`SE_NOT_IMPLEMENTED`, "Port32: no X yet"): the
  loopback address and preference controllers (stage 2c: a driver with
  GenControl classes needs the UI of a driver geode; the asm never
  offered the address controller (`if 0`), the preference controller is a
  glyph "There is no preference for loopback driver"; `SGIT_PREF_CTRL`
  returns NULL, the preferences application is not ported yet).
- **Deviations (stage 2a)**: closing sockets and links are freed when
  both directions are closed (the asm leaked them); the loopback data
  path works (`ALLOC_CONNECTION` supported, remote handles set,
  `SCO_CONNECT_CONFIRMED` sent, `RESET_REQUEST` tells the peer, a half
  close that finds the other direction closed tells both ends) where the
  asm never got that far; `SocketCheckReady`/`CheckListen`/`Accept` return
  0 with `ThreadSetError` on errors as the asm's C stubs; name queries on
  datagram sockets give `SE_SOCKET_NOT_CONNECTED`.  Library memory uses
  `_Malloc`/`_Free` with the library's own geode (a driver thread frees
  blocks of sockets; `free()` would use the current process).
- **Deviations**: no `GeodeRequestSpace` for the queues (nothing swaps),
  no reference of the library for each driver; a datagram socket bound
  implicitly does not count as an active socket of its port (the asm
  leaked the port).
- **Test**: `library.socket` (green on amd64, i686, arm64, armhf, djgpp):
  datagrams, streams and sequenced packets, refused/reset connections with
  the data driver, then after the close delay the same with the link driver.

Timers: the ID of a continual timer is always 0, as in the 16-bit kernel
(`TimerStart` returns 0 in `*id`, `TimerStop(h, 0)` finds it).  Taipei's
clock once never stopped (the port gave every timer a unique ID), and fired
into unloaded code after the quit: a triple fault on dos32, depending on timing.

## 13cy. Sokoban, stage 1 (`Appl/Games/Sokoban`)

C port beside the asm (`sokoban*.goc`, `sokobanInt.goh`, `sokoban32.gp`,
uic of the unchanged `sokoban.ui`).  Stage 1 is the game itself: the 90
levels (screen chunks read through run-time optr tables), the man's steps
and pushes with the walking animation, shift/control long moves, mouse
walk-to (a BFS in place of the asm's recursive `FindTarget`, same step
map), undo, save/restore position, level advance and replay, the video
modes by DisplayScheme, the background colour and sound options (saved in
the ini file).  `sokoban.ui` got `#ifndef` around its feature `#define`s so
the port can switch features off from CMake; the port builds without
`LEVEL_EDITOR`, `EXTERNAL_LEVELS`, `HIGH_SCORES`, `PLAY_SOUNDS`,
`DOCUMENT_CONTROL`.  The 96 bitmaps come from `sokobanBitmap.asm` through
`Port32/tools/sokobitmaps.awk`.

Not yet ported (later stages, asm untouched): `sokobanDocument.asm`
(saved games, document control), `sokobanEditor.asm`, `sokobanScores.asm`,
`sokobanSounds.asm`, `sokobanLevels.asm` (external levels).

Test `app.sokoban` (`Port32/Tests/Appl/test_sokoban.c`, driver
`Geode/sokotest.goc`): level 1 against the text of its screen, 300 random
steps, a push and its undo, position save/restore, the keys, long moves,
the mouse, a level finished and the next one begun, quit; a model of the
game of its own.  Green on amd64 and djgpp.

Sokoban stage 2, the sounds (`sokobanSounds.goc`, `PLAY_SOUNDS=1`): the
songs of `sokobanSounds.asm` as note buffers (`SoundAllocMusic`, one voice;
the duration macros of `sound.h` are not parenthesised, so every duration is),
played at the start, for a saved bag and for a finished level, the option
Sound On/Off/Use System Default (Use System Default reads `[ui] sound`).  The
features are one list in `CMakeLists.txt` (`sokoFeatures`) that goes to uic
and goc; `sokobanInt.goh` defaults them to 1 for builds that give none.
`app.sokoban` step 9 checks that the selector shows the game's option and
that Off and On applied reach it (`GEOS_AUDIO=null`).  The high-score song
is under `HIGH_SCORES`.  Order of the rest: the scores need the user name
from the game file's VM map block, so the document stage (`OpenAndInitGameFile`,
`SaveGameToFile`, document control) comes first, then scores, editor,
external levels.

## 13cz. CD-ROM library and CD Player (`Library/CDRom`, `Appl/Calendar/CDPlayer`)

`cdrom.geo` (`cdrom32.gp`, C in `Library/CDRom/cdextensions.c` beside the asm)
is the MSCDEX interface: `CInclude/cdrom.h` is the C view of
`Include/cdrom.def` (packed request structs, the `CDxxx(drive, ...)` request
functions returning the request status word, `Int2f`, `CDGetDriveNumbers` ...,
`ConvertRedBookToAbsolute`).

- On dos32 the library owns a 4 KB conventional-memory block
  (`ghal_dos_mem_alloc`, allocated on `LCT_ATTACH`, freed on `LCT_DETACH`)
  holding the request header (offset 0) and the IOCTL control block (offset
  64). Every call is `ghal_dos_int(0x2f, ...)` with AH=15h under
  `ghal_hostlock_enter/leave`; no hardware backend in GHAL.
- Elsewhere there is no MSCDEX: the INT 2Fh calls return `CD_NOT_INSTALLED`
  (drive count 0, version 0), the request functions return
  `CDS_ERROR | DRIVE_NOT_READY`.
- New export `CDPlayTrack(drive, startTrack, endTrack)` (end exclusive,
  to the lead-out past the last track): the 16-bit `cdrom.gp` never exported
  it, but the CD Player calls it.

`cdplay.geo` is a full C port of `cdplayer.asm` (`cdplayer.goc`, UI classes in
`cdplayerInt.goh`): track buttons 1-10 with +10/-10, play, pause (a stop of a
playing drive pauses, a second pause resumes), next/previous, forward/back by
ten seconds, stop (shows the disk length), eject, the track/disk time button,
a timer (continual, 50 ticks) polling the Q channel. Differences from the
asm, all because the asm was broken or incomplete: `TimeDisplay` is a
`GenText` in `cdplayer.ui` again (the asm sends text to it but the .ui had it
commented out), `ChangeMonikerToNumber` really writes the numbers into the
buttons, `MakeTime` no longer hands over an unset buffer, a drive without a
Q channel only gets its head location read.

Tests: `library.cdrom` (no MSCDEX behaviour everywhere; the whole API on
dos32 against `Port32/Tests/Common/fakemscdex.c`, a fake INT 2Fh handler
behind a GHAL real-mode callback, a drive D: with an audio disk of six
tracks), `app.cdplayer` (driver geode `cdptest`: buttons, list, time button,
eject and re-insert, data disk dialog; on other hosts the "no MSCDEX"
notification). Nothing touches a real drive.

## 13da. Resolver library (`Library/Resolver`)

DNS resolver in C beside the asm, one C file for each asm file:
`resolver.goc`, `resolverActions.goc`, `resolverCache.goc`,
`resolverComm.goc`, `resolverEvents.goc`, `resolverUtils.goc`,
`resolverCApi.goc`, `resolverManager.goc`; `resolverInt.goh` has what they
share (`resolverInt.def` and the globals of `resolver.asm`), `resolver32.gp`
has the entry numbers of `resolver.gp` (`ResolverGetHostByName` and
`ResolverGetHostInfo` are `skip`ped, as in the asm).

- **State**: C structures (`malloc`) for the request tree, the cache tree,
  the name server lists and the answers where the asm uses LMem blocks and
  chunk arrays; the packets are RFC 1035 messages sent through the socket
  library (datagrams, port 53; the library's own port `RESOLVER_PORT`).  One
  lock (`resLock`) is held by whoever touches the trees or an answer (the asm
  has the exclusive lock of the answer block and the "valid id" mask).
- **Threads**: an event thread and a server thread, as the asm.  The asm's
  routine timers (they run at interrupt time, where `malloc` is not allowed)
  are deadlines the event thread checks every `RESOLVER_POLL_INTERVAL` (30)
  ticks.  This is a deliberate difference.
- **Cache file**: `rescache` in `PRIVDATA`, the nodes and their records as
  the asm wrote them (same format, same rules: how many days a record lives,
  which records go first); the library reads it again when it starts.
- **INI**: `[resolver] detachDelay` (seconds until the library detaches
  itself when idle, default 3 hours as the asm).  The key does not exist in
  the original; the test needs a short delay.  DNS servers come from the
  `[resolver]` category and the DHCP lists (`ResolverAddDhcpDnsServers`).
- **`ResolverExit`** (`LCT_DETACH`) waits for the two threads to end.  This
  needed a kernel change (13dp): `GeodeFreeLow` no longer holds the geode
  lock while the library's exit runs, because a thread's end takes it.
- **Test**: `library.resolver` (`Port32/Tests/Library/test_resolver.c`, test
  driver `Port32/Tests/Geode/dnsdrv.c`: a datagram driver with an openable
  medium, as the loopback driver refuses `DR_SOCKET_MEDIUM_CONNECT_REQUEST`
  like the asm; a fake DNS server thread on port 53, DNS servers from the DHCP
  list): query and answer, cache hit, CNAME with an address in the answer,
  `nx` gives `RE_HOST_NOT_AVAILABLE`, no server gives `RE_TEMPORARY`, clear
  the cache, end the library right away (no detach timer) and start it again
  with the cache from the file.
  Green on amd64 and djgpp; not built or run on i686, arm64 and armhf (no
  geode targets there).

### 13db. TCP/IP socket driver (Driver/Socket/TCPIP, tcpip.geo)

Stage 1 of the C port of `tcpip.drvr`: the driver interface, the link table,
IP, UDP, ICMP and raw IP.  TCP, DHCP and the address controller follow.

- **Driver interface**: `TcpipStrategy(function, DriverRegs *)` with the
  registers of the `.def` files as `DriverRegs` fields, the carry flag as the
  `Boolean` result (TRUE = error).  The driver table (`tcpipManager.c`) has
  the preference bits TYPE|ADDRESS|SUBLAYER|MAX_PKT and
  `TcpipClientStrategy` for the link drivers.  The raw-IP send is the
  function code `0x8000` (the asm used the carry flag and `di`).
- **Domains**: "tcpip" (data client, `SDT_DATA`) and "tcpip_geos" (the link
  domain of a link driver).  The socket library is loaded with
  `GeodeUseLibrary` when a packet arrives for a domain nobody registered.
- **Thread**: the driver's thread (`ThreadCreate`, no process class) takes
  the messages of `TcpipMessage` from a mailbox (`TcpipSendMsg`; called on the
  thread itself it runs inline).  The 30-tick timeout is the thread's wait
  deadline.  The thread is destroyed at unregister, not in `DR_EXIT`
  (the geode lock is held while `GeodeFreeLibrary` runs).
- **Heap**: geodes have no C library; `Alloc`/`ReAlloc`/`Free` are
  `_Malloc(n, GeodeGetCodeProcessHandle(), 1)` etc.
- **Data model**: HugeLMem buffers as in the asm (`MbufHeader`, 8 bytes),
  the input queue is a list in the driver state (not an LMem queue), the link
  table a malloc'd array (loopback entry 0, main link 1).
- **IP structures under `GEOS_PORT32`**: `ipovly` keeps its 20 bytes
  (`ih_next`/`ih_prev` are 32-bit placeholders).  The reassembly queue is out
  of line: `ipq` has a ring of `ipasfrag` records (`ipf_data` points at the
  header in the locked buffer); `IpReassemble(ip, fp, buffer, mff,
  &newBuffer)` copies the fragments (`ipf_skip` for overlapped front bytes).
- **Resolving**: a dotted address is parsed in C (`IPParseDecimalAddr`),
  other names go to `ResolverResolveAddress` (13da, access id 0).
- **TCP** (stage 2): `tcpInput.c`, `tcpOutput.c`, `tcpUtils.c` are the
  original BSD stack with `GEOS_PORT32` sections where the 16-bit code
  threads pointers through the headers: `struct tcpcb` keeps its
  reassembly head as `byte seg_head[sizeof(void*)]` (the TCB is a HugeLMem
  chunk, only 4-byte aligned, so no pointer fields), the reassembly queue
  is out-of-line `TcpSeg` records (`next/prev/seq/len/flags/buf`), with
  `MERGE_TCP_SEGMENTS` merging neighbours through `TcpipDupDataBuffer`.
  `tcpiphdr` is 40 bytes (the `ih_next/ih_prev` overlay is two dwords).
- **Connections** (`tcpipSocket.c`): a malloc'd list of `TcpSocket` under one
  semaphore (`Tcpip.sockLock`; the asm used the info block's locks).  The
  handle is a nonzero word of its own (0 means "no connection" in
  `TcpInput`).  The list lock is never held while the client's strategy is
  called or a message goes to the driver thread.  Output queue and (link
  connections) input queue are lists of HugeLMem buffers; a link
  connection (local port 0xdead) prefixes each packet with its 2-byte
  little-endian size.  `tcpipEntry.c` has the connection functions
  (ALLOC_CONNECTION, LINK/DATA_CONNECT_REQUEST, DISCONNECT, SEND_DATA with
  the wait for queue room, STOP_*, RESET, ATTACH, REJECT, SET/GET_OPTION);
  `tcpipProc.c` the thread's TCP messages and `[tcpip]` protocol settings
  (maxTTL, defaultMSS, maxWin, minRexmt, maxRexmt, maxIdle, maxProbes,
  compatBSD42, rtt, rttShift, rttvarShift).
- **Not yet**: DHCP; `SGIT_ADDR_CTRL` answers "none"; the GCN access-point
  netmask notification; a test with a dropped segment (the loopback link
  has no loss; it needs a lossy test link driver).
- **Test**: `library.tcpip` (`Port32/Tests/Library/test_tcpip.c`): UDP over
  the loopback link (short and 3000-byte datagrams, order, an unbound
  port), address size, resolving, media list; streams and sequenced packets:
  connect from a thread, accept, data both ways, a 30000-byte transfer
  larger than the windows, half close, full close, a refused connect.
  Green on amd64 and djgpp.

## 13dc. Solitaire (`Appl/Games/Solitaire`)

Klondike in C beside the asm, one file for each asm file: `solitaire.goc`
(`solitaire.asm`: the process, the init-file options of `[klondike]`, the
three note sounds, the class declarations and the `@extern method` list),
`solitaireGame.goc` (`solitaireGame.asm`: SolitaireClass, the game: deal,
scoring, timer and countdown, undo, auto finish, the winner, the options
with their "end this game?" box), `solitaireHand.goc` (the hand),
`solitaireTalon.goc` (the talon).  The classes of `solitaire.def` are in
`solitaireInt.goh` (instance data in the order of the .ui components);
the UI is `solitaire.ui` as it is (uic -g, with `cards.uih`).
`solitaire32.gp` has the parameters (`library cards wav sound ansic`); the
16-bit build keeps `solitaire.gp`.

- The decks are the children of the game in the .ui's order: hand 0,
  talon 1, foundations 2-5, tableau 6-12.
- The library's `MSG_GAME_MARK_ACCEPTORS` calls `MSG_GAME_UNMARK_ACCEPTORS`
  before the drag is registered, so the asm's pass of the dragged deck in
  `cx:dx` is a static in `solitaireGame.goc` set by the override of
  `MSG_GAME_MARK_ACCEPTORS`.  `MSG_GAME_SETUP_GEOMETRY` gets the spacings
  as its two arguments (named `cardWidth`, `cardHeight` there).
- New internal messages: `MSG_SOLITAIRE_QUERY_ICONIFIED` (the asm tested
  the application's state in line) and `MSG_SOLITAIRE_DECK_RESET_WANTS_DRAG`.
- `UserDoDialog` in the game's thread dispatches the thread's own queue, so
  a test must `@send` what leads to the box and answer by pressing the box's
  trigger of the command (`ATTR_GEN_TRIGGER_INTERACTION_COMMAND` IC_YES);
  `MSG_GEN_GUP_INTERACTION_COMMAND` on the box does not end it.
- Deliberate deviation: `MSG_GAME_SAVE_STATE`/`RESTORE_STATE` call the
  superclass first (the asm did not; the cards' own state is the
  library's).
- Test `app.solitaire` (`Port32/Tests/Appl/test_solitaire.c`, driver
  `Geode/soltest.goc`): deal and counts, geometry, hand, flush and undo,
  an ace to the foundation (+10, no flip of the card under it; the click on
  it flips for +5), undo, the options, the confirm boxes (No and Yes),
  Vegas, minimum, countdown and out of time, the standard timed game, auto
  finish, the win and the new game, saving the options, quit.  `SOL_SHOT`
  writes PPM shots.
- The Yes answer of the confirm box works (the response is IC_YES, 6; the
  trigger sends IC_INTERACTION_COMPLETE, IC_DISMISS and then its command,
  the response is the command that reaches `OLDialogWin` with the
  UserDoDialog structure still set).  The earlier "does not redeal" was the
  test: `POLL(12, V(0))` read the stale answer of step 10 before it ever
  ran the driver step, and the auto-finish step popped only 6 of the 7
  tableau elements.  All 27 steps are in the test now.

## 13dd. Hearts (`Appl/Games/Hearts`)

`hearts.app` in C beside the asm, one `.goc` per asm file (`hearts.goc` for
`hearts.asm` and `heartsSound.asm`, `heartsHand.goc`, `heartsGame.goc`,
`heartsDeck.goc`), `heartsInt.goh` for the classes and `.def` constants,
`hearts32.gp` for the parameters (the 16-bit build keeps `hearts.gp`), the UI
from `hearts.ui` through `uic -g` (`heartsUIClasses.goh`).  Built on the
cards library like Solitaire (13dc).

- The AI follows the asm exactly (passing, void suits, strategic card
  values, shooting the moon, the take-trick logic), quirks included:
  `DrawScore` ignores its colour parameter; `SetPlayersData` uses the take
  card attribute unmasked when no card was played yet; `GetPlayersScore`
  nonzero = max; `GameOver` lost = any computer score below mine; `TakeTrick`
  returns without `PLAY_CARD` at `MAXIMUM_ABSOLUTE_POINTS`.  The computers'
  passing is seeded from `TimerGetCount`, so a run is not repeatable.
- `WAV_SOUND` is 0 in the asm: only the standard sounds are ported.
- `MSG_VIS_FIND_CHILD` with cx = 0 and dx = n is the "nth child" form in
  the kernel; the port uses `MSG_VIS_FIND_CHILD_AT_POSITION`.
- Deviations that follow the goc rules: `HeartsShootStyle` has no
  `HSS_currentInfo` (the .ui never sets it, a three byte initializer of
  two values warns); its one bit (`HSI_PREVENTING_SHOOT`) is
  `HDA_PREVENTING_SHOOT` of the deck attributes.  `MSG_HEARTS_GAME_SET_TRICK_DATA`
  passes the four cards as two words (goc takes three registers at most).
  The card query of the parent is `MSG_VIS_P32_VUP_QUERY`
  (`Internal/specC.goh`) sent to `HeartsPlayingTable`.
- The blocking `UserDoDialog` boxes (`HeartsExplaining` in `EXPLAIN`,
  `HeartsHumanShotMoon`) are not driven by the test (`TODO`: answer them
  as in 13dc).
- Test `app.hearts` (`Port32/Tests/Appl/test_hearts.c`, driver
  `Geode/heartest.goc`), amd64 and djgpp: up (13 cards in each of four
  hands, pass trigger shown), three cards selected to pass, the pass
  (the computers pass too), the computers play until the human's turn, the
  human plays the first legal card (`TEST_SUIT_CONDITION`), a trick runs
  to its end, a new game, quit.  `HRT_SHOT` writes PPM shots.

## 13de. TCP/IP over a link driver, ftplib (`Library/Breadbox/ftplib`)

`library.tcplink` (`Tests/Library/test_tcplink.c`) runs the TCP/IP driver
over a link driver (`Tests/Geode/lnkdrv.c`, `SDT_LINK`) that mirrors every
IP packet back with the two IP addresses swapped, so a connection to
10.0.0.2 meets a listener of its own.  The test calls its control function
(`LNK_CONTROL`, 0x100, through the strategy routine): MTU (read when the
link opens), drop the next TCP data segments, drop chosen fragments of the
next fragmented packet, deliver two packets in reverse order, a delay.
Covered on amd64, i686, arm64, armhf and djgpp: fragmentation of a
3000 byte datagram at an MTU of 576 and its reassembly, reassembly with the
first two fragments reversed, a lost fragment (no datagram, the next one
whole), and TCP retransmission (two data segments lost, a delayed link).
What this found in the port:

* a link driver registers with `cx` = `(sizeof(SequencedHeader) << 8) |
  sizeof(DatagramHeader)`; the driver reserves that many bytes in front
  of the IP header (`TcpipAllocDataBuffer`: `MH_dataOffset`).  With less
  the fragment buffers' headers overwrote their own `MbufHeader`.
* the reserved bytes are rounded up to a multiple of four: the C
  structures of IP/UDP/TCP are not packed, and a header at a 2 mod 4
  address is a bus error on armhf (`UdpInput`, `save_ip = *iphdr`).
* the address of a datagram (link size, link address, IP address) puts the
  IP address at any byte offset: `GetAddrDword` (ip.h) reads it with
  `memcpy` (rawIp.c, udp.c).
* a datagram does not open the link (`SocketOpenDomainMedium` does; a link
  that was idle may have closed again); `LinkSendData` answers
  `SDE_DESTINATION_UNREACHABLE`, as the asm.
* the MTU of a link is read once, when the link opens.

ftplib (`Library/Breadbox/ftplib`, one 1954 line `FTP.goc`) builds from the
original source: `SocketSend` had its flags and address swapped, a
`&command` was passed for `command`, the `#pragma argsused` is for Watcom.
`CInclude/sockmisc.h`: the TCP address structures (`TcpAccPntExtendedAddress`,
`TcpAccPntResolvedAddress`, `TcpOnlyResolvedAddress`,
`TcpNonAccPntExtendedAddress`) are the wire form of the address and are
`GEOS_PACKED` now (the access point form has a byte before a word).
`library.ftplib` (`Tests/Library/test_ftplib.c`, process geode
`Tests/Geode/ftptest.goc` with an `FtpClass` object): the test runs a small
FTP server on the loopback (control port 2121; passive data connections
on 2200, accepted at once by a thread of its own because a GEOS connect
waits for the accept).  The geode logs in, `PWD`, `CWD`, `MKD`, downloads a
file (300 bytes, same sum), lists a directory, uploads a file, renames and
deletes, and closes; the library always uses `PASV` (the `PORT` code is
commented out in the original).  A link address of size 3 makes the driver
call its link driver's `DR_SOCKET_RESOLVE_ADDR`, so the test configures
`lnkdrv` as `[tcpip] link` (it returns the link address as it is).  The
library cuts `:port` off the host name in place: the string must be
writable.  amd64, i686, arm64, armhf, djgpp.

## 13dk. Interface Gadgets: TimeInput, DateInput, DateSelector, Timer (`Library/Gadgets`)

C ports of `uiTimeInput.asm`, `uiDateInput.asm`, `uiDateSelector.asm` and
`uiTimer.asm` (one `.goc` per asm file) and of their `.ui` files, which
uic -g now writes into `gadgetsObjs` (`UI/uiManager.ui`; the 16-bit build
is unchanged: the `GADGETS_SKIP_x` macros are undefined there).
`uiStopwatch` is `if 0` in the original ("no longer used") and is not ported.
`uiBatteryIndicator` is still asm only.

- Build info tables (child list, features list) are filled in at run time in
  `MSG_GEN_CONTROL_GET_INFO`; the child block comes from
  `TEMP_GEN_CONTROL_INSTANCE`, no child block means "nothing to do" as the
  asm's `ObjCallControlChild` did.
- Action messages carry the register parameters as a struct in message order
  (`TIME_INPUT_ACTION`: 3 bytes; `DATE_INPUT_ACTION`/`DATE_SELECTOR_ACTION`:
  year, month, day, day of week; `TIMER_ACTION`: one word) through
  `GadgetOutputActionRegs` / `GenControlSendToOutput`.
- goc takes no VisText vardata on a GenText: `ATTR_VIS_TEXT_DONT_BEEP_ON_INSERTION_ERROR`
  is `OMIT_VARDATA` in CMake and added with `ObjVarAddData` in GENERATE_UI.
- `uic -g` maps `BB_FALSE/BB_TRUE` and now `BW_FALSE/BW_TRUE` class defaults.
- Differences from the asm, deliberate: the weekday of dates set by
  `MSG_DATE_INPUT_SET_DATE` and by typed dates is computed (the asm stored a
  register); `DST_WEEK_YEAR` shows the year (the asm used a leftover register);
  the Timer measures the elapsed ticks in 32 bits. `IncrementMonth/Year` leave
  the weekday invalid, as in the asm.
- Test: `app.gadgtest` (`Port32/Tests/Geode/gadgtest.goc`), stages 5-9; the
  application's quit waits for the timed steps (`GadAppClass`).

## 13df. DHCP in the TCP/IP driver (`Driver/Socket/TCPIP/tcpipDhcp.goc`)

`tcpipDhcp.c` (the stage-1 stub) became `tcpipDhcp.goc`: the whole lease,
tested by `library.dhcp` (`Port32/Tests/Library/test_dhcp.c`) against a DHCP
server that `Port32/Tests/Geode/lnkdrv.c` plays on the mirror link
(control codes 8-11: server on, lease/T1/T2, behaviour flags, statistics).
Scenarios: lease with an ignored DISCOVER, an offered address that is in use
(DECLINE) and a refused REQUEST (NAK); renewal at T1; a lease that runs out
(the link closes); a NAK on renewal.

Differences from the asm, all deliberate:

- **Timers.** The asm used system timer events; the driver thread (it wakes
  every half second anyway) polls one deadline (`dhcpTimerDeadline`,
  `dhcpTimerPeriod`, `dhcpTimerMsg` in `TcpipState`) in
  `TcpipDhcpTimerCheck()`, called from `MSG_TCPIP_TIMEOUT_OCCURRED_ASM`.
  `TcpipDhcpStop()` clears it when the thread is destroyed.
- **The socket library is used through `GeodeUseLibrary("socket.geo")` and
  `ProcGetLibraryEntry`** (`SocketApi`), not through imports: the Port32
  loader does not resolve imports of a `noload` library, and the driver
  would fail to load.  Entry numbers come from `socket32.gp`.
- **The link is opened after the ACK** (`TcpipDhcpLinkOpened`); the asm has
  that call under `if 0`, so its link stayed "opening".  Errors close the
  link with `SDE_LINK_OPEN_FAILED` (`TcpipDhcpLinkClosed`).
- After a DECLINE a new DISCOVER goes out at once with the current xid; every
  DISCOVER carries the current cookie.  Options are stepped by their length
  (the asm's CopyServerID/router loop could run off the end).  The expire
  stage decrements the expire time (the asm decremented the rebind time).
- Socket address of the DHCP datagrams: link address of the main link
  (`TcpipDhcpLinkAddr`) + IP address, instead of a hand-built
  `TcpAccPntResolvedAddress`.
- Ini key `[tcpip] dhcpTimeout` (ticks) for the query timeout, for tests.
- The socket library: `SocketRecvLow` looks the socket up again after the
  wait (a socket closed by another thread meanwhile gave a fatal
  `NON_SEMAPHORE_PASSED_TO_SEM_ROUTINE`).

A test that expects a lease to run for seconds sets `[socket]
driverCloseDelay`: the socket library unloads an unused driver after that
delay, which ends the lease.

Not done yet: `AddrCtrl` (the address UI) and the PPP driver.

## 13dg. Sokoban, stage 3: document control and high scores (`Appl/Games/Sokoban`)

`sokobanDocument.goc` (after `sokobanDocument.asm`) and `sokobanScores.goc`
(after `sokobanScores.asm`) are ported; `DOCUMENT_CONTROL=1` and
`HIGH_SCORES=1` are on in `CMakeLists.txt`.  `LEVEL_EDITOR` and
`EXTERNAL_LEVELS` stay 0 (`sokobanEditor.asm`, `sokobanLevels.asm` not
ported yet).

- **Feature flags.**  `sokoFeatures` goes to uic (`DEFINITIONS`), to goc
  (`GOC_DEFINES`) and now also to `geos_geode(... DEFINITIONS ...)` for the
  C compile.  Before, a flag at 0 was seen as 1 by the C compile (the
  default in `sokobanInt.goh`).  `target_compile_definitions` on the geode
  target does not work on djgpp (a custom target).
- **Document control.**  The process is the output of the
  `GenDocumentGroup`.  Methods: `INITIALIZE_DOCUMENT_FILE`,
  `READ_CACHED_DATA_FROM_FILE`, `ATTACH_UI_TO_DOCUMENT`,
  `WRITE_CACHED_DATA_TO_FILE`, `DETACH_UI_FROM_DOCUMENT`,
  `PHYSICAL_SAVE_AS_FILE_HANDLE`, `SAVE_AS_COMPLETED`,
  `UPDATE_EARLIER_INCOMPATIBLE_DOCUMENT`, `GEN_PROCESS_INSTALL_TOKEN`; each
  one has to be listed as `@extern method` in `sokobanManager.goc`, or goc
  builds no table entry and it is never called.  Boolean methods return
  FALSE for success.
- **File layout.**  `SokobanMapBlock` is the DOS16 layout (packed, the
  `VMBlockHandle`s are words).  `InitializeGameFile` fills the *game* block
  (`SMB_map`) with the level-1 map; the saved-position block only gets
  allocated.  A level advance sends `MSG_GEN_DOCUMENT_UPDATE` to the
  document (an auto-save).  Moves and pushes call `DirtyTheSavedGame`.
- **High scores.**  `SokobanScore(level, moves, pushes)` =
  10,000 * level + (10,000 - 9,000 * moves / 8192) + (1,000 - 1,000 *
  pushes / 4096), moves capped at 8192, pushes at 4096 (exported: the
  test checks the formula).  `UpdateScoreList` makes the extra string
  "level/moves/pushes" and sends `MSG_HIGH_SCORE_ADD_SCORE` to
  `SokobanHighScoreControl` (a subclass of `HighScoreClass` of the `game`
  library: `library game` in `sokoban32.gp`), then `CongratsDialog` if it
  made the list.  The player's name comes from the map block
  (`SokobanHighScoreGetName` = `MSG_HIGH_SCORE_GET_NAME`), asked once with
  `EnterNameDialog` when a new game is made.  The list is written when
  the document is closed (`DETACH_UI_FROM_DOCUMENT`) with the stats of the
  last finished level.  `.ui`: the `creator = { <'SOKO'>, ...; }` of the
  16-bit file has a `;` that uic -g copies into the goc, so it is dropped.
- **Test** (`app.sokoban`, amd64, arm64, djgpp): New game through
  `INITIATE_NEW_DOC` and the name box (typed, OK); play; Save As to
  `DOCUMENT/SOKOSAVE`; close; open: level, counts, map, saved position
  and state as before; a level done: auto-save (polled: the doc is clean);
  close: the Congratulations box, OK; the score formula.
  The test clears `DOCUMENT` first: `VMO_CREATE_ONLY` on an existing file
  raises a modal overwrite dialog, which hangs a test.  Quit saves a
  dirty document first (a Save/Discard box would block).

## 13dh. Sokoban, stage 4: external levels (`Appl/Games/Sokoban/sokobanLevels.goc`)

`EXTERNAL_LEVELS=1`.  `LoadUserLevel(level, &map)` reads
`SP_DOCUMENT\Sokoban Levels\levelNNN.sok` (1..999): rows of map characters,
each ended by CR LF (the last one too), at most `MAX_ROWS` rows of
`MAX_COLUMNS` squares; `ParseMap` puts them in a `Map` (the rest grass) and
`ReadMapCommon` (now extern in `sokoban.goc`) makes the squares.  A bad
level or file raises a `UserStandardDialog` with the level number (the
messages of `sokobanStrings.ui` as C strings: that .ui is only included with
`LEVEL_EDITOR`).  `MSG_SOKOBAN_ADVANCE_LEVEL` returns a Boolean (carry,
TRUE = failed): with `SGS_EXTERNAL_LEVEL` it loads the file instead of an
internal screen (no score, no end of game) and restores the level on a
failure.  `MSG_SOKOBAN_PLAY_EXTERNAL_LEVEL` reads `ExternalLevelValue`
(`MSG_GEN_VALUE_GET_INTEGER_VALUE`; the dword `GET_VALUE` gives the
fraction in the low word), keeps the internal level, sets the flag and
advances; `PLAY_INTERNAL_LEVEL` goes back.  Test (`app.sokoban`, 5
targets): a file with a bag and a goal is played as level 3 (size, bag,
man, squares as the file), then the internal level 2 is back.

Not done in Sokoban: the level editor (`sokobanEditor.asm`, 1519 lines:
`SokobanSaveUserLevel`, `FillGrass`, `ValidateCounts` of
`sokobanLevels.asm` belong to it).  CWord and conview are not started.

### 13dk+. BatteryIndicatorClass (`Library/Gadgets/UI/uiBatteryIndicator.goc`)

Ported with the others. The power driver is found with
`GeodeGetDefaultDriver(GDDT_POWER_MANAGEMENT)` at each query (the asm kept
the strategy in the library entry) and asked with
`DriverCall(DR_POWER_GET_STATUS, PGST_BATTERY_CHARGE_PERCENT)`; no driver or an
error is an empty battery. The moniker is a gstring made with
`CreateGStringForVisualMoniker`/`CreateVisMonikerFromGString` (which ends the
gstring itself). Moniker size: vertical/horizontal as in the asm; the vertical
height includes the letter below the battery (the asm passed a register the
letter drawing may have clobbered). The long form draws the three boxes from
x/y 0 (the asm's start registers are not recoverable from the listing).
Test: `app.gadgtest` steps 10-11 (life in range after open, `SET_LIFE`, a
gstring moniker with a width).

## 13dl. A library or driver is not unloaded under its own thread (`Library/Kernel/Geodes/geodesLoad.c`)

`GeodeFreeLow` of a geode that is not a process, with threads (`GC_threadCount`),
called by a thread that belongs to that geode, does not unload it: it sets
`GC_freePending` (`GeodeCore`, kernelC.h) and returns.  `GeodeRemoveThread`
frees the geode when its last thread ends, in kernel code.  Without it the
thread returned into the code it had just unloaded: the socket library's
`RemoveDomainThread` closes the driver of an idle domain
(`CloseDomainDriver` -> `GeodeFreeDriver`); when that was the last reference
of the TCP/IP driver (the address controller's, `SACI_geode`), the unload
cascaded to `socket.geo`, the library the thread runs in, and the return
crashed.  The asm did not have the problem (a thread ended by `ThreadDestroy`,
which does not return).  Test: `app.ipactest` (the controller is freed with the
application, the driver goes after it, on all five configurations).

## 13di. Sokoban, stage 5: the level editor (`Appl/Games/Sokoban/sokobanEditor.goc`)

`LEVEL_EDITOR=1`.  `sokobanEditor.goc` (after `sokobanEditor.asm`) and the
rest of `sokobanLevels.goc` (`SokobanFindEmptyLevel`, `ValidateCounts`,
`FillGrass`, `SokobanMapToAscii`, `SaveUserLevel`) are ported.

- **Classes.**  `EditContentClass` (`VisContentClass`, `ECI_dirty`, the
  messages of `sokoban.def`) is in `sokobanInt.goh`, exported and listed in
  `sokobanManager.goc` like the others; `sokoban32.gp` has the resources
  `EditorInterface` and `SokobanStrings` (`sokobanStrings.ui` is only
  included with `LEVEL_EDITOR`; the errors of `sokobanLevels.goc` are C
  strings with the `\001` argument).  The dirty flag is a BooleanByte: TRUE
  is 0xff, tests compare with `!= 0`.
- **Tool buttons.**  The 16-bit monikers use `GSDrawBitmapOptr` on chunks
  of the `Bitmaps` resource, which the port does not have (its bitmaps are C
  data).  `Port32/tools/sokotools.awk` makes `Art/mkrSokobanTools.ui` from
  the C data of `sokobanBitmaps.goc`: the same bitmaps inline in the
  monikers (`GSDrawBitmap` with `Start/End` labels).  `sokobanEditor.ui`
  includes it under `SOKOBAN_PORT32` (in `sokoFeatures`) and keeps the
  16-bit macros otherwise.
- **The editor.**  `editorMap` is the editor's map (exported); a click or a
  drag with the button down puts the tool on the square (a wall of any shape
  is "a wall"); `EditContentUpdateRegion` keeps the bits of the walls that
  meet, moves the man (only one) and redraws what changed.  Create makes a
  level of the size of the two values, all floor, with the first free
  number (`SokobanFindEmptyLevel`); Edit loads a file (into a map of grass
  first: a smaller level over a bigger one); Save runs `ValidateCounts` (one
  man, as many bags as safe spots, at least one; all of M_data counts, also
  beyond the size: as the asm), `FillGrass` (floor the man cannot reach
  becomes grass, reachable grass floor; not closed: a box) and writes the
  rows with CR LF (`SOKOBAN_SQUARE_TYPE_CHARS`), making the folder if there
  is none.  `EditorPurge` asks "Save level being edited?" (Yes/No/Cancel) before the
  level is replaced and at quit (`MSG_META_QUIT_OBJECT`).  Resize fills the
  squares between the old and the new size with floor; the man's place is
  forgotten, and the walls at the cut cleaned, only if he is outside the new
  size (the asm does so: walls of a cut that keeps the man keep their bits).
  The state block of the application holds `editorMap`
  (`MSG_GEN_PROCESS_CLOSE_APPLICATION` / `OPEN_APPLICATION`).
- **Test** (`app.sokoban`, amd64, arm64, i686, armhf, djgpp): Create 7 x 5
  (size, no man, dirty, number 1, all floor), clicks make a wall round it, the
  man, a bag and a goal (wall bits at a corner, an edge and the far corner,
  man's place), Save (clean, counts, grass outside), the file read back by the
  host is exactly `#######`, `#@$.  #`, `#     #`, `#     #`, `#######` with
  CR LF, a damaged editor map is replaced by Edit Level 1, Resize to 9 x 6
  (new floor, dirty, man kept); the dirty flag is cleared before quit.
  The test clears `DOCUMENT\Sokoban Levels` first.
- **UI comparison.**  `sokoban.ui` (name box `EnterNameDialog`,
  `CongratsDialog`, the menus), `sokobanEditor.ui` and `sokobanStrings.ui`
  are the 16-bit sources, changed only by the `;` of the high-score creator
  and the tool buttons above; the dialogs are therefore the original ones.

## 13do. Html4Par on Port32 (`Library/Breadbox/Html4Par`, `CInclude/html4par.goh`) and ArabicWP (`Appl/Breadbox/ArabicWP`)

**The data word of the parser.**  `ParseHTMLFile`, `ParsePlainFile`,
`ParseAnyFile` and the getc callback (`ReadHTML_getc`) took a `dword`
that held a pointer, an optr or a file handle.  `HTMLParseData` is that
word: a `dword` in the 16-bit build, a `void *` with `GEOS_PORT32`.
`HTML_DATA(x)` makes one from a pointer or a handle, `HTML_DATA_VALUE(d)`
reads it back.  An optr is 64 bits even on dos32, so it does not fit a
pointer there (the first test on djgpp died with ILLEGAL_HANDLE): the
source `HFTT_SOURCE_OPTR` is given as `HTML_DATA_OPTR(var)`, the address
of an optr variable that lives during the call (the 16-bit build passes
the optr itself).  The callers in `Appl/Breadbox/BbxBrow/urlframe/
FRFETCH.goc` and `Library/Trans/Web/HtmlImpx/imptproc/imptproc.goc` use
these macros; both compile as before with the 16-bit `goc`.

**`word i; (int)i >= 0`.**  The countdown loops `for (i = n - 1; (int)i >=
0; i--)` over a `word` rely on a 16-bit int: with n = 0 the loop ran off
the array (the first tag, `<h1>`, in `ForceCloseStyle`).  They are
`(sword)i >= 0` now (23 places in htmlclas, htmlpars and wwwtools).

**Callbacks.**  With `GEOS_PORT32` the parser calls its getc, the image
MIME and tag handler functions directly (no fixed/movable code), which
also keeps GCC from warning about calls through an incompatible type.
`NamePoolIsDynamic` checks the pointer against the locked block (there are
no segments); `ATTR_GEN_TEXT_CHAR_ATTR` is `ChunkOf(@PasswordFont)` (a
`ChunkHandle`, not an optr).  The library's build options silence the
style warnings of the original only (unknown Borland pragmas, signed/
unsigned compares, empty `if` bodies, deliberate fall-through, `const`
passed on).  Test: `app.h4ptest` (`Port32/Tests/Geode/h4ptest.goc`) parses
a small document with a getc callback of its own, as an optr source, as a
file and a missing file, and reads the words (and no tags) back from the
transfer item (amd64, djgpp).

**ArabicWP.**  The fork of GeoWrite is built from GeoWrite's C files with
`ARABIC_WP` (Appl/GeoWrite/CMakeLists.txt gives the list as `GEOWRITE_GOC`)
and its own UI (the `.ui` files of the fork, `uic -g` with `arabUIClasses.goh`
as the prolog); `arabicwp32.gp` is `write32.gp` with the name, tokens
(`aWP1`, 16431), `library arabtool` and no `library spell`.  The code
differences are in GeoWrite as `ARABIC_WP` conditionals (goc's `@ifdef`
where an object that the fork lacks is named): ini category `awp`
(`awp0` at the introductory level; the asm's "arabicwp" is the .ui's),
no thesaurus or spell controls (the asm left the edit-features tuple
table without its end mark; here the text count control ends it),
the master page text right-to-left, the 18 point text style, the font
0x1FCC.  Test: `app.arabicwp` (the generic application test; amd64, djgpp).
Not tested: the Arabic search/replace controller's behaviour, the batch RTF
code (`uiSuperIC`, off as in GeoWrite) and `mainAbbrev` (not ported).

## 13dm. PPP, stage 1: the protocol core over a thin glue (`Driver/Socket/PPP`)

The PPP socket driver in C beside the asm (`CMakeLists.txt`, `ppp32.gp`;
the 16-bit build keeps `ppp.gp` and `local.mk`).  Stage 1 is the protocol
core and the frame layer: `fsm.goc`, `lcp.c`, `ipcp.c`, `pap.c`, `chap.c`,
`md5.c`, `ip.c`, `slcompress.c`, `data.c` and `ppp.goc` (framing, FCS,
escapes, timers).  Not yet: the serial driver, modem, PAD and ECI, the
address controller UI, compression (CCP), MS-CHAP (`chap_ms.c`, DES, MD4)
and the socket driver functions of `pppMain.asm`.

`pppGlue.h` is the layer that stands where `pppUtils.asm` and `pppMain.asm`
were: a `PppGlueOps` (write to the line, close the device, link opened,
link closed, deliver a datagram) that the owner sets with `PppGlueAttach`;
the owner feeds it bytes (`PPPProcessInput`) and one call of
`PPPHandleTimeout` per timer interval (half a second).  `pppGlue.c` has the
buffers (HugeLMem blocks, the `PppPacketHeader` of the asm: `MbufHeader`
and the optr), the password lookup (INI, category `ppp`) and the calls of
the core into the ops.  `pppEntry.c` is the driver table and a control hook
in the strategy (`PPP_CONTROL`, `PC_*` of `pppGlue.h`) that a test drives.

Changes to the original sources for a 64-bit host (all compile unchanged
for the 16-bit build):

- the sizes of values on the wire: `lcp.c` used `sizeof (long)` for the
  option length of a 32-bit value (8 on amd64/arm64): `CI_LONG_SIZE` 4,
  `CI_SHORT_SIZE` 2;
- `md5.c`: the word of MD5 is `MD5_UINT4`, `unsigned int` in the port (the
  digest of a CHAP response was wrong with an 8-byte long);
- `ProcCallFixedOrMovable_pascal(args..., fn)` calls the callback directly
  (`ppp.h`, `GEOS_PORT32`); `ppp.h` declares `fsm_sdata`, `PPPSendPacket`,
  `pppfcs` with prototypes, `slcompress.c` the 16-bit mask it meant.

Test: `library.ppp` (`Tests/Library/test_ppp.c`): the driver is loaded as a
geode; the test is the peer in memory (unframes, FCS, LCP Configure/
Terminate/Echo, PAP, CHAP with its own MD5, IPCP assigning 10.0.0.2 and its
own 10.0.0.1) and feeds its frames back in pieces of five bytes: PAP and
CHAP sessions to the open IP link with a datagram each way and a close, a
refused PAP password (the link never opens and is reported closed with an
error), and a lost first Configure-Request that is sent again after the
timeout.  Passes on amd64, i686, arm64, armhf and djgpp.

## 13dj. Crossword, stage 1: the engine (`Appl/Games/CWord`)

`cwordEngine.goc` and `cwordEngineFile.goc` (the puzzle model and the
source reader), the number reader of `cwordFile.goc` and
`CwordHandleError` of `cwordObscure.goc`. Until the application stages
come, `cword32.gp` is a library geode that exports the engine entries
(its order is the test's table); `cword.geo` becomes an application then.

- The engine token is the handle of a block with `EngineBlock`; the cells
  (`CellData`), the clue headers and the clue texts of each direction are
  heap blocks of their own, whose handles it holds. The 16-bit engine had
  LMem blocks and chunk arrays, which nothing outside the engine saw: the
  user's document holds the output of `EngineWriteCellData` (two bytes a
  cell: the user's letter and the flags, with the flags in the bit order
  of `CellFlags`, so the files stay data-compatible). Each routine locks
  the blocks (`EngLock`) and unlocks them again; there is no malloc (a
  library geode has no heap of its own).
- Cell tokens are `row * columns + column`, clue tokens are indexes in the
  clue headers; the direction is `ACROSS` (18) or `DOWN` (20) as in the
  16-bit engine (written as a byte into the user's document).
- What the asm returned as carry is the `Boolean` return value (TRUE =
  error or "found" as the routine's comment says), what it returned in
  registers is the return value or a pointer parameter. The source
  document is a buffer and an offset in it (`word *offset`), so
  `StringAsciiConvertToInteger(buf, &offset, delimiter, &value)` returns
  the offset after the delimiter.
- `EngineGetOffsetOfSelectedCellInSelectedWord` asked the Board for the
  selected cell; the selected cell is a parameter now.
- The asm stored the clue headers by `ChunkArrayAppend` and looked the
  cell of a clue number up by a binary search over all cells; the C code
  looks the numbered cell with the number up and returns the source error
  if the grid has none (the asm did not end then).
- `CwordHandleError` keeps the error in `cwordLastError` (exported) until
  the UI comes; the box of the 16-bit routine follows with the application.
- Test: `library.cword.engine` (`Port32/Tests/Library/test_cword_engine.c`)
  builds a source document of 4 x 5 cells with holes, reads it as
  `FileReadSourceDocument` does and checks the numbers, clue tokens and
  texts, words, neighbours, the user's letters, the checks of the whole
  board, the cell data written and read back and the errors of bad sources.

## 13dn. PPP, stage 2: socket link driver, serial side, MS-CHAP (`Driver/Socket/PPP`)

`pppDriver.goc` is the socket link driver (`ppp.geo`, the `link` of
tcpip: `[tcpip] link = ppp.geo`). It replaces the asm `PPPProcessClass`
thread and the SocketDr strategy: REGISTER/UNREGISTER, ALLOC_CONNECTION,
LINK_CONNECT_REQUEST (address = `LT_ID` + access point id), STOP_LINK_CONNECT,
DISCONNECT_REQUEST, SEND_DATAGRAM, GET_INFO, RESOLVE_ADDR; the others
return FALSE, unknown functions `SDE_UNSUPPORTED_FUNCTION`. The PPP core is
not reentrant, so one driver thread runs every core call; the strategy
functions only post messages (OPEN/CLOSE/SEND/QUIT) or change state under
`taskSem`. The thread ticks the core every 0.5 s (`PPPHandleTimeout`, the
client timeout) and polls the serial input every 3 ticks (the asm used
data notification). UNREGISTER/EXIT stop the thread (QUIT, wait on
`goneSem`) before returning.

Serial side: `serial.geo` is loaded by name; the port and baud come from
`[ppp] port`/`baud` (defaults COM1, 9600), 8N1; on Linux the host line of
COM1 is `[serial] device1` (a pty in the test). The serial buffers are
8192 bytes (asm: 1000) because the input is polled. Packets go to tcpip
as `SCO_RECEIVE_PACKET` HugeLMem buffers (`MH_domain` set, buffer
resized to the packet, ownership handed over); `PppGlueOps.deliverPacket`
carries them, the copying `deliver` stays for the stage 1 test.
Access point values: `APSP_ADDRESS` (soft IP), `APSP_USER`,
`APSP_SECRET`.

MS-CHAP (`MSCHAP`, `chap_ms.c`, `des.c`, `md4.c`): the 32-bit words are
`unsigned int` under `GEOS_PORT32` (`INT32` in md4.h, `DES_LONG` in
des.c/des.h, since `unsigned long` is 8 bytes on LP64), and a `memcmp`
on `sizeof(key)` of a pointer in `des_is_weak_key` (compared 8 bytes
only by accident of 64-bit pointers on the host, 4 on i686) is now
`sizeof(des_cblock)` with an explicit loop. `test_ppp` checks MD4 and
DES against published known answers and runs an MS-CHAP session
(`ppppeer.h` computes the NT response from the same md4.c/des.c).

Tests: `library.pppsock` runs tcpip + ppp + serial driver over a pty
(COM1) against the software peer of `ppppeer.h` in a thread: PAP, CHAP and
MS-CHAP sessions, UDP (also 3000 bytes in fragments), TCP both ways, and
the LCP Terminate on `SocketCloseDomainMedium`. The peer mirrors the IP
datagrams (swapped addresses) so tcpip talks to itself through PPP.
Stage 3 (same files):

- **Address controller** (`pppAddrCtrl.goc`, its box `pppAddrCtrl.ui` by
  uic -g, `pppInt.goh`, `pppUIClasses.goh`): `PPPAddressControlClass`,
  SGIT_ADDR_CTRL of the driver (a reference to the driver, given back by
  `SACI_geode` when the object is freed).  A typed phone number is the
  address (`LT_ADDR`, no null, the number again as the readable part), else
  the selected access point (`LT_ID`, its id; its name readable); the
  access points are disabled while a number is typed.  `SET_ADDRESSES`
  reads the extended format of the TCP/IP controller (its first word is the
  link size).  `SocketAddressControlClass` now frees its object first and
  gives the reference back after (`Library/NetUtils/address.goc`): the
  geode, whose class the object has, went with the reference.  The
  password dialog (`PPPPasswordUI`, `PPPSpecialTextClass`) is not made yet.
  Test: `app.pppactest` (`Geode/pppactest.goc`), the TCP/IP controller
  with `link = ppp` and the PPP controller as its child.
- **Passive mode** (`DR_SOCKET_MEDIUM_ACTIVATED`, DR_farPtr = the
  MediumAndUnit): the link opens with the peer's configure request first
  (`PPPPassiveMode`), the call waits until it is open or failed, the
  client is told `SCO_LINK_OPENED` (our address, 4 bytes).  Only with a
  registered client (the asm made a thread and a client for the lurker, which
  is not here).
- **Counters and the dialup functions** (`CInclude/Internal/ppp.h`, function
  numbers from 0x4000): baud rate, bytes sent/received (the datagrams of the
  client; the received ones after decompression), register/unregister,
  force disconnect.  **Status notifications**
  (`GWNT_PPP_STATUS_NOTIFICATION` on `GCNSLT_PPP_STATUS_NOTIFICATIONS`,
  `PPPSendNotice`): opening, access point, connecting, open, closing,
  closed.  Not done: `PPPLaunchIDial` (needs the IDialup application,
  which is not in the port yet).
- **CCP and Predictor 1** (`USE_CCP`, `PRED_1`, as the product NDO2000
  built it; `ccp.c`, `c_predictor.c`): wanted with `[ppp] compess = true`
  (the key is spelled so in the source) and `predictor = 1`.  Port bugs:
  `PPPSendPacket` had `plen` as a `word` that the compressor takes by `int *`
  (a 4 byte write into a 2 byte variable); the table is cleared with
  `memset` (it looped over `unsigned long`, 8 bytes on LP64: a buffer
  overflow); the reservation of heap space is for the UI application, so
  with no UI in the system there is none; the prototypes of the Reset
  callbacks.  The test peer has an independent implementation of RFC 1978.
  Stac LZS and MPPC (`c_stac.c`, `c_mppc.c`; they are Stac's licensed code)
  are not built.
- Tests in `library.pppsock`: sessions PAP, CHAP, MS-CHAP, Predictor 1,
  force disconnect (a `GCN` list of the test sees the statuses in order),
  passive (the peer calls first, takes the address it is nak'd to); the
  counters equal what the peer saw.

Not done: modem, PAD, ECI (`Driver/Modem` is a driver of its own, 5000 lines
of asm, not ported), `PPPLaunchIDial`, the password dialog.

## 13dp. Geode lock and a library's exit (`GeodeFreeLow`)

`GeodeFreeLow` held the geode lock (`GeodeLock`) while it called the library
entry with `LCT_DETACH`.  A thread's end (`GeodeRemoveThread`) takes the same
lock, so a library whose exit waits for its own threads to end (the resolver:
`ResolverExit`) hung forever.  The lock is now released for the call (its
nesting count is saved and restored) and the core block is looked up again
afterwards.  Safe because the reference count is zero: no one can start using
the library meanwhile.  (`GC_freePending`, 13dl, is the other case: the thread
that frees the library is its own.)  Tested by `library.resolver`, which now
ends the library at once instead of waiting for the detach timer.

## 13dq. Internet message library (`Library/Breadbox/INetMsg`, `inetmsg32.gp`)

`inetmsg.geo`: the automatic decoder (ADL: `ADCreate`, `ADPutLine`,
`ADGetVar`, `ADDestroy`), the attachment encoder (AEL: `AELCreateSession`,
`AELProcessData`, `AELRecycleDataBlocks`, `AELDestroySession`) and
`MessageComposerClass`.  Exports have their C names (`inetmsg32.gp`, order:
the four AD entries, the class, the four AEL entries; `inetmsg.gp` stays for
the 16-bit build).

- **Handles:** `AELHandle` and `AELDataHandle` are `MemHandle`s (32-bit
  `unsigned int`); the original compared them with `NULL` and returned
  `NULL`, now `NullHandle`.
- **Inline asm:** `_asm push ds` / `GeodeLoadDGroup(...)` / `_asm pop ds` of
  `AELProcessData` (the 16-bit library finds its data segment by hand) are the
  macros `AEL_PUSH_DS`, `AEL_LOAD_DGROUP`, `AEL_POP_DS`, empty with
  `GEOS_PORT32`.
- **Faults of the original sources, repaired** (the 16-bit build has them
  too; `library.inetmsg` covers each):
  - `ADGetVar` read the variable at `(TCHAR *) handle + 1` (one byte after
    the start) instead of behind the header like `ISetVar`; no variable
    (file name, boundary) could be read, so the decoder never found a
    boundary of a multipart message.  Now `&p_handle[1]`.
  - The encoding `quoted-printable` was compared as `QUOTED_PRINTABLE`
    (underscore), so it was never found; and the decoding branch tested
    `ADEN_BASE64` twice, so QP was never decoded.  Now `QUOTED-PRINTABLE` and
    `ADEN_QP`.
  - `IDecodeQuotedPrintable` read on behind the end of the string after a
    soft line break (`=` at the end).
  - `appendBase64orQPDataToBlock` encoded from `data + 54 * i` (with `i`
    already a multiple of 54) and always 54 bytes, so data not a multiple of
    54 bytes was encoded with bytes behind it.  Now `data + i` and the
    rest.
  - `output64chunk` indexed its table with the signed char `c1 >> 2` (a
    negative index for bytes above 127); `toQP` printed a signed char with
    `%X` (`=FFFFFFE4`).  Both use the byte.
- **Test** (`library.inetmsg`, amd64 and djgpp): the library has no
  connections of its own (the mail and news programs bring the lines in and
  out), so no server: the decoder gets the lines of a base64, a
  quoted-printable (with a soft break), a uuencode and a multipart message
  (boundary, parts, level ends, names), a line that is too long; the encoder
  makes base64 (130 bytes with bytes above 127: three lines, the padding
  cases 1 to 4 bytes), uuencode and quoted-printable, which the decoder reads
  back to the same data.  The decoder's `ADError` is an enum, so an `int`
  on the host.
- Not tested: `MessageComposerClass` (a UI object: needs `extui` and a
  composer's parent).

## 13dr. URL drivers (`Library/Breadbox/UrlDrv`: `wmg3ext`, `wmg3ftp`)

`wmg3ext32.gp` and `wmg3ftp32.gp` export `URLDrvMain/Abort/Info/Flush`
(entries 0 to 3 of `htmldrv.h`).  With `GEOS_PORT32` the callbacks
(`URB_progress`, the load-progress and form-string callbacks) are called
directly (no `ProcCallFixedOrMovable_pascal`, which the kernel does not
export), `URLDrv_time_t` is `sdword`, `pcfm_URLDrvCallback` returns `dword`
and `ATTR_GEN_TEXT_CHAR_ATTR` is `ChunkOf(@UserPasswordFont)`.  The FTP
driver no longer reads at offset 1 when the 150 reply has no `(size)`.
Test `library.urldrv.ftp` (amd64): a file, a directory listing, a refused
connection, the scheme list, against an in-test FTP server.
**Fixed on the way:** on dos32 the test faulted in the socket library
(`SocketClose` -> `CloseSequenced` -> `SocketSendClose`) when the driver
closed its connected data socket: the socket's domain was NULL (the peer had
closed already).  `SocketSendClose` now returns at once without a domain (the
asm of the 16-bit build assumes one; found by the frame addresses and the
objects' symbols).
**Fixed later (arm64/armhf matrix, same cause on djgpp):** a peer's close that
came before the connection was complete (state `ISS_ACCEPTING` or
`ISS_CONNECTING`, the FTP data connection of the PORT mode) was undone when the
accept or connect completed and enabled receiving again, so `SocketRecv` waited
out its timeout ("Error getting data").  `ConnectionClosed` now records it
(`SF_EARLY_CLOSE`), `ConnectConfirm` and `SocketPostDataAccept` apply it.
`my_fgets` compared a `char` with `EOF` (unsigned `char` on arm: endless loop
in the listing); it uses `int`.  `library.urldrv.ftp` runs on all hosts.
`wmg3http` is 13du.

## 13dt. The Teacher's Lounge (`Appl/EduApps/TLounge`, an IRC client)

`tlounge.geo`, plain goc of the 16-bit build (no asm), the `.gp` as it is;
test `app.tlounge` on amd64 and djgpp.  What the port changed:

* The case of the source tree: the includes are `Source\Classes\...` with
  backslashes and mixed case, the files are upper case in directories of
  upper case; the includes now name them as they are, with slashes
  (`<ansi\string.h>` is `<string.h>`).
* `SocketSend(..., 0, NULL)` (flags, address), `SocketResolve` and
  `SocketConnect` get `(byte *)` and `(SocketAddress *)` casts of the
  address records (the address follows the `SocketAddress` in memory, as the
  record is declared), `TimerStart` gets `&G_timerID` (the handle is a
  32-bit `TimerHandle`, the id a word; the original wrote the id over the
  handle), a tab record's anchor is `0`, the `-1.25` inch paragraph indent of
  the initial paragraph attributes is `65536.0 / PIXELS_PER_INCH - 1.25 * 8`
  (a negative double converted to a word wrapped on 16 bits, is 0 on the
  host), and a label no `goto` used is gone.
* Two bugs the 16-bit build hid: the sorted list compared a new name with
  the element the search returned, NULL at the end of the list (the 16-bit
  build read the block's first bytes); and the one-shot poll timer that
  restarts itself was never stopped, so it fired at the process after the
  application was gone (`MSG_GEN_PROCESS_CLOSE_APPLICATION` stops it now).
* A kernel fix this found: `ObjClassOfObj` of a process or thread optr
  (chunk 0) dereferenced it as an LMem chunk (`NOT_LMEM_HANDLE`);
  `UserDoDialog`'s dispatcher asks `ObjIsObjectInClass(process, GenProcessClass)`
  for `MSG_GEN_PROCESS_SEND_TO_APP_GCN_LIST`.  Chunk 0 now has the class
  the running thread was attached with, as in `KernelDeliver`.
* The test: the driver `irctest` (`Port32/Tests/Geode/irctest.goc`), a
  process of its own with a small IRC server (a thread, port 6667) the Lounge
  connects to over the loopback (TCP/IP domain over the test link driver).
  It fills the connect box and answers it (the site and port are not usable
  objects of the box, they keep the Lounge's own port), and checks what the
  server saw (`USER`, `NICK`, the `PONG` to its `PING`, `JOIN :#test`), what the
  Lounge shows (the message of the day, the topic in the channel header, the
  names in the list, another user's message), a line typed and applied (the
  server gets `:tester PRIVMSG #test :hi there`) and the quit (`QUIT`).  The
  driver is not part of the generic smoke test (`test_apps.c`) because the
  Lounge waits in its connect box.

## 13du. Cookies and the HTTP URL driver (`Library/Cookies`, `Library/Breadbox/UrlDrv/Wmg3Http`)

`cookies.geo` (`cookies32.gp`: the exports `CookieFind`, `CookieParse`, `CookieSet`,
`CookiesWrite`, `CookieParseTime` by their C names, entry `COOKIES_ENTRY`) is the C of
the 16-bit build, built with `SSL_ENABLE` and `COOKIE_ENABLE` as in `local.mk` (they
are its own flags: a secure cookie is sent on a secure connection only; the library does
not use `ssl`).  The cookies are `CookieStruct`s in a huge LMem (netutils) and a chunk
array of their optrs; `cookies.txt` of `SP_PRIVATE_DATA` is the Netscape file format.
Test `library.cookies` (amd64 + djgpp): the time of an `Expires` attribute, headers
parsed and cookies set, the cookies for a request (domain match, path prefix, the most
specific path first, secure ones on a secure request only, expired ones not), a cookie
of the same path/name/domain replaced, `CookiesWrite` (only the persistent one) and the
library loaded anew reading it.  An original fault: the macro `HLMREMOVEITEM` always
deleted from `cookieList`, whatever array it was given (`SortCookies` removes from its
own list), so `CookieFind` with more than one cookie removed an element of the cookie
list by a pointer into another block (a fatal `CHUNK_ARRAY_BAD_ELEMENT` on the host);
it deletes from the array it is given now.

`wmg3http.geo` (`wmg3http32.gp`) is the HTTP driver with its own `cookies.goc`
(client side: the Cookie header of a request, the Set-Cookie of the answer),
`WMG3CON.goc` (the connection blocks), `userpass.goc`; `asmtools.asm` is only the
`F_CHKSTK@` of the 16-bit EC build (no C).  **Without `SSL_ENABLE`**: the ssl library
is not ported (a staged effort of its own), so the driver is built as `local.mk`
without `-DSSL_ENABLE` (`COOKIE_ENABLE` and `RECV_SPEED` stay) and reports only the
scheme `HTTP` (`URLDrvInfo`): the browser never hands it an https URL.  That
configuration did not build in the original (`p_conn->secure` was used outside the
`#ifdef`s); the field is always there now (FALSE without ssl).  Other changes:
`contentlength`, `clret`, `length`, `bytesPerSec` and `startTime` are `sdword` (they
were `long`, 64 bits on the host), `SocketSend(..., 0, NULL)`, the load-progress
callbacks are called directly (as in 13dr), a `char **` for a `char *` in
`cookies.goc`, and the connection's `path`, which pointed into its own block and was
fixed up with the segment of the block after every lock, is a flag (`pathInBuf`) that
makes it `pathbuf` again after every lock (the block's address is not the same).
Test `library.urldrv.http` (amd64 + djgpp), against an in-test HTTP server: a page
(300 bytes), the cookie it sets sent with the next request, a chunked body, a 302
(`URL_RET_URL_REDIR` with the new URL), a 404 (the server's page as the file), a
refused connection (the message), the scheme list.  (The FTP driver's dos32 download
problem of 13dr does not show here.)

## 13ds. Modem driver and PPP over a modem (`Driver/Modem`, `Driver/Socket/PPP`)

`modem.geo` (geode PROTOCOL 4.3, `MODEM_PROTO_MAJOR` = `DRIVER_EXT_PROTO_MAJOR`+1) is the Hayes dialer
on top of the serial driver, in C (`CInclude/Internal/modemDr.h`, `Driver/Modem/*.goc`,
`modem.goh`).  One C file per asm file (`modemStrategy`, `modemAdmin`, `modemSend`, `modemParse`,
`modemEC`).  It is an extended driver: the supported device names ("Accura 288", "Macronix
Maxlite 14.4", "Nokia") are the exported `DriverDevices` table; `DR_MODEM_*` calls are
`DriverCall()` with a `DriverRegs`, pointers in `DR_farPtr`, carry = TRUE return.

* A `ModemProcessClass` event thread (the input process, else a new HIGH-priority thread) gets
  the serial driver's data notification as a message; the one-shot response timer is a message too.
  The parser is a state machine over the response line (`CONNECT nnnn`, `OK`, `ERROR`, `BUSY`,
  `NO CARRIER`, `NO DIALTONE`, `NO ANSWER`, `DELAYED`, `BLACKLISTED`, the escape sequence guard
  time).  The client calls block on a semaphore until the result code (`MRC_*`) is known.
* Notifiers (`DR_MODEM_SET_NOTIFY`): `SNE_DATA` (the data once in data mode; with none set the
  driver flushes the input), `SNE_MODEM_RESPONSE` = 2 (response lines in command mode) and
  `SNE_MODEM_SIGNAL` = 3 (line status).  Routines are `ModemResponseRoutine` /
  `ModemSignalRoutine`; messages are accepted as with the stream driver.
* A CONNECT with a rate above 16 bits (`CONNECT 115200`) is `MRC_CONNECT` with baud 0, as the
  16-bit field cannot hold it.  `DR_MODEM_ABORT_DIAL` from another thread ends a dial; a CONNECT
  that comes in after the abort is hung up and the result cleared.

Deviations from the asm: no `HANGUP_LOG`; the EC-only checks (`ECCheckCallerThread` etc.) are
no-ops; if the second command of the escape sequence cannot be sent the client is woken (the asm
waited for the timeout); the modem-line signals have no pty equivalent and are not tested.

PPP over a modem (`pppDriver.goc`): `DR_SOCKET_LINK_CONNECT_REQUEST` with an LT_ADDR address
dials the phone number (without its null); an LT_ID address dials the access point's
phone string (`AccessPointGetPhoneStringWithOptions`; no phone number = serial line).  The steps
are the asm's `PPPModemOpen`: load `modem.geo` from SP_SYSTEM, `DR_MODEM_OPEN`, format, data
notifier (wakes the PPP thread, which still polls the serial port itself), `RESET` twice then
`FACTORY_RESET`, the [services] `modemInit` and `v42bis` strings, `PPP_STATUS_DIALING`, the
access point's `APSP_MODEM_INIT` and the `dialtone` string, `DIAL`, `GET_BAUD_RATE` (shown by
`PPP_ID_GET_BAUD_RATE`).  `MRC_*` map to the `SSDE_*` errors as in the asm.  Closing the link
hangs up (`+++`, `ATH0`), closes the port and unloads the driver.  `PPP_ID_FORCE_DISCONNECT`
while dialing calls `DR_MODEM_ABORT_DIAL`.

Tests (Linux, pty; no real modem or serial port): `library.modem` has a Hayes emulator and
covers the reset/init, every result code, `CHECK_DIAL_TONE`, answer, abort and reopen;
`library.pppsock` has the sessions "modem" (LT_ADDR) and "modem-accpnt" (LT_ID, PAP, init string)
where the peer plays a modem until CONNECT and then PPP.

Not done: the manual login (Term application, `CS_MANUAL_LOGIN`; UI and IACP based), the
`PPPLaunchIDial` application launch, PAD and ECI, the password dialog.

### 13dj, stage 2a: the puzzle file (`cwordFile.goc`)

The non-UI part of `cwordFile.asm`: `FileGetCompressedFileBytes` (the
number and the data offset of the first line of a puzzle file),
`FileUncompressAndRead` (a buffer of three times the compressed size,
`CompressDecompress` buffer to buffer; the block's handle is returned),
`FileParseHeader` (the five text lines and "ROWSxCOLUMNS" into a
`PuzzleHeader`, which the 16-bit program put into the intro box texts),
`FileReadSourceDocument` and `FileLoadPuzzleSource` (all of it for an open
file). `cword.geo` imports `compress`. Offsets are word offsets in buffers
(not segments). The file box, the selector and the clue list are classes
of the application and follow with it.

Test: the same `library.cword.engine` loads the four real sample puzzles of
`Installed/ProductFiles/.../Crossword` (embedded; 13x13, 11x11, 21x21,
21x21) and checks the header, that every clue sits at the numbered cell
with its number, that the number of clues equals the number of words
(across and down), that all cells of a word carry the clue of its first
cell, and that filling in the solution letters makes the board correct.

### 13dj, stage 2b: the sizes of the board and its view (`cwordBoardBounds.goc`, `cwordGenView.goc`)

The calculations of the Board and the view, called through the entries of
`cword.geo` until their classes exist (the application is not an appl geode
yet): `BoardCalculateDimensionsHypothetical` (document and grid size of a
square puzzle, border 2*width-1), `BoardPointSizeForCellSize` (the text size
of `MSG_CWORD_BOARD_SET_CELL_SIZE` with `GrUDivWWFixed`/`GrMulWWFixed`, the
fraction cut off), `CwordCalcWholePuzzleViewSize` and
`CwordCalcViewAndCellSize` (`SWP_YES`: whole puzzle at the integer cell
size; `SWP_MAYBE`: that if it is at least 23, else the maximum width and 23).
In the asm `SWP_MAYBE` was compared with `SST_LARGE` (both 0). The
`ShowNumOptions` bits are `SHOW_NUMBER` 0x80 and `SHOW_TRIANGLE` 0x40.

Test: `library.cword.engine` checks the sizes for the four samples (13, 11,
21, 21 columns) at 300 and 600 points wide, and the point sizes.

### 13dj, stage 2c: the application (`cword.geo`, `cwordeng.geo`)

`cword.geo` is now the application (`cword32.gp`: `appl, process, single`,
`CwordProcessClass`, `library geos, ui, ansic, compress`); the engine as a
library for its test is `cwordeng.geo` (`cwordeng32.gp`, the same sources;
`library.cword.engine` embeds `cwordeng`). `cwordClasses.goh` has the classes
after `cword.uih` and the `.def` files (`CwordBoard`, `CwordClueList`,
`CwordFileBox`, `CwordFileSelectorInteraction`, `CwordFilteredFileSelector`,
`CwordGenView`, `CwordVisContent`, `CwordGenPenInputControl`,
`CwordApplication`, `CwordProcess`); the instance data is in the order of
`cword.uih` (uic names it by position). `cwordUIClasses.goh` is the uic
prolog; `cword.ui` is compiled unchanged by `geos_uic` (constants as
definitions in `CMakeLists.txt`: `BOARD_DEF_DOC_RIGHT/BOTTOM` 1252).
`CInclude/Objects/genC.goh` got `SA_PORTRAIT` (0x0080, the bit the asm has;
`cword.ui` uses it). The classes' methods come with their stages; the UI
is the real one: `app.cword` (`test_apps.c`) starts it, the Primary is
built and on the screen, MSG_META_QUIT ends it.

### 13dj, stage 2d: the Board's drawing (`cwordBoard.goc`, `cwordBoardBounds.goc`, `cwordGenView.goc`)

`CwordBoardClass`: `MSG_VIS_DRAW` (borders, grid lines, the cells of the
clip rectangle only: the cell at the clip's corners and the loop of the asm;
holes, slashes, numbers as font, as region digits for cells under 20 points
or as the triangle, letters centered, hinted ones in blue and drawn twice),
the highlights (the selected square inverted, the word's frame),
`MSG_CWORD_BOARD_ERASE_HIGHLIGHTS`, `MSG_CWORD_BOARD_CLIP_DC` and
`MSG_CWORD_BOARD_SET_CELL_SIZE`; `BoardInitBounds` sets the Board's and the
content's size. `CwordGenViewClass`: `MSG_GEN_VIEW_CALC_WIN_SIZE` (square),
zoom in/out/toggle, `MSG_CGV_SET_PUZZLE_DATA`. The goc files name their
methods in `cwordManager.goc` (`@extern method ...;`: goc puts no entry in a
class's table for a method outside the file with `@classdecl`). In the C
port `GrGetMaskBounds` returns FALSE for an empty mask (the asm's carry), the
asm's early exit left the saved state unrestored: the port restores it. The
direction in `CBI_direction` is the engine's `ACROSS`/`DOWN` (18/20); the
`.uih` default 0 is only the value before the Board is initialized.

The Board's engine is poked by the driver `cwordtest` until
`MSG_CWORD_BOARD_INITIALIZE_BOARD` comes with the clue list. The application
exports what the driver needs of the engine (`FileLoadPuzzleSource`, ...).

Test: `app.cword.board` (`test_cword.c`, driver `Geode/cwordtest.goc`): the
four real sample puzzles are given to the Board, which draws them into a
24 bit bitmap whole and inside a clip rectangle: the lines of every cell
(the grid's border in the last row and column), holes not white, the
selected square inverted, the middle of every empty cell white, a letter
written makes the cell darker.

### 13dj, stage 2e: the selection, the keyboard and the letters (`cwordBoard.goc`, `cwordBoardKbd.goc`)

- Moves: `MSG_CWORD_BOARD_INCREMENT_/DECREMENT_SELECTED_SQUARE(direction = cx)`
  return the MovedStatus in `dx` (`MS_MOVED 0`, `MS_HOLE 1`, `MS_EDGE 2`).
  A cell inside the view is entered without scrolling (the new cell strictly
  inside the visible rectangle of `CwordView`); else `BoardEnsureWordsVisible`
  asks the view to make the across word's width and the down word's height of
  the cell visible (`+3` points, no wider or higher than the view: the asm's
  `-2` "hooey" is kept) and then the cell. Each new cell tells both ClueLists
  its clue (`MSG_CWORD_CLUE_LIST_DISPLAY_ITEM(clue = cx, direction = dx)`:
  `dx` 0 in pen mode highlights both).
- The visible rectangle is the window's `GrGetWinBounds` of the view
  (everything if the view has no window yet: then the unsigned compares of the
  asm make every cell "not visible", as before).
- `BoardMoveSelectedSquare/Word`, `BoardSkipOverHoles(next-cell function)`,
  `BoardIncrement/DecrementSelectedWord`, `BoardEnsureWordsVisible` are the
  asm's far procedures as C functions on the board's `optr`; the Increment and
  Decrement of a word return the MovedStatus (the asm's `dx`).
- Focus and target: gained/lost for `HS_HAS_FOCUS`/`HS_HAS_TARGET`; the focus
  also tells the Text controls (`GWNT_TEXT_OBJECT_HAS_FOCUS` with
  `TFF_EDITABLE_TEXT_OBJECT_HAS_FOCUS` on the application's
  `GAGCNLT_NOTIFY_FOCUS_TEXT_OBJECT` list). The highlights are drawn or erased
  with them. (The pen's gesture macro reset of the asm belongs to the HWR
  stage; the spots are marked in the code.)
- The engine's `EngineCheckForAll...` functions say TRUE for "no" (the asm's
  carry): `MSG_CWORD_BOARD_CHECK_PUZZLE_COMPLETION_STATUS` reads them so.
- Keyboard (`cwordBoardKbd.goc`): `MSG_META_KBD_CHAR` as the asm: Tab to the
  across (shift: down) ClueList by a queued `MSG_META_GRAB_FOCUS_EXCL`; the
  shortcut table is `FlowCheckKbdShortcut`'s: the arrows move (in the word's
  direction by the move message, in the other by moving the word with the
  cell, a hole is skipped by the engine's next-cell function), shift+arrow and
  "." turn the word, delete/backspace/space clear (backspace first goes back
  from an empty or hinted cell), "?" hints (`-` clears), a letter of
  `KBDEnabledAlpha` (the chunk of the `.ui`, ranges of pairs) is written in
  upper case and the selection goes on. A key without engine goes to the
  superclass; the first key switches the Board to keyboard mode.
- The mouse: select moves the word of the cell at the point in the Board's
  direction, move-copy in the other direction; the selected cell again turns
  the word.
- `MSG_CWORD_BOARD_CHANGE_SHOW_NUMBER_OPTION` as the asm (the point size: the
  scale of the cell size times the text size without the triangle).
- `MSG_CWORD_BOARD_SET_UP_LEFT_COORD_X/Y` take `integer = dx`, `fraction = cx`.

Test `app.cword.board` (driver steps 30 to 32 after the drawing): on each of
the four samples the selection moves by the engine's grid (next, previous,
down, hole -> `MS_HOLE`, edge -> `MS_EDGE`, a clue's first cell, the direction
getters and setters), the board drawn after the moves is right again; typing:
letters in upper case with the selection going on, a digit rejected, arrows,
delete, space, backspace, shift+arrow; the whole puzzle typed from its
solution is `PCS_CORRECT`, one wrong letter `PCS_FILLED`. The `?` and `.`
shortcuts are physical keys that only the keyboard driver matches (not in the
test).


### 13dj, stage 2f: the ClueLists and the Board's puzzle (`cwordClueList.goc`, `cwordBoardClueList.goc`, `cwordBoardOpenClose.goc`, `cwordVictory.goc`, `cwordObscure.goc`)

- `MSG_CWORD_BOARD_INITIALIZE_BOARD(BoardInitializeData *data = cx:dx) = ax`
  (IRV_SUCCESS/IRV_FAILURE) and `MSG_CWORD_BOARD_CLEAN_UP` as the asm: the
  Board takes engine, cell, direction and clues, sets the cell size (23) and
  the point size, the bounds and the view's puzzle data (the rows, as the
  asm's `cl`), makes the primary lay out again, scrolls the word into view,
  then has both ClueLists build their lines (`MSG_CWORD_CLUE_LIST_INITIALIZE_OBJECT
  (ClueListInitParams *params = cx:dx)`, called, on the UI thread) and enables
  the feature buttons (Verify, Check, CheckWord, Clear, FindEmpty, Save).
  Failure of a list cleans up and returns `IRV_FAILURE`. The Board's choice of
  the cell size by the view's geometry (`CwordCalcViewAndCellSize`) follows
  `INITIALIZE_BOARD`, so a test that needs a size calls `SET_CELL_SIZE`.
- `MSG_CWORD_BOARD_OPEN_APPLICATION`: pen or keyboard (`SysGetPenMode`), the
  draw options and highlights of the input, color by the display class of
  the application's display scheme (>= `DC_COLOR_2`), the triangle instead of
  the cell numbers (and the ShowNumberOption not usable) for a display with
  an aspect ratio. `MSG_VIS_OPEN`/`MSG_VIS_CLOSE` grab/release focus and
  target.
- A ClueList's map is a chunk array in its own block (`CCLI_map`: one clue
  token for every line of the list); a clue takes at most
  `CLUE_DEF_NUM_WRAP_ROWS` (6) lines, longer text is cut. `lineWidth` is the
  list's width less `CLUE_TEXT_DELTA`, kept once the map exists
  (`MSG_VIS_RECALC_SIZE`). The lines are made with the Board's gstate
  (`GrCharWidth` of the space is the hyphen's width; the later lines are
  indented by `CLUE_TEXT_NUM_PAD_SPACES + 1` spaces).
- Splitting (`SplitTextString`) is the asm's: the line ends before the last
  space or tilde that fits, or at the last character that fits if there is
  none (the asm scans backwards past the start of the line for it: the
  port too, with the bound 0 of the buffer); the next line starts after the
  spaces and tildes. A line that is the end of a hyphenated word gets a space
  at its end; tildes are removed. Difference: a clue that begins with a
  tilde is shown without it (the asm shows it).
- The Board asks the lines by `MSG_CWORD_BOARD_UPDATE_CLUE_LIST(clue = cx,
  posAndInfo = dx, direction = bp)` (the list sends it for every item it
  needs: `dh` the ListItemInfo, `dl` the item number); the Board calls
  `MSG_CWORD_CLUE_LIST_GET_NTH_SPLIT(ClueListGetSplitParams *params = cx:dx)`
  of the list and sets the text with `MSG_GEN_DYNAMIC_LIST_REPLACE_ITEM_TEXT`
  (a split line is in a block of its own: `CLGSP_strHandle`).
- The user's choice in a list (`MSG_CWORD_CLUE_LIST_APPLY_MSG`) tracks the cell
  of the clue (`MSG_CWORD_BOARD_TRACK_CELL`) and highlights it; the flags `dl`
  take the place of the direction in `HighlightClue` as in the asm (a flag
  that is not 0 or the direction deselects); nothing selected sets the
  Board's direction. `DISPLAY_ITEM` brings the first and the last visible
  line of the clue into view and selects its lines.
- `CwordPopUpDialogBox(flags, optr text)` (cwordObscure) is `UserStandardDialogOptr`
  with `ERR_N_RESTART`/`WARN_N_CONT`. `CwordEnableDisableClearXSquares`
  (cwordVictory) enables `ClearXButton` if the puzzle has a wrong square.

Test `app.cword.board` (driver step 33, per sample): the Board takes each of
the four puzzles through `INITIALIZE_BOARD` (the driver stands in for the
process's open: `OPEN_APPLICATION` once at the first step); the lists have a
map and a line for every clue at least (the map is the list's item count),
the map's tokens in the engine's order, the selection of the across list on
the first line of the selected clue, none in the down list; the lines of the
first 40 across clues put together (spaces and tildes removed) are the clue's
text (a clue of 6 lines: a start of it); the line width is 220 points.

### 13dj, stage 2g: the file box and the open (`cwordFile.goc`, `cwordFileSel.goc`, `cwordBoardOpenClose.goc`, `cwordObscure.goc`)

- **Real path of a puzzle**: the process's `MSG_GEN_PROCESS_OPEN_APPLICATION`
  (`cwordBoardOpenClose.goc`) starts the file box (`MSG_CFB_OPEN_APPLICATION`:
  the selector in DOCUMENT\Crossword Puzzles, else DOCUMENT) and the Board;
  restoring from state it loads the last puzzle, a launch block with a data
  file loads that file, else the quick tips come up (INI `[cword]
  noQuickTipsOnStartup`), "Let's Play" loads the last puzzle played, and with
  none the puzzle box. `MSG_GEN_PROCESS_CLOSE_APPLICATION` keeps the tips'
  setting and saves the open puzzle (`@call MSG_CFB_SAVE`, as a call: the
  asm's queued send runs while the process goes). `MSG_GEN_PROCESS_INSTALL_TOKEN`
  defines the `CW00` token (`TokenGetTokenInfo` is TRUE when found in C);
  `MSG_META_IACP_NEW_CONNECTION` saves and loads the puzzle of a new launch
  block. `PEN_POSSIBLE` is not set in the port: the pen's quick tips (and the
  `SysGetPenMode` choice between them) come with the pen (HWR) stage.
- **File box** (`cwordFile.goc`, `@ifdef CWORD_APP`): `MSG_CFB_OK` saves the
  open puzzle, reads the selector's selection, ignores the puzzle that is
  open already, cleans the Board up and loads the new one
  (`FileLoadPuzzle`: path, `FileOpen` deny-write, FEA_PROTOCOL 1.0, the
  library's `FileLoadPuzzleSource`, the header lines into the intro texts,
  the user document, the Board's `INITIALIZE_BOARD`, the old engine freed).
  Open and close of the puzzle box, save (the "Saving..." box and two
  seconds), delete (a file that cannot be deleted is marked completed),
  completed, check done (a puzzle that may be done asks first). Only the move
  of a launch-block file from PRIVDATA\IMPDOC into the puzzle folder is not
  ported (it belongs to the web browser's stage; the launch block's path and
  file are loaded as they are).
- **User document** (`Crossword Puzzle Solutions` in PRIVDATA, a VM file of
  protocol 1.1; one made by an older version is deleted after a warning, a
  newer one ends the application). Map block: an LMem block (DOS16 layout on
  disk, see "LMem blocks" above) whose header has two chunk handles: the
  ordered puzzles (`PuzzleData`: the VM block, `GenFilePath`, the long name;
  the last played first, at most 20, the 21st goes) and the completed ones
  (names with their null, variable size). A puzzle's block (at least 1400
  bytes, the cells of 25x25 and the selection fit) holds the cells (letter and
  flags, two bytes each, `EngineWriteCellData`), then direction, number of
  the selected word's first cell, offset of the selected cell in the word and
  the numbers of the selected across and down clue. Differences from the
  16-bit file: `PuzzleData` holds a Port32 `DiskHandle` (32 bits; a standard
  path, as the selector gives it, stays valid), so the map block's elements
  are larger. The block's data (the cells, the selection) is the same bytes.
  The box of the puzzles keeps the document open through its own
  `VMOpen` while it is up; the file box opens it again (the same handle,
  counted) and `VMClose` counts down.
- **Selector** (`cwordFileSel.goc`): the three filters (in progress, new,
  completed) answer TRUE for a file that is not listed (the asm's carry set),
  folders are always listed; `MSG_CFFS_SET_MODE` selects the choice list's
  item and rescans while the box is open; `RESCAN` counts the puzzles in
  progress and switches once from "in progress" to "new" if there are none
  (`MSG_CFFS_SET_DEFAULT_MODE` allows that).
- **Errors** (`cwordObscure.goc`): the codes of `cwordInt.goh` map to the
  strings of the .ui file; `CwordHandleError` puts the error box up and
  starts the puzzle box, the file box lets go of the puzzle. The library
  build (the engine as `cwordeng.geo`) only records `cwordLastError`.
  `CwordGetLastError` is exported by the application for the test.
- **Checks**: `app.cword.board` plays all four samples through the real
  path: the box's mode is "new puzzles" because nothing is in progress, the
  selector finds each puzzle by its long name (the header's), "Play Puzzle"
  loads it; each puzzle is typed whole, the next play saves it; the last is
  marked completed (the box lists it only under "completed"); the first is
  played again from the user document: every letter and the selection are
  back.

## 13dj, stage 2h: the checks and the end of the game

`cwordVictory.goc` (after cwordVictory.asm): MSG_CWORD_BOARD_VERIFY (Check
Puzzle: wav sound, all right -> the fading word, the shooting stars, the
Congratulations box; else the wrong squares are marked, "OK" flashes if none
is wrong, a wrong square out of sight is brought into view),
VERIFY_WORD, CLEAR_X_CELLS, CLEAR_PUZZLE, FIND_EMPTY_CELL.  The BSD random
generator and its table are the asm's (same numbers for the same seed); the
particles are a C array (at most 1024, malloc) instead of a chunk array;
fade masks are the asm's, drawn inverted.  cword now has `library wav`.
The pen's gesture reset before each check is stage 2i.
Tests: app.cword.board steps 80-84 (check, clear wrong, find empty, clear,
check word, the end of the game).

### 13dj, stage 2i: the pen, handwriting and the IACP launches (`cwordHWR.goc`, `cwordBoardHWR.goc`, `cwordVisContent.goc`, `cwordGenView.goc`, `cwordBoardOpenClose.goc`)

`cwordHWR.goc` (after cwordHWR.asm): the text queue (a plain block, grown by
eight), `HwrDoHWR` (a dot, or a short level stroke of one stroke of ink, goes
to the Board at once as `.` / `-`; the rest to the handwriting library of
`UserGetHWRLibraryHandle`, with the filter of the characters of the puzzle:
`? - .` space and `HWREnabledChars`), the gesture callback
`HwrCheckIfCwordGesture` (the library's `HWRR_DO_GESTURE_RECOGNITION`: a
character, a mode character (Graffiti's modifier), a replacement of the
last character, "ignore" which ends the macro; backspace and delete clear
the cell like a minus) and `HwrResetMacro` (needs a library of protocol 2.x,
the bounds of a gesture likewise, else those of its points).
`cwordBoardHWR.goc` (after cwordBoardHWR.asm): the Board's
MSG_META_NOTIFY_WITH_DATA_BLOCK for GWNT_INK / GWNT_INK_GESTURE (the ink is
recognized, the queue worked off with the highlights away and the video
exclusive waited for), the gesture messages, `MSG_CWORD_BOARD_SET_PEN_MODE`,
`MSG_VIS_QUERY_IF_OBJECT_HANDLES_INK` and `BoardGestureResetMacroProc`,
called before the selection moves, on losing the focus, by the switch to the
keyboard and before each check.  `cwordVisContent.goc` and the view answer
`MSG_META_QUERY_IF_PRESS_IS_INK` (the Board is the destination, with the
gesture callback).  `cwordBoardOpenClose.goc`: `LaunchWordMatcher`
(token "WMat") and `LaunchWebBrowser` ("GlbI", URL of the INI key
`[cword] url`, none: nothing is launched) by IACP, `AllocateURLBlock`.
Differences: the queue is freed after the library interaction (the asm leaked
it); the pen's quick tips are `PEN_POSSIBLE` (FALSE in cword.def, as in the
product) and so not built.  A dot of the pen's ink is wider than 3 by 3
because the brush is in `IH_bounds` (imPen.c, as the asm's input manager):
as on the original, the period comes in practice as the Board's gesture.
Not ported: `Appl/WordMat` (no CMake yet, needs `wmlib`); no app of the
repository has the token "GlbI" (BbxBrow's is "WMK3"): the tests use small
real servers of those tokens (`Geode/iacpsrv.goc`, `wmatsrv`, `glbisrv`).
`thwr` (the test library) now has protocol 2.0 (`thwr.rev`) and knows the
gestures by their shape, bounds of characters and gestures and a macro.
Tests: `app.cword.pen` (`test_cword_pen.c`, cwordtest steps 100-105: strokes
through the input manager onto a real puzzle: letter, hint, minus, period,
mode character, its replacement, a gesture that is nothing, the macro
reset by the switch to the keyboard), `app.cword.board` (both launches).

## 13dx. ConView, the book reader library (`Library/ConView`, `CInclude/conview.goh`)

`conview.geo` after `Library/ConView` (the 16-bit `conview.gp` stays). The
classes `ContentGenViewClass`, `ContentDocClass`, `ContentTextClass`, the
controllers `ContentNavControlClass`, `ContentFindControlClass`,
`ContentSendControlClass` and `ContextControlClass` are exported in that order;
`conview32.gp` has `library geos, ui, text, ansic`. Messages that passed a
structure on the stack (`ss:bp`) take a pointer to it in `conview.goh`
(`ContentTextRequest *`); messages that returned an error in the carry with
a code in `ax` return a word with `LFR_FAILED` (`0x8000`) set and the
`LoadFileError` in the low bits (`MSG_CGV_LOAD_BOOK_LOW`,
`MSG_CGV_LOAD_CONTENT_FILE`); 0 is `LFE_NO_ERROR`.

Stage 1: `ContextControlClass` (`CtxtControl`). Its tables (`GCBI_*`) hold
optrs and are filled at run time in `MSG_GEN_CONTROL_GET_INFO`. The title
bar of the tool box follows the book notification: a book with
`BFF_BOOK_TITLE` in its tools adds the feature (`ADD_TOOLBOX_FEATURE` queued),
none removes it; the title is the book's name
(`MSG_GEN_REPLACE_VIS_MONIKER_TEXT`).

Stage 2: `Main/` (`mainFile`, `mainBook`, `mainName`, `mainUtils`,
`mainNotify`, and the page names of `mainLink`).
- `mainUI` (uic of `Main/mainManager.ui`): the content template
  (`ContentTemplate`), the book selector dialog (`BookFileSelectorTemplate`)
  and `ContentStrings`; the error table `ErrorArray` is not a chunk uic can
  write, so `conviewUIClasses.goh` defines it (`GOC_CHUNK_ErrorArray`, offsets
  by `offsetof(ContentTextRequest, ...)`, one entry per `LoadFileError`).
  `HINT_DEFAULT_TARGET` on the text (GenClass vardata) is left out of the
  `.ui`: goc does not take it on a VisText; the text adds it itself (stage 3).
- Files: the book is a VM file with token `cntb`/creator `cntv` (or `fscr`),
  its map block a `BookFileHeader` (`BFH_nameList` the VM block of the
  `FileLongName`s of the files, `BFH_count`, `BFH_firstFile`, `BFH_firstPage`,
  `BFH_path` under USERDATA). A content file has `cntf`/`cntf` and a DB map
  item `ContentFileMapBlock` (`CFMB_names` the VM name array: the element
  array chunk is `VM_ELEMENT_ARRAY_CHUNK`). Both are data-compatible with the
  16-bit files. `FileSetCurrentPath` returns the disk (0 is the error).
- A book without the page "TOC" in its first file loses `BFF_MAIN_PAGE` in
  features and tools (`CGVCheckToDisableBegin`).
- `CONTENT_BOOK_DISK_HANDLE` is a `DiskHandle` (32 bits), not a word.
- Notifications go to the application's GCN lists through the process
  (`MemOwner` of the view's block); the block is sharable with a reference
  count of 1, one more is taken for the direct send and dropped after.
- The page neighbours (`MNGetPrevNextStatusGivenName`) and the book's next or
  previous file (`MLFindAdjacentBookFile`) are done; the text itself
  (`MSG_CGV_DISPLAY_TEXT`, the tree, links) is stage 3a below.

Test `library.conview` (DISPLAY, `cvobj` with `CVViewClass` as a
`ContentGenView`): step 20 to 22 make a book file and two content files (one
with the page TOC, one without) in DOCUMENT, load a missing book (the error),
the first book (vardata `CONTENT_BOOKNAME` and `CONTENT_MAIN_FILE`, features and
tools kept, the notification: the title bar of the `ContextControl`) and the
second (no main page), and delete the files. 24 checks on amd64 and djgpp.

Stage 3a: the text (`mainStartEnd`, `mainText`, `mainLink`, `mainSpecialLink`).
- `conview32.gp` has `library compress`: pages are uncompressed by calling
  `CompressDecompress` directly. `CGVI_compressLib` is only the flag "the
  pages of this file are compressed" (a non-zero `GeodeFind` handle, never
  freed; `MSG_VIS_CLOSE` clears it).
- The view hears `MSG_META_ATTACH` through the application's GCN list
  `MGCNLT_ACTIVE_LIST` (the application object must have the view in it, as
  Reader does): it builds the content (`MSG_CGV_CREATE_TREE`, a copy of
  `ContentTemplate`) and the file selector, and loads the book from the launch
  block or the state. `MSG_META_DETACH` frees both.
- Threads: the view and the dialog are `ui-object`, the content is `object`
  (the application's process thread). `ObjDuplicateResource(..., -1)` of a
  library resource (a library has no thread of its own: Port32 runs its
  resources on the global UI thread) now gives the new owner's UI thread for
  a `ui-object` resource and its first thread for an `object` resource, as the
  asm's "ui-run" and "process-run" tokens did. Before, view and dialog were on
  different threads and `INIT_FILE_SELECTOR` deadlocked.
- Messages from the view (UI thread) to the text (process thread) that the
  asm sent without `MF_CALL` stay `@send` (`MSG_META_DELETE_VAR_DATA`,
  `MSG_CT_FREE_STORAGE_AND_FILE`); a call both ways deadlocks.
- A content file without an element array (char attrs, para attrs, graphics,
  types: handle 0) keeps the text's own; Studio files always have them.
- `MSG_CT_LOAD_FROM_DB_ITEM_FORMAT_*` take the buffer as `cx:dx`. Special
  links `!0` to `!5` play a standard sound and follow the rest of the name,
  `!a`/`!A` start an application through IACP (`A` quits afterwards), `!B`,
  `!N`, `!P`, `!T` go to the navigation control, `!H` inverts the hotspots,
  `!Q` quits.
- A page the link names that is not there shows the error dialog (modal) and
  the page that was shown is shown again.

Stage 3c: the controllers. `ContentFindControlClass` (`findcontrolControl`: the Find trigger enabled and the tool added for a book with `BFF_FIND`, none for a book without, which also destroys its `SearchReplaceControl`; `MSG_CFC_INITIATE_SEARCH_CONTROL` duplicates the control's resource as a child with the controller's output, on the self-load-options list, usable and enabled), `ContentSendControlClass` (`sendcontrolControl`: menu and tool for `BFF_SEND`; the send dialog and the print control are duplicated from their templates on first use, destroyed with the controller or for a book without Send; `GWNT_SELECT_STATE_CHANGE` sets whether the dialog says page or selection; the dialog's Send trigger acts on the controller; copy by `MSG_META_CLIPBOARD_COPY` queued to the text), and the library imports `spool` (PrintControl), so a test that loads conview embeds spool and detaches the spooler process at its end. The navigation controller follows in stage 3d. Two controller objects in the test geode (`CVFind`, `CVSend`) are told of books and selections and checked for tools, dialog and search controller (45 + 6 more checks).

Stage 3d: `ContentNavControlClass` (`navcontrolControl`, `navcontrolHistory`, `navcontrolUtils`, one C file per asm file; the UI is `navUI` from `navcontrolManager.ui`: `ContentNavUI`, `ContentNavToolUI`, `ContentNavTemplate`, the strings and monikers).
  - It is on the active list of its application (as the viewer is), which is how it gets `MSG_META_ATTACH` (as `MSG_META_ATTACH_OBJECT`): it copies the state block it is passed (the history of the app that was saved: an LMem block of its own, the copy has `HF_LMEM` set and its own handle in `LMBH_handle`), duplicates the history dialog from `ContentNavTemplate` (output the controller, last child of the application object, usable by the UI queue). `MSG_META_DETACH` destroys the dialog's block and sets `TEMP_CONVIEW_DETACH_RECEIVED`, after which updates are ignored; the next attach removes it.
  - `GCBI_dupBlock` and `GCBI_toolBlock` are the blocks of `ContentNavGoBackLinkTrigger` and `ContentNavToolGoBackLinkTrigger`; the child and feature tables are filled at run time (the DOS16 tables hold chunk handles), the features tables in the opposite order of the records, as in the asm.
  - A context change (`GWNT_CONTENT_CONTEXT_CHANGE`) enables previous and next, the begin trigger (not on the main page, or if the book has none) and go back (a go back index above 0, and `BFF_BACK`) in the features and in the tools, records the page as the last entry of the history (the entries after the go back index go first, and the oldest if there are 30; only for a notification with `NNCCF_UPDATE_HISTORY` and not `NNCCF_RETN_WITH_STATE`; the flag is cleared in the block, so that a later controller does not record it again), redraws the dialog's list (the latest entry on top) and tells the controller itself, `MSG_CNC_ENABLE_DISABLE_FEATURES_AND_TOOLS(enable, disable)`, which features and tools it enabled and disabled (an application's subclass may follow with its menus). A book change adds and removes the tools of the book, frees the history (once per notification: `NCBCF_ALREADY_FREED_HISTORY_LIST`; not for `NCBCF_RETN_WITH_STATE`), enables the history trigger and dismisses the dialog for a book without `BFF_HISTORY`; a notification without data (no book) disables all.
  - The history is an element array of `ContentNavHistoryElement` (the chunk handles of the file's and the context's names) that is the first chunk of an LMem block of its own (`CNCI_historyList`; `MSG_CNC_GET_STATE_BLOCK` hands it to the application and lets go of it); `CNCI_gobackIndex` is the entry of the page that is shown (-1: none).
  - The messages to the view (`MSG_CGV_GOTO_PAGE_FOR_NAV`, `MSG_CGV_DISPLAY_TOC`, `MSG_CGV_DISPLAY_TEXT`) go through `GenControlSendToOutput` with the parameters as a structure; for `MSG_CGV_DISPLAY_TEXT` it is a structure with the pointer to the request (delivered at once, on the stack of the controller). `MSG_CNC_GET_HISTORY_LIST_MONIKER` has `list = cx:dx` and `item = bp` under `GEOS_PORT32` (the header of DOS16 declares none).
  - Differences, all where the asm reads an undefined register or a bad index: a book change without data does not customize the tools or free the history (the asm tests a register nobody set); `MSG_CNC_GO_BACK` and `MSG_CNC_GOTO_HISTORY` do nothing for an index that is not in the history (the asm wraps around).
  - The test geode has the controller (`CVNav`, a subclass that records the enable and disable bytes) with the book viewer as output: next page, go back, back to the main page, a revisit through the dialog's list (three entries, the second revisited: the third goes), the state block and its copy (27 more checks, 78 in all). The normal UI of the controller is not built in the test (no `GenControl` interactable), so the triggers' enabled states are seen in the enable and disable bytes.

Stage 3b: hotspots (`mainHotspot`: the press over a link or hot spot remembers it and selects the text link, flashes the hot spot; the release over the same link sends `MSG_CGV_FOLLOW_LINK` to the block's output and queues a pointer event so the pointer follows the new page; the pointer over a link is the view's link pointer; a drag leaving the link goes on as a plain selection; hot spots are the `GR_ESCAPE` element of the hot spot graphic's graphics string with `GenHotSpotDataStruct` (copied aligned, spline points after it) and `MSG_CT_INVERT_HOTSPOTS`/`MSG_CT_TOGGLE_INVERT_AND_INVERT` invert them with the embedded graphic's offset from `MSG_VIS_TEXT_CONVERT_OFFSET_TO_COORDINATE`; the asm's check whether a link is already being followed (`MF_CUSTOM` over the text's queue) is the kernel call `ObjQueueHasMessage(dest, messages, count)`; a queued pointer event needs a `MouseReturnParams` to write to), search (`mainSearch`: `MSG_SEARCH` with a `ContentText` of its own in the view's block, one page at a time, the next page of the file, then the next file of the book, round to the start page; a match loads its page into the view and selects it; a second search after a match that finds nothing puts up the "no more matches" box, a first one sends the control its reply message; `MSG_ABORT_ACTIVE_SEARCH` frees the text, its file and the vardata; the search block's string follows `SearchReplaceStruct`, which has Port32's own layout), the pointer (`mainContentPointer`: `MSG_CGV_GET_POINTER_IMAGE`
returns a `PointerImage` as `MSG_HELP_CONTROL_GET_POINTER_IMAGE` does, the
link pointer in `PointerImages`), copy and print (`mainCopy`): quick-copy only
with `BFF_SEND`, `MSG_CGV_CLIPBOARD_SEND`, the document name, printing page by
page into the print controller's gstate (the selection in a temporary text).
The test (`cvobj` steps 30 to 33) shows the first page of a text-only content
file ('Hello book'), follows a link to the second page and copies it to the
clipboard (38 checks, amd64 and djgpp); it clicks a link (text with a hyperlink set by `MSG_VIS_TEXT_SET_HYPERLINK`: the pointer, press, release follow it to the second page; the content file needs the character attribute array, or the text keeps its names in its own block); it also searches for "page" from the first page (the second shows) and for a string that is not there.
## 13dy. PPP password dialog, IDialup, PAD/ECI, small Breadbox items

**PPP password dialog** (`Driver/Socket/PPP`: `pppDriver.goc`, `pppInt.goh`,
`pppUIClasses.goh`, `pppAddrCtrl.goc`).  `PPPSpecialTextClass` (cut and copy
beep) and `PPPUIClass`, a process class whose thread the driver creates in the
UI process (`MSG_PROCESS_CREATE_EVENT_THREAD`, `QuerySecret`); the dialog
`PPPPasswordUI` (user name, provider, password in the asterisk font chunk
`PPPPasswordStyle`) runs there with `UserDoDialog` and a one-shot 60 s timer
that triggers Cancel.  `SetAccessInfo` no longer sets the secret; `DoOpen`
calls `SetAccessSecret` with the `taskSem` released (the dialog may wait), as
the asm did: cancel gives `SSDE_CANCEL`, no user name `SSDE_NO_USERNAME`, a
close meanwhile `SDE_INTERRUPTED`.  `SocketOpenDomainMedium` reports every
link error as one `SocketError`, so `app.pppactest` reads the cause from the
PPP status notification (`GCNSLT_PPP_STATUS_NOTIFICATIONS`, `PPP_STATUS_CLOSED`,
error bits `0x1fff`).  Test: `app.pppactest` (cancel and OK round, dialog
contents and removal), five configs.

**IDialup** (`Appl/IDialup`, new `CMakeLists.txt`, `IDialppp.goc` for
`IDialppp.asm`): the Internet dial-up application, goc as is (CRLF kept) plus
`#include <driver.h>`/`<geosdriver.h>`, `PUSHDS`/`POPDS` empty under
`GEOS_PORT32`, no braces round scalar vardata.  `UserConfirmFieldChange`
(ui library, `userUtils.goc`, exported in `ui32.gp`) was the missing import.
Test: `app.idialup` (the generic test with `[accpnt]` entries, `idialini`):
starts, lists the access points, quits; five configs.  The dial itself needs a
modem: `library.pppsock` covers the driver over the pty modem.

**Not portable:** PAD and ECI of the PPP driver exist only under `_PENELOPE`
(non-PC hardware); the PAD and VP/ECI libraries are not in the tree.  Manual
login (Term over UI/IACP) is not testable without a terminal peer.  NViewLib
needs the libraries `foam`, `viewer` and `rtflib` (headers only in the tree)
and its `nview.goh` is missing.

**Tests added:** `app.mctest` (`MessageComposerClass`: UI of the control,
typed header and content text, state by INIT/EXIT), `app.arabsrtest`
(`ArabicSearchReplaceControlClass`: both fields right to left, font 0x1FCC,
18 points, the plain controller stays left to right); amd64, djgpp, i686,
arm64, armhf.

**Breadbox apps built:** `snake` (test in `app.breadbox.snake`), `DirList`
(target `dirlapp`, geode `dirls11`; `embed_dirls11` is its help file) and
`FFind` (`FileSetCurrentPath(0,...)`, `FEP_cbData1` pointer-sized,
`SearchThread(word)`).

### 13dy addendum: more Breadbox applications (`Appl/Breadbox`, `geos_bb_app`)

Built as they are, each with a smoke test (`app.<name>`: loaded, application
object attached, quit; amd64, djgpp, i686, arm64, armhf): `geozip` (GeoZip
on `minizip`, `dirlist`, `extui`; the zip round trip itself is
`library.minizip`), `hmbase` (HomeBase; `-DGPC_ONLY` as its `local.mk`;
`0xffff` for the byte `TextStyle` arguments is `0xff`), `hinv10`
(`*fld1 == 0`), `sbarp` (Startbar, geode `sbar`; the module entries are
called directly, `SB_CALL_OPTR`/`SB_CALL_ARG`, not through
`ProcCallFixedOrMovable_pascal`).  `BreadboxApps.cmake` switches off
`-Wunused-but-set-parameter`, `-Wdangling-pointer`, `-Wunused-variable` and
`-Wcomment` for these sources (CInclude/zip.h had a nested comment, fixed).

**GeoCon3** (`Appl/Breadbox/GeoCon3`, `app.geocon3`): builds without warnings
(DOS names lower-cased under `build/lc`, `far` is `_far`, `_CS` is 0, the
segment poke of `MyInitFileEnumStringSection` and `TokenListResult` for the
64-bit `TokenListTokens` result are `GEOS_PORT32` conditionals, the static
table of panels goes through `GOCR_RESOLVE` as Row4 does).  The load failure
`CANNOT_RELOCATE` was not the kernel: `gpgeode` found the `@start MonikerArt...`
resources only in .goh files beside the .goc files, so the resources of
`art/buttons.goh` (the file is `ART/BUTTONS.GOH`) got no `GocResource` and the
moniker list pointed at a resource without a block.  `FindCaseInsensitive`
(Tools/gpres/gpscan.c) now matches every part of a name (`art/colorega.goh`).
The earlier failure on arm64 and armhf (the quit asked "save changes?" and the
app never ended) was a race of the generic test, not a port bug: the
application object and its children are realized while
`MSG_GEN_PROCESS_OPEN_APPLICATION` is still running, and GeoCon3 loads its
guardians after `@callsuper()`; a quit in that window saw half-loaded
guardians as changed.  (Which guardian came first varied from run to run, so
it was not a width or sign bug.)  `apptest.goc` step 20 now makes a
synchronous call into the application process before it sends the quit, so
the quit follows the end of OPEN_APPLICATION.  This holds for every smoke
test; amd64 and i686 run all 130 `app.*` tests green with it.

**Not built, and why:**
- `GPCBnkr`, `Bnkr30`: `bnkrdraw` (Library/TDraw) is not in the tree.
- `Graphvwr`: `webplib` (Library/WebpLib, C plus asm) has no Port32 build.
- `radio`: `radiolib` drives an FM chip over ISA ports.
- `MacroR`: asm only (MACROENG, MACRODEM), no C to build.
- `VConvert`: needs the library `meta` (Library/Breadbox/Meta, not a geode).
- `bbxcd`: needs `cdaudio` (not built; a mock CD device first).
- `NewsRead` and `BbxBrow` have smoke tests now (13dz).

### 13dy addendum 2: flllib, sitelist, ftpc, BbxChat, Webbox, NewsRead

- `flllib` and `sitelist` (Library/Breadbox) are c-api libraries and use their
  16-bit `.gp` as it is (as `ftplib`); no `*32.gp` was needed.  Both build
  without warnings (one `child` initialised in `GenLocalFileList` where a
  branch used it unset).
- `ftpc` (Appl/Breadbox/ftpc, `app.ftpc`): builds with `geos_bb_app`
  (`-DALLOW_SHOW_LOGGING` from local.mk).  It uses `GeodeGetOptrNS`, which was
  declared in `resource.h` but had no Port32 body; `Library/Kernel/Geodes/geodesGetOptrNS.c` now has one (apart from `geodesC.c`, because `test_gocres.c` defines its own `GeodeResolveOptrAt`): a
  relocated optr is returned as it is, an unrelocated one (static data) is
  resolved with the resource handles of the calling process's geode.  The
  smoke test starts and quits it; it does not talk to the `ftptest` server
  (the client needs the UI to be driven for that).  `test_apps.c` now takes up
  to nine extra geodes (`APP_E8`, `APP_E9`).
- `BbxChat` (`app.bbxchat`, IRC client): `IsValidNick(char *)` (an array
  parameter of 51 bytes was passed arrays of 16), no brace around a scalar
  `ATTR_GEN_INTERACTION_GROUP_TYPE`, one pointer compared with `\0`.
- `Webbox` (`bw97`, `app.webbox`): `\;`, `\|`, `\M`, `\-` in strings are the
  plain character, `tCommon.h` is `#include`d (it was `@include`d, which
  broke its line continuations), brace and signedness warnings.
- `NewsRead` (Appl/Breadbox/NewsRead, smoke test since 13dz).  Fixes:
  `GrLoadGStringPtr` instead of the segment:offset `GST_PTR` call;
  `sizeof(sender_name)` of a `char *` parameter was the pointer size (the
  terminator was written at byte 3 or 7 instead of 31), now
  `sizeof(NewsSenderName)`; `threadCount` was used unset when an article but
  not the thread was discarded; pointers compared with `NullHandle`.

## 13dz. idialc, the NewsRead and WebMagick (BbxBrow) smoke tests, mailhub

**idialc (`Library/IDialC`, `idialc.geo`)** is `IDialControlClass` (a
GenControl, GCN lists for PPP status) and `IDialTriggerClass` (a
GenTrigger: CONNECT / DISCONNECT, a flashing moniker while the link goes
down or up, PPP hang-up in a thread of its own, IACP launch of `IDialup`).
The asm's `IDialControl.ui` is built with `uic -g` (`geos_uic`), the
classes are in `idialcInt.goh`, the methods in `idialControl.goc`.

- The monikers are gstrings drawn with `GSDrawTextOptr`, which goc cannot
  write; under `GEOS_PORT32` the .ui has the text inline
  (`GSDrawText x,y,<"CONNECT">`).  The Esp form of `GSSetTextAttr` has 19
  arguments, `gstring.h`'s macro 15: `idialcUIClasses.goh` redefines it.
- A moniker chunk holds the gstring from byte 6; the 16-bit `TextAttr`
  after its opcode is not the C struct (not packed): unpacked by hand
  (`UnpackTextAttr`).  `SetMonikerCharacterKerning` is called on
  `MSG_META_ATTACH`.
- A timer's `TIMER_EVENT_CONTINUAL` message is queued to the object's
  thread: a test that waits inside the process thread's
  `MSG_GEN_PROCESS_OPEN_APPLICATION` never sees it.  `idialctest` runs its
  checks in a thread of its own and holds the quit
  (`MSG_META_QUIT` re-posts itself until the checks are done).
- The AUI removes the trigger feature at the advanced level: `test_apps.c`
  has `APP_UILEVEL_INI` (`interfaceLevel = 0`, defined by the test entry's
  `idialcui` key).
- Test `app.idialctest`: offline at start; PPP_STATUS_OPEN gives the
  DISCONNECT action, OPENING and other types are ignored; width between
  20 and 400; the online action flashes (at least 3 moniker changes);
  CLOSED gives CONNECT again and a stable moniker.  Not covered: the
  kerning poke on attach, the hang-up thread against a real link.

**Tools.** `gpgeode --follow-ifdef` (`FOLLOW_IFDEF` in `geos_geode` /
`geos_bb_app`) evaluates `@ifdef`/`@ifndef`/`@else`/`@endif` and `@define`
when it counts the `@start` resources (`GOC_DEFINES` are passed as `-D`);
before, a resource in an inactive `@ifdef` (NewsRead's
`COMPILE_OPTION_*`) was imported as `__goc_resource_X` and the geode did
not load.  The host tools have to be rebuilt (`geos_host_tools`) on every
configuration.  `ECLMemExists` (exported, no body before) is in
`lmemErrorCheck.c`.  `geos_bb_app` takes `C <file.c>` for plain C sources
(NewsRead's `BUCKETHA.c`).  `UserGetSystemShutdownStatus` (ui, asm only
before) is in `userUtils.goc` and exported by `ui32.gp`.

**NewsRead.**  `app.newsread` (smoke); the NNTP test is `app.newsread.nntp`
(13eg).  NewsRead talks NNTP from its own threads on UI actions (account
dialog, group list).

**mailhub (`Library/Mail/MailHub`, `mailhub.geo`).** The C of the hub (QP,
Base64, UU, header parsing, address parsing, accounts, socket connect);
`mailhub32.gp` exports the names as C names (the 16-bit gp has
upper-case).  `PUSHDS`/`POPDS`/`SET_DS_LIB_DGROUP` of `mailhub.goh` and
`bbxmlib.goh` are empty under `GEOS_PORT32`, the progress callback of
`MailPutBase64Encoded` is called directly.  Test `app.mhtest`
(QP and Base64 decode, `MailGetHdrValue` (field names in capitals, lines
ended by CR), `MailMessageInit/Close`, the address parser).

**WebMagick (`Appl/Breadbox/BbxBrow`, `app.bbxbrow`).** Smoke test: the
application comes up with its window and quits.  Port changes:
- `ASMTOOLS/asmtoolsManager.goc` is the C of the asm: `WakeUp`/`Block`
  (the progressive loader's wait: `Block` returns when the load is done or
  the bytes are there, else after one tick, the caller rechecks; the kernel
  thread queues are asm), `SetVidBW`, `OpenConnection` (a thread asking the
  TCP/IP domain to connect access point 1), the stack check is not needed.
- `bbpcfm.h`: the driver entry calls (`ProcCallFixedOrMovable_pascal`
  casts) call the entries directly under `GEOS_PORT32`.
- A mouse event's `MouseReturnParams` is NULL (13x): the `MSG_META_PTR` /
  `MSG_META_LARGE_PTR` / `START_SELECT` / `START_MOVE_COPY` handlers test
  it (the busy-cursor override from the HTML pointer image needs the
  returned image and does not work yet).
- The fetch engine's kill loops spun on `isBusy` / `action`; the threads
  take turns, so they sleep a tick (`FETCH_SPIN_WAIT`).
- `NamePool`: `token + CA_NULL_ELEMENT` is an int in C (65553 for token 18):
  wrapped to a word (`NP_ELEM`); a token that was found again (a MIME type
  associated twice) read a wrong element and failed `EC_ERROR_IF`.
  This is in Html4Par (`wwwtools/namepool.goc`), so it was a bug of that
  library too.
- Scalar vardata with braces (`ATTR_GEN_INTERACTION_GROUP_TYPE = {x}`)
  warns in C: written `= (x)` (same goc output in 16-bit).
- `StatText.goc` wrote through an unset pointer when the text id was bad
  (the 16-bit build too): now the output buffer.
- The test needs 13 embedded geodes (`test_apps.c` has `APP_E1`..`E13`).
- Not done: functional tests against in-test HTTP/FTP servers (page load,
  images, cookies, bookmarks).


## 13ea. BbxBrow loads a page from an in-test HTTP server

`app.bbxbrow.http` (`Port32/Tests/Appl/test_bbxbrow.c`, driver geode
`Port32/Tests/Geode/bbxtest.goc`): the browser fetches /index.html through
`wmg3http.geo` from a server thread of the test and shows its title and URL.
Port32 fixes found on the way:

- BbxBrow: handles and optrs that were `word`/`dword` (`G_allocBlock`,
  `extraData`, `htmlMsg`, `loadProgressData`, `ret` of LoadURLToFile,
  LoadURLByDriver, LoadFILEURL) are `MemHandle`/`optr`; HandleHTMLError
  resolves `htmlMsg` with `GOCR_RESOLVE`.
- Html4Par: `T_cellArrayHandle`/`T_tableArrayHandle` are optrs (the
  `CAH_`/`TAH_` macros use OptrToHandle/OptrToChunk); the empty page state
  resets the single-attribute flags.
- Text library: `MSG_VIS_TEXT_CREATE_STORAGE` creates the region array
  (regionFlag), `MSG_VIS_TEXT_FREE_STORAGE` frees it,
  `MSG_VIS_TEXT_FREE_ALL_STORAGE` is ported (textInstance.goc, was missing),
  `MSG_VIS_LARGE_TEXT_CREATE_DATA_STRUCTURES` frees old lines,
  ElementArrayLock sets HF_LMEM temporarily on chainified element blocks.
- Kernel: `GeodeUseLibrary`/`GeodeUseCommon` write `*err` only on failure
  (callers preset it, as with the 16-bit kernel).
- URL drivers wmg3ext/wmg3ftp/wmg3http are built with PROTOCOL 7.0 (the
  browser's URL_DRV_PROTOMAJOR).
- Steps added later: a second page typed, Back and Forward (the browser
  revalidates: the server sees conditional GETs with If-Modified-Since and
  answers 304, the page comes from the source cache), Reload, a 404 page,
  a non-page file (the download dialog offers the name, Save puts the 3000
  bytes into the documents), an address nobody listens on.  The test waits
  for the browser to be idle (NavigateStop not enabled, twice in a row)
  between steps.
- Port bug found: NAVCACHE.goc and URLTEXT.goc counted down with
  `word i` and `(int)i>=0`; the 16-bit int was signed, here the cast stays
  non-negative, the loop ran on to ChunkArrayElementToPtr(65535)
  (NULL_ELEMENT_PASSED_TO_CHUNK_ARRAY_ROUTINE on Back).  Now `(sword)i>=0`.
- Not done: frames (ftpc server test: 13eb; webplib and Graphvwr: 13ec).

## 13eb. ftpc against an FTP server, and the Word Matcher

`app.ftpc.server` (`Port32/Tests/Appl/test_ftpc.c`, driver geode
`Port32/Tests/Geode/ftpctest.goc`) and `app.wordmat`
(`Port32/Tests/Appl/test_wordmat.c`, driver `Port32/Tests/Geode/wmtest.goc`,
application `Appl/WordMat`).  Both run on amd64, i686, arm64, armhf, djgpp.

ftpc.server:
- The driver geode runs an FTP server thread on 127.0.0.1:2121 (PASV data
  connections on 2200; USER/PASS, TYPE, PWD, CWD, PASV, LIST/NLST, RETR,
  STOR, QUIT).  The test drives the real UI: the connection dialog, a new
  site entry ("127.0.0.1:2121" as host:port in the site field), Connect,
  the remote list (data.bin, sub), a download (the 300 bytes land in
  DOCUMENT), an upload (400 bytes, the server compares them), Close.
- Tree: the test creates PRIVDATA/WASTE (SP_WASTE_BASKET; the directory
  list makes a temporary file there).  The upload waits until the
  download's progress dialog is gone.
- flllib `MSG_GEN_FILE_LIST_GET_INFO` documents NULL out-parameters but
  dereferenced them; with `GEOS_PORT32` they are checked (ftpc passes NULL).
- DOS lists its names in capitals: the driver compares names ignoring case.

wordmat:
- `Appl/WordMat/CMakeLists.txt` (`WORDMAT_PORT32`: two
  `ATTR_GEN_TRIGGER_INTERACTION_COMMAND` lines without braces, as the
  16-bit goc output stays unchanged under `@else`).
- The driver enters words in the search line: for a word that is not in the
  list the application asks, the driver answers yes (a dialog child of the
  application object); `?` patterns find words; a list item is picked,
  deleted (question answered), another renamed through its dialog.  The
  list items are read from the monikers.  The word list file "WM Words" in
  USERDATA/Word Matcher is checked at the end.
- Port bug: `WMI_ResizeBlockInMem` (wmlib) called VMDirty on a plain
  memory block (the uncompressed copy of a VM block); the 16-bit kernel
  ignored it, here it is VM_NOT_A_VM_BLOCK.  Skipped under `GEOS_PORT32`
  (`WMI_DirtyCompressed` marks the block).
- Not done: the real WordMat launched from CWord's IACP check (cwordtest
  still uses a stand-in server for the launch).

## 13ec. webplib and the Graphics Viewer

`library.webplib` (`Port32/Tests/Library/test_webplib.c`) and
`app.graphvwr.pictures` (`Port32/Tests/Appl/test_graphvwr.c`, driver geode
`Port32/Tests/Geode/gvtest.goc`).

webplib (Library/WebpLib, the lossy VP8 WebP decoder of the Graphics Viewer;
`webplib.lib`, exports WebPImportBegin/Next/Destroy):

- `webpfilter.c` is the C twin of `webpfilter.asm` (WebPFilterSimple, 24, 26:
  one shared edge filter, the arithmetic of the C reference in webpcore.inc).
- `webpint.h`: the decoder state `core[]` is `void *` words under
  `GEOS_PORT32` (1536 of them) so the pointers in it are aligned; the code
  segment pragmas of webpcore.inc are 16-bit only.
- The test decodes every image of `Library/WebpLib/tests/images` through the
  geode (VM bitmap, PackBits rows) and compares the CRC-32 of the unpacked
  rows with libwebp's; all 16 images are bit-identical on amd64, i686, arm64,
  armhf and djgpp.  Refusals (not WebP, VP8L, ALPH, ANIM, truncated, over
  2048, width 0, bad start code), API misuse and damaged data end in an error
  status, never in a crash.

Graphics Viewer (Appl/Breadbox/Graphvwr, `graphvwr.geo`, built with
`geos_bb_app`): started as the UI starts an application; the test driver
opens picture files through `MSG_GEN_DOCUMENT_GROUP_OPEN_DOC` (what the
viewer's file box sends) and the test finds the picture's pixels in the
screen (`ghal_display_read_back_rect`, new: the whole screen in one round
trip to the X server) against reference pixels: WebP (3 images), PNG, BMP,
PCX (8 bit), GIF and JPEG, each pixel-exact.  Port32 fixes found on the way:

- The file-format structures (`ImpBMPFileHeader` and the others of
  impbmp.h, imppcx.h) are `GEOS_PACKED`: the BMP header is 14 bytes in the
  file, not 16 (every BMP was "wrong format"); `BVFileAttr` (the records
  FileEnum returns) is packed too (a padded record overran the buffer and
  corrupted the heap).
- `ImpGIFInBuffer.val` is `sdword` (a 64-bit `long` broke the two-word
  overlay of the GIF bit reader).
- The bitmap header of a VM block is no longer read at fixed offsets
  (`ptr[0x1a]`, `[0x28]`): `IB_WIDTH/HEIGHT/TYPE/PALOFFSET` in ibcommon.h
  use the EditableBitmap (`EB_BM`) here and the old offsets in the 16-bit
  build; palettes of BMP, GIF and PCX imports went to the wrong place
  (the PCX came out blank).
- Pointer/NULL comparisons (`IBP_status != NullOptr`, `== NullHandle`).
- goc (port branch of Tools/goc/output.c): a vardata whose value is one
  parenthesised expression (`ATTR_GEN_CONTROL_PROHIBIT_UI = { (..) }`) is
  written without the braces (gcc: "braces around scalar initializer");
  the 16-bit goc output is unchanged.
- The test needs `PRIVDATA/WASTE` (the viewer imports through a temporary
  file in the waste basket; without it every import ended in a system error
  dialog that blocked the application thread).

## 13ed. PPP manual login (the login server of GeoComm)

The 16-bit PPP driver can hand its line to a login application (an access
point with `useLoginApp` and `loginApp`, the name looked up in the ini
category `login applications` for the token) before it starts PPP: the user
logs in to the provider's terminal, and the callback of the driver finds the
first PPP frame (7E FF 03, each byte possibly escaped) in what the terminal
reads.  Ported:

- `Driver/Socket/PPP/pppDriver.goc`: `GetLoginMode` (called by
  `SetAccessInfo`, flag `CS_MANUAL_LOGIN`), `InitManualLogin` (an event
  thread of `PPPLoginClass` takes the answers, `IACPCreateDefaultLaunchBlock`
  with `ALF_OPEN_IN_BACK | ALF_DO_NOT_OPEN_ON_TOP`, `IACPConnect`, the
  notification block with a reference count, recorded
  `MSG_META_NOTIFY_WITH_DATA_BLOCK(GWNT_LOGIN_INITIALIZE)` by
  `IACPSendMessage`), `DoLoginInitComplete` (state `PLS_LOGIN_INIT` ->
  `PLS_OPENING`: the line is opened or dialled as for an open without login
  -> `PLS_LOGIN`, `StartManualLogin` hands over the strategy, the port, the
  callback), `LoginCallback` + `ScanForPPPData` (the asm's FSM of six
  states), `DoLoginComplete` (the notifier of the serial port taken from the
  application, `PPPSetAccessInfoAfterLogin` = the automatic address, then
  LCP and the bytes the callback took are fed to the core), `StopManualLogin`
  (`GWNT_LOGIN_DETACH`, from `DrStopLinkConnect` in the states
  `PLS_LOGIN_INIT`..`PLS_LOGIN`; the application's answer ends the login) and
  the error word of a failed login (`SSDE_LOGIN_FAILED`, or the quiet
  `_NO_NOTIFY` of `LR_NO_NOTIFY`).  The poll of the serial port skips the
  link while it is in `PLS_LOGIN`.  The answers of the application are
  messages (`MSG_PPP_LOGIN_INIT_COMPLETE`, `MSG_PPP_LOGIN_COMPLETE`) of the
  event thread, which queues them for the driver's thread.
- `CInclude/Internal/login.goh` (CRLF): under `GEOS_PORT32` `LAI_strategy`
  is a pointer (the serial driver as `DriverCall` takes it) and
  `LAI_callback` a C function `Boolean cb(word token, byte *data, word
  *count)` (TRUE: the PPP data is found; `*count` the bytes that are not PPP's).
- GeoComm (`Appl/Term`) as the login server (`_LOGIN_SERVER`, off in the
  16-bit build, `DEFINITIONS _LOGIN_SERVER=1` for the port's `termui.ui`
  only): `TermApplicationClass` takes the three notifications and queues
  `MSG_TERM_LOGIN_INIT`, `MSG_TERM_ATTACH_TO_PORT`,
  `MSG_TERM_DETACH_FROM_PORT` for the process; the login phases and variables
  (`loginPhase`, `loginSem`, the saved port and driver) as in the asm; the
  serial open skips opening the port in `LP_ACTIVE`; the reader passes what
  it reads to the callback and, when it finds PPP, gives the port up
  (`serialPort = NO_PORT`) and queues the detach with `LS_CONTINUE`; the
  Hang Up trigger is replaced by the login's Close (`ContinueLoginTrigger`,
  `LS_CONTINUE`).  Deviation: the 16-bit login-server build never calls
  `RestoreState`, so GeoComm there has no port of its own; this one does, and
  closes it at `MSG_TERM_LOGIN_INIT` (the driver wants the line).
- Not ported: PAD and ECI (`_PENELOPE` / `_RESPONDER` only; their libraries
  are not in the tree).

`app.term.login` (Port32/Tests/Appl/test_termlogin.c): GeoComm started by the
UI, COM1 a pseudo terminal, the far end a provider thread with the PPP peer.
The socket open of a link whose access point asks for the login application
brings GeoComm to the login UI; the provider's prompt appears on its screen,
the user name typed into it goes to the line, the provider starts PPP, the
callback finds the frame and the open completes (LCP, PAP, IPCP) with GeoComm's
UI back; a UDP datagram goes through and back; the link closes.  A second
open is ended by the client (force disconnect) while the user logs in: GeoComm
told to stop, the open fails, its UI is back.  amd64, repeated 15 times.

## 13ee. The games beside the 16-bit original (`gameref-cmp.sh`), and GrShiftDrawMask

`Port32/tools/gameref-cmp.sh APP [BUILD]` (APP: msweep, pyramid, sokoban,
solitaire, hearts) does what `sbref-cmp.sh` does for the Scrapbook: the
original 16-bit game from the ensemble target (`world/games/<geode>.geo`) is
started by `geosrun.sh` in QEMU (TCG, 640x480, 64K colours) and its screen
dumped; the port draws the same state (the application's test, step
`GAMEREF_STEP`, default 1, through `<X>_SHOT`).  Results in
`Local/shots/gameref-APP-{ref,port,cmp}.png`.  The reference runs without
the test's boot ini, so its desktop (wallpaper, icons, mouse pointer) is
there and the application has no focus when the screen is dumped: the
background, the title bar's colour and the task bar's highlight differ on
purpose.  The games with a random deal (Pyramid, Solitaire, Hearts) differ in
the cards dealt; everything else is compared in regions.

- **Mine Sweeper** (`msweep.geo`): the same window, field, counters and
  buttons (the region of the application is pixel-identical).  The
  Breadbox "Mine Field" (`Appl/Breadbox/FunPak/Mine`, `app.breadbox.mine`)
  is not part of the 16-bit ensemble: no original to compare.
- **Sokoban**: step 0 (the New/Open dialog, `Shot(0)` is new in
  `test_sokoban.c`) is identical to the original's.  Step 1 (level 1) cannot
  be compared: the original needs the dialog answered (a mouse click through
  `GEOSRUN_MONITOR` was not tried).
- **Pyramid**: the pyramid, the hand, the talon, the markers of the empty
  decks and the window are identical in layout; the cards differ by the
  deal.  The markers of the empty decks (the light blue 50% mask on the
  green) were one pixel off in the dither phase: a port bug, see below.
- **Solitaire**: window, deck positions, the score line, the markers of the
  empty foundations and the Quick Tips box identical; cards differ.
- **Hearts**: window, the four hands, the score table and the pass dialog
  identical; the markers (under the dialog) identical after the fix below;
  cards differ.
- **CD Player** (`Appl/Calendar/CDPlayer`): not compared.  The 16-bit original
  is not part of the ensemble and its build needs `cdrom.ldf`, which the
  16-bit `Library/CDRom` does not produce here (`pmake` of the library gave
  the geode but no .ldf); and there is no CD drive to show: the port's
  window says "no MSCDEX" without one.  No real CD drive is touched in
  either case.

**The port bug the comparison found: `GrShiftDrawMask`.**  The 16-bit kernel
lines the draw masks of a GState up with the screen position of the
window's origin whenever a window is made ready for drawing with a GState
(`WinValWinStruct`, `GrShiftDrawMask` in `graphicsUtils.asm`: the device
position of the window's (0,0), `W_ditherX/Y`, `W_pattPos`, and the three
masks of the GState rotated to it).  The C port had `GrShiftMask` but never
called it for this: `W_pattPos` was the window rectangle's corner, so a
pattern (the 50% mask of a marker, a dithered area) started one pixel off
in a window whose document origin is at an odd device position (the content
of the Pyramid and Hearts windows).  `WinValWinStruct`
(`Library/Kernel/Win/winIndividual.c`) now ends with `GrShiftDrawMask(gs,
w)` as the asm does: the origin through `W_TMatrix` and the window's rectangle
(as `WinTransCoord`), the dither and pattern position from it, the three
masks shifted when the shift changed.  After it the markers of Pyramid and
Hearts are pixel-identical to the original's.  This touches every
dithered or masked drawing: the display tests of the amd64 build all
passed with it except `app.cword.board`, which failed in the same run
with `HANDLE_FREE` after the Word Matcher launch (IACP check), while
other uncommitted work on that test and the Word Matcher was in the tree;
it needs a rerun on the integrated tree.

## 13ef. CWord uses the real Word Matcher; BbxBrow frames, errors, meta refresh

**CWord IACP check.**  `app.cword.board` launches the real Word Matcher
(`Appl/WordMat`, `app.wordmat`, token "WMat") through `IACPConnect`
instead of the stand-in `wmatsrv` (removed; `iacpsrv.goc` is now only the
Web Browser "GlbI" stand-in `glbisrv`).  `LaunchWordMatcher` of CWord passes
no word (the launch block carries only CWord's name, flag
`ALF_OVERRIDE_MULTIPLE_INSTANCE`), so there is no word to see arrive; the
test checks that the real application starts, opens its list
(`USERDATA/Word Matcher/WM Words` is created) and that a second launch
reuses the single instance.  Pitfall found on the way: test directories
are reused, and an old `WORLD/wmatsrv.geo` of an earlier run was found
first by `LocateServerApp` and loaded as the server; the test now clears
`WORLD` before it puts the geodes there.

**Kernel: block ownership of file change notifications.**  The
`FCNT_BATCH` data block of `FSDSendNotify` was made by the thread of the
file system operation and so owned by its geode.  When that geode exited
(the Word Matcher closing its list) while the notification was still queued
for a file selector (CWord), the geode's handles were freed with it and the
recipient's `MemLock` hit `HANDLE_FREE`.  `FSDSendNotify`
(`Library/Kernel/File/fileNotify.c`) now gives the block to the kernel
(`HandleModifyOwner(block, 0)`) before the reference count is set, as the
other kernel-sent blocks (`sysNotification.c`).

**BbxBrow (`app.bbxbrow.http`)** reads the 16-bit source:
* Connection errors are not dialogs: the driver returns
  `URL_RET_MESSAGE` with an HTML message ("Error contacting host", resolve
  and receive errors, 404) shown as the page; the browser flags
  `SE_LINK_FAILED` so it does not retry for the page.  The test loads an
  unreachable address (127.0.0.1:9), checks the window stays up with that
  address in the address line, and that a following load of a normal page
  works (the error is not kept).
* A frameset (`/frames.html`, two frames) fetches the set and each frame
  once and the window title is the set's title.
* A `<meta http-equiv="refresh">` is parsed (`EvaluateMetaData` sets the
  refresh and the timer fires), but `MSG_URL_FRAME_REFRESH_TIMER_EXPIRED`
  only fetches when `CheckConnected()` (option `CHECK_ISP`) finds a
  connected link medium (`SocketCheckMediumConnection` ->
  `TcpipGetMediumConnection` -> `LinkGetMediumAndUnitConnection`).  The test
  host has no link connection, so the refresh is not carried out, in the
  original as in the port; the test asserts exactly that (page stays,
  `/page2.html` not requested), for a page and for a frame.

## 13eh. CD audio: the CDADOS driver with a mock drive, CDAudio, bbxcd

`Library/Breadbox/CDADOS` (the `cdados.drvr` of the 16-bit build, asm in
`CDAMain.asm`, `CDAStrat.asm`) is ported to C, one C file per asm file
(`CDAMain.c`, `CDAStrat.c`), with the request layout of the two sides in
`cdados.h`.  The strategy keeps the functions of the original (8 number of
drives, 10 MSCDEX version, 12 drive letters, 14 driver info, 16 call
driver: CL = drive letter, request in `DR_farPtr`, data of IOCTL requests
in `DR_dsSi`).  The request header is the packed `CDARequest`.

Two backends:
* **MSCDEX** (dos32/djgpp): the request is copied into a conventional
  memory block (4096 bytes, data at offset 64) and passed with
  `ghal_dos_int(0x2f, AX=0x1510)`; the address field of the header gets
  the real-mode far pointer of the data.  Tested with `fakemscdex`.
* **Mock drive** (`cdaMock.c`, every host): selected by the environment
  variable `GEOS_CDAUDIO_MOCK=<host path of a text file>` (preferred over
  MSCDEX).  Never touches a real CD drive or block device.  The file:
  `drive <letter>`, `speed <n>` (the disk runs n times faster while
  playing), `upc <14 digits>`, `audio <seconds>` / `data <seconds>` (one
  line per track, up to 99).  Track 1 starts at absolute sector 0 = Red
  Book 0:02:00.  The play position follows `ghal_time_monotonic_ns`; a stop
  of a playing disk pauses it, of a paused disk stops it; the busy bit
  (0x200) is set in the status while playing.  Eject empties the drive
  (door open); closing the tray reads the file again (a new disk by
  rewriting the file).  IOCTL input 0,1,4,6,7,8,9,10,11,12,14,15 and output
  0,1,2,3,5 are answered.  Nothing is audible.
* Geodes may import only kernel exports: the driver uses `memcpy` and its
  own number/keyword helpers (no `strcpy`/`strncmp`/`atoi`), and
  `ghal_fs_open/read/close` were added to `ghalExports`
  (`Tools/kexports/kexports.c`) to read the disk file.

`Library/Breadbox/CDAudio` (`cdaudio.lib`): `cdaudio_asm.c` is the
four wrappers of `cdaudio_asm.asm` calling the strategy with `DriverCall`;
`cdaudio32.gp` lists the 24 exports in `cdaudio.gp` order.  Fixes in
`cdaudio.goc`: `long` -> `sdword`, packed structs, `sbyte` return values
(arm `char` is unsigned, results are compared with -1), `GeodeLoadDGroup`,
`PUSHDS`/`POPDS` empty, the data pointer of IOCTL requests passed
separately (`Call_CD_Driver_Data`).  16-bit goc output is unchanged
(`GEOS_PORT32` guards).

`Appl/Breadbox/bbxcd` (the CD Player): the global hotkeys (F4..F8 with
shift) of the original keyboard monitor asm are a `ImAddMonitor` monitor
(`ML_DRIVER + 1`) under `GEOS_PORT32`; `FOLLOW_IFDEF` for goc; `long` ->
`sdword`; `DatabaseEntry` packed (the `bbcdplay.dat` stays DOS16
compatible); `pascal` -> `_pascal`; a string literal written by `sprintf`
(`char *string = "25"` in `RedrawCalendar`, segfault) is a buffer.

Tests: `library.cdaudio` (no drive = demo mode; mock disk: version, drives,
status, length, track types and starts, UPC, play range with track change,
play to the end, pause/resume/stop, volume, lock, eject, new disk through
rewriting the file and closing the tray; on djgpp MSCDEX through
`fakemscdex`) and `app.bbxcd` (`bcdtest` driver presses the triggers; the
test reads the drive through its own driver requests: play, forward,
rewind, stop, play again, eject, new disk, end of the disk).  The test
presses Play again until the drive plays: right after Stop the player
swaps the Play trigger's moniker (not usable, then usable again via the
application queue) and a press in between is lost, as it is for a user.
The CDPlayer of the Calendar (`Appl/Calendar/CDPlayer`) cannot be compared
with the 16-bit original: there is none in the ensemble build (no
`cdrom.ldf`).

## 13eg. NewsRead over NNTP (`app.newsread.nntp`); gpres follows `@ifdef`; text huge array getters

**Test.**  `Port32/Tests/Appl/test_newsread.c` with the driver geode
`Port32/Tests/Geode/newstest.goc` (built when `geode_newsread` exists).  The
driver runs a small NNTP server on `127.0.0.1:1119` (one connection after
another, the way the reader connects per action and does not send QUIT) and
presses the reader's UI (objects found with `GeodeGetGeodeResourceHandle` and
the `__goc_xrs_`/`__goc_xch_` names of `newsread_res.h`).  `[newsreader]` of
geos.ini holds the server (`127.0.0.1:1119`), real name, address and
organization.  The test checks: "Update List" (LIST, four groups in the
dialog), subscribing three groups by name (`test.gamma` empty: the box "No
news in this group."; `test.beta` on a server whose XOVER answers 500: the
reader falls back to HEAD per article; `test.alpha` with XOVER 1-3 and three
threads in the tree), the exact verb sequence the server saw, Read (the
question "connect now to download the message?" answered Yes, then BODY and
the text shown in the message window) and "Create New" + Send (the server
receives From/Newsgroups/Subject/Message-ID/Organization, blank line, body;
240 and the reader's box).  Runs on amd64, i686, arm64, armhf and djgpp.
Not covered: AUTHINFO (480), the 16-bit-only debug window.

**Port bugs found.**
- `ExtUI/TREE/tree.goc`: `itemIndex + 1` with `itemIndex == 0xFFFF` is 65536
  in 32 bit and went to `HugeArrayLock`/`HugeArrayDelete`/`ADD_LINES` as an
  element number (crash in `MSG_EXTUI_TREE_NODE_ATTACHED`); the sums are
  `word` again as in the 16-bit code.
- `ExtUI/Table/Table.goc`: after `MSG_GEN_DYNAMIC_LIST_REPLACE_ITEM_MONIKER`
  (which may move the object's block) `DRAW_FIELD_TEXT`/`..._BITMAP_TEXT` used
  the stale `pself` (garbage handle in `MemFree`); `pself` is dereferenced
  again.
- `Tools/gpres/gpres.c`, `cmake/GeosGoc.cmake`, `cmake/GeosGeode.cmake`:
  `gpgeode --follow-ifdef` (module table `GM_resources`) skipped `@start`
  resources inside a dropped `@ifdef`, `gpres` (the `GOCR_RES_*` numbers of
  `<geode>_res.h`) did not, so after the first dropped resource every number
  pointed at another resource (`GeodeGetGeodeResourceHandle`,
  `__goc_resource_handles[n]`; NewsRead's article tree bitmap optr landed in a
  one-chunk block).  `gpres` takes `--follow-ifdef` and `-D<name>` (always
  `GEOS_PORT32`); `geos_goc` has `FOLLOW_IFDEF`, `geos_geode` passes its own.
  The numbering of BbxBrow and bbxcd changes (now consistent).
- `Library/Text/Text`: `MSG_VIS_TEXT_GET_ALL_HUGE_ARRAY` and
  `MSG_VIS_TEXT_GET_SELECTION_HUGE_ARRAY` were not ported (the dispatcher
  returned 0: NewsRead's post crashed in `HugeArrayGetCount(.., 0)`); added to
  `textMethodGet.goc` and declared in `tVariable.goc` (a method that is not
  `@extern`-declared there is compiled but never dispatched).

**As in the 16-bit code (not port differences).**  `PostMessage` sends the
closing NUL of the text with the last huge array block (`HAL_COUNT` of the
block, the `count--` only ends the loop), and the dot doubling of
`PrepareText` never fires (`lastCR` is cleared at the top of the loop).  The
test records both.

## 13ej. MacroR (`app.macror`) and the Meta library (`library.meta`)

**MacroR** (`Appl/Breadbox/MacroR`): the macro recorder's engine
`MACROENG/macroengManager.asm` is a C port (`macroengManager.goc`) over the
input manager C API (`CInclude/Internal/im.h`): two monitors (`ML_DRIVER+1`
for the hotkeys, recording and the click sound, `ML_COMBINE+1` for the
mouse position) and a playback thread that sends the recorded events with
`MF_FORCE_QUEUE` to `ImInfoInputProcess()`.  A recorded event is five words
(message, cx, dx, bp, ticks) as in 16-bit, so macro files stay compatible
(message numbers are the 16-bit ones; `MCE_message` is a `word`).  The
hotkey table of `macrodem.goc` holds optrs to static objects: the 32-bit
build makes a runtime copy with `GOCR_RESOLVE` for `MacroSetHotkeys`.
`macror32.gp` keeps the resources as `object` (the process thread): with
`ui-object` the UI thread calls into the process while the process thread
sends the kernel-queued auto-save to the UI thread, and the kernel has no
`MF_CALL` deadlock avoidance.  `app.macror` (driver `mcrtest`): Shift-F9
starts and ends recording, two keys, a pointer move and a button are
recorded (82 bytes, 8 events, the pointer event synthesized before the
button), playback delivers the keys in order, F9 aborts a slow macro, the
buffer overflow sets the status flag.

**Meta** (`Library/Breadbox/Meta`, `meta.geo`): the drawing layer under
VConvert: `Meta_*` commands draw into a gstring, `ReadHPGL`/`ReadCGM` turn
plotter and metafile files into the same calls.  `meta32.gp` exports the
C names (`Meta_Line`, ...; the 16-bit build exports the Pascal upper case
ones).  Changes: `ReadCGM`/`ReadHPGL` return `TransError`; the progress
callback and the CGM element handlers are called directly (no
`ProcCallFixedOrMovable_pascal`); `cgmraw.goc` reads words/bytes through
helpers (no cast lvalues); `DUMP` (a debug aid that wrote the file `dump`
on every conversion) is off in the 32-bit build; `CGM_MAXARGNUM` is 4000 on
a 64-bit host (a `MemAlloc` is 64 KB at most and `union U_args` is 16
bytes there).  `library.meta` draws a line, polyline, rectangle and
ellipse and converts an HPGL and a CGM file, reading the gstring back
element by element.  VCImpex and VConvert follow in 13ek.

## 13ek. VConvert, VCImpex and the entry numbering of unrelocated classes

**VCImpex** (`Library/Breadbox/Impex/VCImpex`, `vcimpex.geo`, in
`SYSTEM/IMPEX`): the translation library of CGM and HPGL (import only)
over the Meta layer.  `vcimpexManager.asm` is replaced by
`VCImpex/vcimpexMain.goc`: the format table (`FormatTable`: "CGM" `*.cgm`
and "HPGL" `*.plt`, both with the import UI), `TransLibraryHeader`
(graphics), `TransImport` (the float stack the asm allocated around
`ImportProcedure`), `TransGetImportUI`/`TransGetImportOptions` (the boolean
options of the dialog), `TransGetFormat` (don't know),
`TransExport` (`TE_EXPORT_NOT_SUPPORTED`).  `imptproc` passes `(optr)0` to
`Meta_Start`.  `library.vcimpex` (impex entries of the library): the
header, an HPGL file and a CGM file imported into a gstring, with the
element counts of `library.meta` (14 elements each), an unknown format
number gives `TE_INVALID_FORMAT`.

**VConvert** (`Appl/Breadbox/VConvert`, `vconvert.geo`): the 16-bit
`asmtools/asmtools.asm` (two GrObj transfer format helpers) is the C file
`asmtools/asmtoolsManager.goc` (`MSG_GB_CREATE_GSTRING_TRANSFER_FORMAT` /
`MSG_GB_CREATE_GROBJ_TRANSFER_FORMAT` of the body).  The goc runs with
`FOLLOW_IFDEF` (resource numbering).  `app.vconvert` (driver `vctest`):
the window, the format (HPGL / CGM) and a file, Convert; the result is read
from the clipboard.  Four runs: HPGL and CGM as gstring (the counts equal
the direct conversion of `library.meta`), CGM and HPGL as GrObj objects
(`CIF_GROBJ` is on the clipboard; the conversions run twice in a row on one
content file).

**Kernel**: the entry numbering of classes in an unrelocated object block
(`GeodeEntryToReloc`/`GeodeRelocToEntry`, `ObjUnRelocateEntryPoint`) took
only the libraries the geode itself names.  The GrObj body VConvert
builds holds objects of `VisSplineClass` (spline library), which VConvert
only gets through grobj, so closing the VM file failed with
`CANNOT_UNRELOCATE`.  The numbering is now the geode's own libraries in the
order of its .gp file, then breadth first the libraries those use
(`EntryLibraries`, `GeodeEntryLibrary`, `GeodeEntryLibraryIndex` in
geodesLoad.c); the numbers of the first ones are unchanged, so existing
files stay readable.

## 13el. The SSL library, https through wmg3http (`library.ssl`, `library.ssl.tls`, `library.urldrv.http`)

`Library/SSL` (`ssl.geo`, 128 C files, 54 000 lines) is SSLeay 0.9.0b of
1998 (SSL 2/3 and TLS 1.0 client, RC4 and MD5/SHA-1, RSA, the X.509 and ASN.1
code).  The port builds the software form of the 16-bit sources (without
`COMPILE_OPTION_HOST_SERVICE`, which hands the work to a host service) and
adds `ssl32.gp` with the C names of the exports (the 16-bit `ssl.gp` has the
upper case Pascal names); the 16-bit build is unchanged.  `GEOS_MEM` (the
SSL 2 packet buffers in the GEOS heap, with pointer to offset conversions) is
off: the buffers come from `malloc`.  What the 64-bit hosts needed:

* **Big numbers**: `bn.h` used `THIRTY_TWO_BIT` with `unsigned long` words
  (and `SIXTEEN_BIT` under `__GEOS__`).  On LP64 hosts (amd64, arm64) the
  words are 64 bit (`SIXTY_FOUR_BIT_LONG`, the DEC Alpha setting), else 32
  bit (i686, armhf, DJGPP).
* **Digest state words**: MD5 and SHA-1 kept their state in `unsigned long`
  and cast the input to that type (`L_ENDIAN` shortcut): the words are
  `unsigned int` (`SSL_WORD32`), MD5 of an 80 byte message was wrong before.
* `CALLCB0..6` (callbacks through `ProcCallFixedOrMovable_pascal`) are plain
  calls; `PUSHDS/POPDS` (segment registers) are empty; `-UMSDOS` (DJGPP
  defines it, the sources take it for the Microsoft world with winsock).
* `CInclude/ssl.h` had `__pascal` once (`SSL_new`).

`ssl32.gp` exports beyond the 16-bit ones the crypto routines the tests
call: `MD5*`, `SHA1_Init/Update/Final` (`SHA1()` is in `sha_one.c`, not
built), `RC4_set_key`, `RC4`, `d2i_RSAPrivateKey`, `RSA_*`, `d2i_X509`,
`X509_free`, `ERR_get_error_line`.

Tests: **`library.ssl`** (`Port32/Tests/Library/test_ssl.c`, the library's
entry numbers): known answers of MD5 (RFC 1321), SHA-1 (FIPS 180), RC4, RSA
with the throw-away key of `Port32/Tests/Data/Ssl/ssltest_key.h` (the
deterministic PKCS#1 signature of openssl, the same key encrypt/decrypt
round trip) and the parse of the self-signed certificate.  The certificate
is valid until 2046 on purpose: a later date is a GeneralizedTime, which
the 1998 parser does not read.  **`library.ssl.tls`**: the client
(`SSLv23_client_method`, `SSL_connect`, `SSL_write`, `SSL_read`) against a TLS
1.0 server of the test (`Port32/Tests/Common/ssl_tls_server.h`, written after
RFC 2246 with its own record layer, PRF, key block and Finished messages;
only the digests, RC4 and the RSA private key operation come from the
library) over the loopback domain.  The client offers `RC4_128_MD5`,
`RC4_128_EXPORT40_MD5` and SSL 2 ciphers: the 1998 library has no SHA-1
cipher suite enabled, no DES/AES, so no server of today (TLS 1.2 and up,
AES) can talk to it.

**wmg3http**: built with `SSL_ENABLE` (as `local.mk`), `library ssl` in
`wmg3http32.gp`, schemes `HTTP` and `HTTPS`.  `library.urldrv.http` has a
second server thread (port 8443, the same TLS server) and the request
`https://127.0.0.1:8443/secure`: the page arrives as a file, the server saw
`GET /secure` after a handshake without error.  `app.bbxbrow.http` embeds
`ssl` (the driver imports it); an https request through the BbxBrow window
is not tested (the HTTP server of `bbxtest.goc` has no TLS).  Not done: the
certificate is not verified (the library's default, `SSL_VERIFY_NONE`), and
a host TLS service (GAPI: the host's TLS stack, modern protocols) would be
the way to reach today's servers.

## 13em. The small test applications (`app.docui`, `app.talk`, `app.ttextdir`, `app.wccfloat`)

`Appl/Test/{DocUI,Talk,TestTextDir,WatcomCFloat}` are plain goc (no asm, no
.ui) and build as they are through `goc -cg` of their `.gp`
(`Appl/Test/CMakeLists.txt`, `GEOS_OLD_GOC_OPTIONS`), like the SDK_C samples.
Each has the generic smoke test of `test_apps.c` (application attached,
primary on the screen with a window, quit).  `talk` instantiates the
socket address controller of its domain in `GetAddressControl` and calls
`FatalError(0)` when there is none, so its test embeds the TCP/IP stack
(`ansic socket netutils tcpip lnkdrv resolver accpnt config`, `sockini`
as the other socket tests); without a domain driver the fatal error is the
program's own, not a port bug.  amd64 and arm64 pass.

Not ported: `KernelErrorTest` (asm; it exists to provoke kernel errors for
Swat) and `WebServ` (asm sample).  The games `Amateur`, `BJack`, `GWPoker`
and `Uki` (25k lines of asm with .ui) are still open: each needs a full
C rewrite of the game logic and its UI, as Hearts and Solitaire got.

## 13en. The tools of Appl/Tools (`sngen`, `wlgen`, `prntscrn`)

`Appl/Tools` has five directories. Three are ported:

- **sngen** (`sngen.app`, the serial number generator): plain goc. The
  `long double` that held the random number is a float on the FP stack
  (`FloatWordToFloat`, `FloatRandomN`, `FloatFloatToDword`), `UtilAsciiToHex32`
  takes an `sdword *`. `app.sngen` starts it.
- **WListGen** (`wlgen.app`, the word list creator for the Word Matcher):
  plain goc, with `wmlib`. `app.wlgen` starts it.
- **PrntScrn** ("Print to Screen", `prntscrn.app`): `prntscrn.asm` and
  `prntscrn.ui` are `prntscrn.goc` and the uic -g output of the `.ui`
  (prolog `prntscrnUIClasses.goh`, which names the "mask
  PageSizeControlFeatures" the `.ui` uses). The viewer of the spool files
  (graphics strings): pages counted by `GSC_NEW_PAGE`, the position of every
  page kept, the job's parameters found through `SpoolInfo` over the serial,
  parallel and file queues (`SIT_JOB_PARAMETERS`), the page and margin
  rectangles. The 16-bit build keeps `prntscrn.gp`; the port has
  `prntscrn32.gp`. `app.prntscrn` starts it; `app.prntscrn.view` (driver
  `prsctest`, `test_prntscrn.c`) writes a spool file of three pages (red,
  blue, red rectangle), chooses it in the Open Spool File box, opens it
  (three pages, current 1, close trigger enabled), checks the red on the
  screen, goes to page 2 through the page value (blue, no red), closes it
  (the screen is empty, the trigger disabled).

Not ported: **Localize** (49k lines of asm, the translation tool of the
16-bit build; its own project, see Port-Inventory.md) and **ProtoBiffer**
(it rewrites the imported-library protocol numbers in the
`ExecutableFileHeader` of 16-bit geodes; the geodes of the port have no such
table, the kernel reads the ELF or DXE3 module).

**HPrefCN** (`Library/Pref/HPrefCN`, `hprefcn.geo`, in `SYSTEM/PREF`): the
Connect module of Preferences (the serial line that offers the drives, the
port, the baud rate and the interrupt levels of the serial ports).
`hprefcn.asm` and `prefDriveList.asm` are `hprefcn.goc`, the serial value
(the Computer module's, with the maximum set at `MSG_SPEC_BUILD`) is
`hprefcnSerialValue.goc`; `hprefcn32.gp` loads the serial driver at the
library entry as `prefcomp32.gp` does. The classes of `hprefcn.def` are in
`hprefcnInt.goh`. `library.pref.hprefcn` (`test_pref_mod`, steps 61 and 62
of `pfmbtest.goc`): the module loaded as PrefMgr does, an item for every
drive of the system named by its drive, 9600 baud and COM1 from an ini file
without `[link]`, the serial ports Off; a name typed, 19200 baud and the
first drive chosen, applied: `[link] name`, `baudRate` and `drives` written.
The link itself (the remote file system driver of the swat stub, RFSD) is not
ported (Port-Inventory.md); the module only sets the ini file's keys.

## 13eo. The BestSound drivers (`Driver/Sound/BSD16`, `BSD8ST`; `driver.bsd16`, `driver.bsd8st`)

The Sound Blaster 16 and Sound Blaster Pro drivers of Breadbox (Dirk
Lausecker), the same hardware as the ported `SoundBlaster` driver, with the
extensions of `CInclude/dirksnd.h`: a secondary DMA buffer, the mixer,
recording and NewWave play.  dos32 only (`bsd16.geo`, `bsd8st.geo` in
`SYSTEM/SOUND`, DXE3 like the other DOS drivers); one C file per asm file
(`bsstrate`, `bsinit`, `bsregs`, `bsdelay`, `bsint`, `bsvoice`, `bsdac`,
`bsstream`, `bswav`, `bsmixer`, `bsrecord`, `bsnwav`; `bserror.asm` and
`bstimer.asm` are `bsd*.h` and `bsdelay.c`), a header (`bsd16.h`,
`bsd8st.h`) and a `.gp` each.  The instruments are made by `sbigen` from
`bsvoice.asm`.  The BestSound library that calls the extensions is not in
the tree, so the tests call the driver strategy directly.

**On GHAL.**  The port, the interrupt and the DMA are what `SoundBlaster`
uses: `ghal_io_in8/out8` (DSP at the base port, OPL2 at +8, mixer at +4),
the interrupt as a `GHAL_IRQ_HW` handler (GHAL unmasks, runs it inside
`ghal_crit` and sends the EOI; no `BSCreateStack`, no vector hooking), the
DMA driver `dosreal.geo` (`DR_REQUEST_CHANNEL`, `DR_START_DMA_TRANSFER`,
...) loaded at `DR_INIT`.  The secondary buffer (`bufferHandle`/
`bufferSegment`, a `MemAlloc` moved off 64K pages by `BSDMAGrenzen`) is
`ghal_dos_mem_alloc(GHAL_DOS_MEM_DMA)`: conventional memory the 8237 can
reach that does not cross a page; callers of the NewWave extension get it
as `DR_farPtr` (`DR_ax` is its real-mode segment, `DR_cx` its size).  The
board's settings are `BLASTER` (A, I, D, and H for the SB16's 16-bit
channel) and then `[sound] Address/Irq/Dma` of the ini file.  16-bit
samples (BSD16) use the high DMA channel (5), counting words.  `bsd16.h`
names the registers of each BestSound function (`DR_ax` ... `DR_dx`,
`DR_farPtr` for the asm's far pointers) in the file that has it.

**The DAC through the buffer.**  Where `SoundBlaster` programs a block per
interrupt, BestSound copies the stream (`SBDDACReadNotification`) into a
16K buffer, lets the DSP play it in auto-initialized DMA and takes one
interrupt per half (`BSDACISR`: `dacStatus` 1/2 for the half playing, 3
for the end).  The asm's notifier waited for room in the writer's thread
(a tick at a time, 60 at most); that deadlocks with the Port32 sound
library, whose writer notifier runs the reader's notification from inside
itself with interrupts off, and the writer gets no second notification
while it runs.  The port never waits: the notification copies what fits
and leaves the rest on the stream, the interrupt of a half played
(`BSPumpStream`) goes on (and tells the writer of the room), a one-shot
timer (20 ticks) starts the DSP for a partly filled buffer with silence
after it (a sample shorter than the buffer), and after the DSP ran dry
the 8237 is programmed over the buffer again (`BSResetDMA`; it stands at
the half after the last played one).

**Where the port differs from the asm** (each also in the file's header):
a voice that is out of range is just not played (the asm's two exits of
`SBDVoiceOn` were swapped); the mixer's value tables end with a zero
token (the asm counted to a zero it only had after the Pro's table, so the
SB16 reported 18 values, 17 real); an attach allocates its buffer before it
sets the notifier and takes its state back on an error; the buffer
allocation fails if the DMA channel cannot be had; `BSCreateStack`,
`BSDMAGrenzen` and the `BSECTest*` checks are not ported.  BSD16: the asm's
`BSPrepareMode` forces the DSP version to 2.00, which is kept: 8-bit mono of
23000 Hz and more plays at half the rate with every second byte.
BSD8ST: `bsRecDataFlag` after an overrun is not reset by `BSDRecGetData`
(as the asm); the recording buffer is always 16K (as the asm); NewWave's
silencing of a played half honors `bsOptions` bit 0 (BSD16's asm ORs it
with 1, so it always silences).  BSD8ST has the Pro's stereo: output and
recording in the DSP's high speed mode (`DSP_DMA_PCM_AI_HIGH` 90h, `98h`
and `A8h`), the mixer's output register stereo bit (0Eh) and filter bit
(0Ch), which `BSResetMode` and a DSP reset (`SBDInitChipDSP`) undo;
`DSP_FORCE_INTERRUPT` (F2h) follows the reset as in the Pro driver's
asm.  The DAC formats: BSD16 4000 - 45000 Hz for the BestSound 8/16-bit
mono and stereo, BSD8ST 4000 - 23000 Hz for 8-bit mono only.

**Tests** (`Port32/Tests/Driver/test_bsd16.c`, `test_bsd8st.c`, under
`dosrun.sh` with `DOSRUN_SB16=1`, `GEOS_AUDIO=null`: QEMU's `sb16` and
`adlib` with an audio backend of none; `driver.bsd8st` has
`DOSRUN_SB16_VERSION=0x302`, a DSP of a Pro): the driver as the sound
driver (9 voices, one DAC, notes on the FM chip), the sample stream of
`sound.geo` through the buffer (48000 bytes at 22050 Hz: 6 interrupts in
1.9 s, the 8237's channel 1 counted at them, a writer that waits for the
halves), the mixer (SB16: 17 values, DSP 4.05; Pro: 9 values, DSP 3.02;
registers written and read back through the board's ports, sub tokens,
texts, reset), recording and NewWave play (8-bit mono, 16-bit stereo on
channel 5 for BSD16, 8-bit stereo for BSD8ST with the mixer's stereo bit
checked while it plays and after it stops; halves counted by the
driver's own interrupt counter and the 8237; pause and continue).  QEMU's
SB16 has no ADC: the recording is started (the DSP takes its commands, the
buffer is programmed) and `BSDRecGetData` runs into its wait (8 s,
`DR_cx` 1); the test accepts that and only checks the halves when a board
delivers them.  Nothing is audible, no real card is touched.

## 13eq. Black Jack (`Appl/Games/BJack`)

`bjack.asm`, `bjackGame.asm` and `bjackSound.asm` are the three same-named
`.goc` files; the UI is `uic -g` of `bjack.ui` (prolog `bjackUIClasses.goh`,
which includes `bjackInt.goh`: the five classes `BJackProcessClass`,
`BJackGameClass`, `MyDeckClass`, `BJackHighScoreClass` and
`BJackInteractionClass` with their messages, the constants of `sizes.def`
and the game, the packed sum). `bjack32.gp` is the port's `.gp` (the
16-bit `bjack.gp` stays, `bjack32.gp` adds `text` and `ansic`). It uses the
`game` and `cards` libraries as they are.

- **The rules** as the asm has them: the wager is taken from the cash when
  it is set; a win pays 2 times the wager of the hand, a draw returns it,
  black jack pays 2.5 times; a double down doubles the wager and gives one
  card; a split uses `Deck3` (split aces get one card each); the insurance is
  half the wager rounded up; the dealer's rules (hard/soft 17, aces split,
  double down) are the Rules items of the `.ui`. A loan is 100 and a marker;
  cashing out scores the cash and wager less 100 per marker.
- **`MSG_SUM_DECK`** returns the cards in the high byte, the sum in the low
  byte and bit 15 for a soft sum (`SUM_*` in `bjackInt.goh`).
- **Sound**: only the standard tunes (win, lose, bust, draw);
  `BJackGameStandardSound` plays them with `SoundPlayMusic` when the
  Sound setting is on and with `UserStandardSound(SST_CUSTOM_SOUND)` when it
  is the system's. The asm passes a register that is not the tempo in the
  second case; the port uses the same tempo as the first (8).
- **State**: the options are in the ini file (`bjack` category: `whichBack`,
  `playTunes`, `dealerStay`, `split`, `doubleDown`); the game itself has no
  state file (it starts afresh, as the asm).

Kept from the asm (they look like bugs): the sign of the score in
`MSG_CASH_OUT` is tested word by word, the high word first and then the low
word as signed; `MSG_NEW_GAME` shuffles the hand every time (not only when
fewer than 26 cards are left; the check before it is the extra one).

`app.bjack` (`test_bjack`, driver `bjatest`): up (52 cards in the hand, the
texts of cash, bet and the welcome line, `Deal Me!`); the wager triggers;
ten games (a stay, a hit to the bust, a hit and a stay, a double down, a
split of a pair made from the first two cards, the insurance, stays with
the boxes of the game answered yes and no, a second split) whose pay-off is
checked against an oracle of the driver that computes the rules from the cards
on the table (the dealer plays to 17, the sums of the game equal the oracle's);
the loan (the box, the name, 100 more, one marker more); cashing out (the
notification box, the game starts afresh); broke (the box, the loan from it,
the cash out from it); quit. The game's thread is blocked in `UserDoDialog`
while a box is up and answers no messages: the driver reads only flags and
the game's instance data then (`bjtState` step 26) and answers the boxes with
`@send`. The deal is random (the hand is shuffled at every game), so the
insurance, double down and split boxes are answered when the deal brings
them; the double down, the split and the insurance are also sent as the
messages the boxes send (`MSG_DOUBLE_DOWN`, `MSG_SPLIT`, `MSG_INSURANCE`) so
that they are checked in every run. Compared with the 16-bit original at its
start (`gameref-cmp.sh bjack`).

## 13er. Poker (`Appl/Games/GWPoker`)

`gwpoker.asm`, `pokerGame.asm`, `payoffDisplay.asm` and `pokerSound.asm` are
the four same-named `.goc` files; the UI is `uic -g` of `gwpoker.ui`
(unchanged; prolog `gwpokerUIClasses.goh`, which includes `gwpokerInt.goh`:
the classes, the constants of `sizes.def`, `PayoffSchema` and `HandAnalysis`).
`gwpoker32.gp` is the port's `.gp`; the 16-bit `gwpoker.gp` stays. The
instance data of `PokerGameClass`, `PayoffDisplayClass` and `InstDisplayClass`
are in the order of the `.ui` (uic -g writes them by position). The
`PayoffSchema` data chunks of the `.ui` are `GOC_PayoffSchema(...)`
initializers.

- **Rating**: `MSG_ANALYZE_HAND` (clean, count the five cards, check the
  distribution, determine the hand) returns the `PokerHand` like the asm leaves
  it in `bp`. The asm's rules as they are: `DetermineHand` never returns the
  royal flush (a royal flush is a straight flush, 11), a wild card (a joker, or
  a two with deuces wild) takes no suit, a straight needs the variety and the
  wild cards to be 5 and a span of 4 with the aces high or low, "jacks or
  better" is the rank of the most of a kind (the highest card with a wild card)
  against `minimumPair` (`CR_WILD` in the wild games: no high pair there).
- **Payoffs**: the schema is a chunk of the game's block; `MSG_CALCULATE_WINNINGS`
  is the wager times the odds less the wager, or minus the wager; the payoff
  display of the hand flashes (a timer of 40 ticks, `PokerStartAnotherFlashTimer`)
  and plays its tune; a player without cash gets no flash for a lost hand. The
  last flash state of a display that stops is white (`MSG_STOP_FLASHING` turns it
  red and flashes once more, which toggles).
- **Wager and cash**: as the asm (cash is the money without the wager;
  `MSG_CHECK_FUNDS` subtracts the wager once more, as the asm does).
- **Sound**: the eleven tunes (`STANDARD_SOUND`) as music buffers;
  `PS_WON_MONEY_ON_CASH_OUT` and `PS_LOST_MONEY_ON_CASH_OUT` are 0 and 1, the
  numbers of the five of a kind and the straight flush tunes, as in the asm. The
  borrow plays tune 0 (the asm's `dx` is not set there).
- **Game state**: the asm's `if 0` blocks (save and restore of the game) are not
  ported; `MSG_SHOW_WINNINGS`, `MSG_SOLITAIRE_SET_FADE_STATUS` and a few others
  are declared and have no handler, as in the asm.

Deviations from the asm: `MSG_GET_NEXT_NON_WILD_CARD` takes the next places in
turn after 100 failed exchanges. The game's random numbers are a
multiplicative generator (`MSG_GAME_RANDOM`); with an unlucky seed it visits a
few places only, which can all hold jokers, and the asm's loop would not end.
A real run hung there.

`app.gwpoker` (`test_gwpoker`, driver `gwptest`): the driver keeps a model of
poker of its own, which tries every card for every wild card and rates the five
cards as in any book. Steps: up (54 cards, 95 and the first wager of 5, the
lines of text); the table (the hand, decks, lines and chart where the VGA layout
puts them); the wager and the cash against the model (steps, the minimum of 1,
the money, the maximum of 5000, free money); the rating in the three games (no
wild cards, jokers wild, deuces wild): hands of every kind (a literal table the
model agrees with) and 400 random hands each, game against model; the payoffs
(wager times odds less one, or the loss, and the display that flashes, in each
game); the chart (pair and five of a kind shown or hidden, the texts); the
flashing (white and red seen, a second display takes over, stop); seven rounds
(deal; five cards face up with a deck each; cards stacked by the driver; some
drawn; bets settled against the model: cash, wager, the line under the cards,
the flasher; jokers only in the jokers wild game); the loan (going broke, the
box, the name, 100 more, a marker); cashing out with a loss (the box, the
hall of shame with the loan's name) and at even money; quit. Checked on amd64,
arm64 and djgpp. There is no 16-bit build of Poker to compare with (the asm is
the reference: read line by line, the model of the test independent).

## 13es. Uki (`Appl/Games/Uki`, Othello)

`uki.asm`, `ukiCommon.asm`, `ukiMouse.asm` and `ukiKbd.asm` are the four
same-named `.goc` files; the UI is `uic -g` of `uki.ui` (prolog
`ukiUIClasses.goh`, which includes `ukiInt.goh`: the three classes
`UkiProcessClass`, `UkiPrimaryClass`, `UkiContentClass`, the constants of
`uki.def`, the structs and the variables). `uki32.gp` is the port's
`.gp`; the 16-bit `uki.gp` stays. The values of the `.ui`'s quoted
identifiers (`"UPM_PLAY_WHITE"` and so on) are macros in `ukiInt.goh` with the
etype values of the asm (`UkiPlayMode` is `word, 0, 2`: 0, 2, 4, 6, 8).

- **Board**: a byte array `[x * cells + y]` (cell flags `GDN_PLAYER1` 0x80,
  `GDN_PLAYER2` 0x40, `GDN_OBSTACLE` 0x20) in dgroup, not a locked block;
  the function pointers of the asm are direct calls; the asm's `di` gstate is
  the global `ukiGS`.
- **Computer**: the asm's evaluation as it is, with its oddities (the
  `generalValue2` that is not reset between games, the diagonal directions of
  the edge capture, the high-edge fall-through, a value that is a signed
  byte, equal values replaced with a chance of 1 in 8 by `UkiFastRandom`).
- **Sound**: the three buffers go through `UserStandardSound(SST_CUSTOM_BUFFER)`
  as Mine's.
- **State**: `MSG_GEN_PROCESS_CLOSE_APPLICATION` returns a state block (the
  players as the numbers 0/1/2, the board behind it),
  `MSG_GEN_PROCESS_OPEN_APPLICATION` restores it.
- **Pointers**: `Player1Ptr`/`Player2Ptr` are `PointerDef16` chunks of
  `CursorResource`, set with `MSG_GEN_VIEW_SET_PTR_IMAGE`.

Deviations from the asm, all for a safe C: the mouse and the Enter key check
that the cell is on the board (the pixel at the end of the board gave a cell
one too many) and that the cell size is not 0; `GrDestroyState` is called on
every path of the hint; `uki.ui` has `HINT_DEFAULT_TARGET` and
`HINT_DEFAULT_FOCUS` on the `VisContent` `MyContent` inside
`#ifndef UKI_PORT32` (in -g mode they are not valid vardata of a VisContent;
the 16-bit output is the same); the first `MSG_META_CONTENT_VIEW_WIN_OPENED`
draws the board itself, as the window can be exposed before the game is set
up there. `GrGetWinBounds` is TRUE when the bounds fit in words (the asm's
carry clear).

`app.uki` (`test_uki`, driver `ukitest`): the driver reads the game's
variables from the exports of `uki32.gp` (the two classes first, then
`ukiBoard`, `ukiCells`, ...) and keeps a model of Othello of its own (flips,
passes, the computer's evaluation). Steps: up (8x8, the four pieces, Play First,
the geometry and the score fields); 40 moves of two players by the mouse
against the model (a click on a piece, on a cell that turns nothing and beside
the board change nothing; the board, the counts, the score fields and
`generalValue2` equal the model's after each move); the keyboard cursor (Tab
cell by cell and row by row, the arrows with their wrap around, Escape, Enter
makes the move); the hint (12 hints, each of the model's best value); the
computer's replies (14, each a move of the best value, board equal to the
model's); obstacles on the board sizes 6 to 18 (mirror images in all four
quarters, a multiple of four, as many as `ukiObstacles` says, a move for the
first player), a few moves with them; a player without a piece (the game is
over, the dialog is answered); a pass (a dialog) and the end with neither able
to move; a click after the end; two computers to the end; quit. Dialogs that
block the game's thread are answered by the driver (`AnswerDialog`).
Checked on amd64, arm64 and djgpp. There is no 16-bit build of Uki to compare
with (the asm is the reference: the behavior was read from it line by line and
the model of the test is independent).

## 13et. ResEdit (`Appl/Tools/Localize`), stage by stage

ResEdit (`resedit.app`, the localization tool of the 16-bit build) works on a
*translation file*, a VM file whose map block is a NameArray
(`TransMapHeader` + `ResourceMapElement`; per resource a NameArray of
`ResourceArrayElement`s; original, translated and instruction texts are DB
items), made from a 16-bit geode and a `.vm` localization file written by the
`loc` tool. The pipeline is `.rsc` (NC build) -> `loc` -> `.vm` -> ResEdit.

**Layout and decisions.** One `.goc` per asm file, the UI by `uic -g` from the
unchanged `UI/*.ui`. The translation file keeps its 16-bit layout on every
host (`localizeInt.goh`: the records as `#define`s with the asm's bit
positions, the structs `GEOS_PACKED`, the `ErrorValue` enum in steps of 2).
Instance data of the classes follow the `.ui` component order; the two words
the asm kept besides (`REDI_oldMapGroup`/`Item`) are the dword vardata
`TEMP_RESEDIT_DOCUMENT_OLD_MAP`. Routines the asm called with registers are
C functions (`localizeInt.goh` lists them); a message that answered with the
carry and an `ErrorValue` in `ax` returns `RESEDIT_FAILED(ev)` (bit 15 set) or
0. A routine that gave `ds:di` = the element gives a pointer into the DB item
locked with `DBLockGetRef...`, which the caller unlocks with `DBUnlock`.
`@extern method` is how a class declared in `documentManager.goc` gets
methods from the other Document files (the goc rule: `@method` only in the
file of the `@classdecl`).

**Tools/uic** (shared host tool, 16-bit goc output unchanged): `compMaps` has
`VisBitmap` (28 C variables for 31 components; the three line/area colors are
one variable), and a data line `NAME = value` is an equate that makes no
bytes. `OMIT_VARDATA ResEditBatchDirSelector:HINT_ITEM_GROUP_SCROLLABLE`
drops a hint the .ui puts on a GenFileSelector.

**Done** (`geode_resedit` builds, `resedit.geo`): the UI and all 12 classes
(stage 1); `Main/mainProcess` (process and application classes, init file
paths of the file selectors, batch mode flags, the error dialog; the source
and destination directories must contain `SYSTEM/GEOS.GEO`, as the asm
checks), `Main/mainList`, `Document/documentUtilities` (file/display of the
document, filtered resource and chunk enumeration, target change, chunk
bounds, shortcut text), `Document/documentInitfile` (the `[resedit]` keys, the
relative source path, the prompt for the source geode, the reset of the
source path), `Document/documentPath` (full source and destination path, the
DISTAPPL fallback of WORLD paths, the creation of the destination directories).

**The 16-bit data (stage 2).** The kernel exports `LMemFromDOS16`, `LMemToDOS16` and `LMemDOS16Size` (`geos.gp`): a resource of a 16-bit geode, read from the file as bytes, becomes a block of the port whose chunk handles are `LMEM_DOS16_DELTA` (4) higher than in the file. `Document/documentDB.goc` reads the geode as data (`Geode16ReadHeader`: the `ExecutableFileHeader`, the resource tables at 88 + 14 per import + 4 per export; checked on `banner.geo`), keeps the handle table of at most 10 loaded resources (`LoadResource`, `MyMemLock`, `MyMemFree`), creates the translation file's ResourceMap and ResourceArrays (`AllocMapItem`, `AllocResourceGroups`, `InitResArrays`; `RAD_handle` holds the handle of the file, so the translation file stays 16-bit) and copies the localization file in (`CopyLocToTrans`). The `.vm` file of `loc` is read by the kernel's load-time DOS16 conversion as any 16-bit VM file.

**Document/documentOpenClose** (stage 3): the creation of a translation file (`MSG_GEN_DOCUMENT_INITIALIZE_DOCUMENT_FILE`: prompt, `READ_SOURCE_GEODE` with `OPEN_SOURCE_GEODE`, the geode header, the tables, `AllocResourceGroups`, `InitResArrays`, then `ParseResources`, the localization file), the opening of earlier documents, the document UI (create, attach, detach, destroy) and the document control in batch mode. `MSG_RESEDIT_DOCUMENT_LOCK_MAP` returns the locked `TransMapHeader` (`DBUnlock` it). The frame of the asm's `ss:bp` is a `TranslationFileFrame` pointer in `cx:dx`; the editable-resource count of `READ_SOURCE_GEODE` is `TFF_editableResources`. `MSG_RESEDIT_DOCUMENT_DELAY_MESSAGE` knows `CHANGE_RESOURCE` and `CHANGE_CHUNK` only (a goc message is a typed call).

**Document/documentResource, documentParse** (stage 4): `ParseResources` in three passes (objects, unknown chunks, deletion of what is not editable) on the 16-bit chunks of the converted blocks. A chunk is named by its handle of the file (`RAD_handle`); `ParseChunkData` adds `SHELL_LMEM_DOS16_DELTA`. The class pointer of an object is still a relocation (`ORS_LIBRARY` + index of the import table, the entry number of the UI library in the next word): `CheckIfUIObject` finds the class with `ProcGetLibraryEntry(ui, entry)` and `ObjIsClassADescendant`, a class exported by the geode itself (`ORS_OWNING_GEODE_ENTRY_POINT`) by following the relocations of the file (`Geode16FindRelocation`). The byte offsets of the 16-bit structures (VisMoniker, VisMonikerListEntry, Bitmap and CBitmap, the GenInstance fields, the GCN list headers) are named in the two files; a graphics string is walked by `GrGetGStringElement` on a copy of the chunk with a zero pad. `AddChunkItems` named the chunks LMBH_DELTA too high (fixed: the first handle of the block is `LMBH_offset`). The parse is built but not yet run (no test before the document UI is complete).

**Document/documentKeyboard, documentList (first half)** (stage 5): the keyboard moves, the resource and chunk lists (`GET_RESOURCE_NAME`, `GET_CHUNK_NAME`, `CHANGE_RESOURCE`, `CHANGE_CHUNK`, `SetCurrentResourceInfo`, `CreatePosArray`), `FinishEdit`, `FinishEditText`, `CLEAR_SELECTION`, `MAKE_CHUNK_VISIBLE`, and `SendToContentObjects` (which `documentUtilities` had missed; only for messages without data). The asm's `even` before `RMD_name` and `RAD_name` pads the structures: `RMD_pad` and `RAD_pad` make `sizeof` as the asm's `size`.

**Document/documentClipboard, documentMisc, documentMnemonic, Main/mainBatch, Document/documentBuild** (stage 7): copy/paste of chunks and text, the menu state, the name and notes fields, the mnemonic and shortcut handling, the batch job (`BatchProcessStruct` goes by `MemHandle` in `MSG_RESEDIT_PROCESS_BATCH_FILE`; the batch log is a file in the destination), and the build of the new geode (`CREATE_EXECUTABLE`: `byte type = cl, byte update = ch, word nameAndDest = dx` = `nameType | destType << 8`, because a message passes three registers at most). Differences from the asm, all of them on purpose: the original resource is read again for every build (not the DHS cache); a resource that is not in the ResourceMap, or has no editable chunk, is copied raw (an LMem-flagged one gets its resource number in the handle word and `LMBH_blockSize` in the table); relocations are fixed on the raw DOS16 images; `DeleteNewGeode` deletes by DOS name; header, import and export tables come raw from the source file (`[0, DHS_tableBase)`); `LocInitEndOfChunk` is skipped (the conversion zero-pads); errors of copying the data are reported (the carry of the asm was not reliable). The new file is opened read-write (the extended attributes of a host file are in its header). `FEA_NAME` cannot be set on a host file (`hostfs`: the long name is the name of the host file), so the long name of a built geode is the one of its host file, whichever `CEN_*` is asked for; a translated name would be a rename, not done yet.

**Test `app.resedit.build`** (driver `restest`, `Tests/Appl/test_resedit.c`): the real 16-bit `banner.geo` and its `banner.vm` (`loc` from the `.rsc` files; `Tests/Appl/Data/banner16.*`) are the source; the New dialog, the source directory and the geode are chosen as a user does, the translation file has 9 resources. The geode built from it has the size of the original; it is not byte-identical, and cannot be: ResEdit sets the sizes of the blocks (to whole paragraphs, in the resource table, in the block header and, for objects, in `ObjLMemBlockHeader`), the padding between chunks is zero where the linker leaves `0xcc`, and the long name is the one of the host file (above). The test checks that nothing else differs (at most 4 bytes of sizes per resource). A string changed in the translation file is in the built geode once. `VTI_text` = 17 and `GTXI_text` = 14 are exercised by the parse of the object chunks of this file.

**Document/documentCount, documentSearch, documentImpExp** (stage 8): the Word Count dialog (`COUNT_UNIQUE_WORDS`; the words are stored without a null and compared only as far as the shorter of the new word and the stored one, so a word that is the beginning of another counts with it, as in the asm; the unused `COUNT_ALL_WORDS`/print/sort parts under `if 0` are not ported); `MSG_SEARCH` both ways with wrap-around, `REPLACE_CURRENT`, `REPLACE_ALL_OCCURRENCES` (the spell-check part under `if 0` is not ported; the mnemonic style of the replaced text is `TS_UNDERLINE`, where the asm passes an unset register); the ASCII translation file (ATF). **Export** writes the header (source, path, version, DOS name) and for each resource of the map (`REDI_mapResources`, not the geode's `REDI_totalResources`) its text and object chunks: name, original, localize hints, translation, mnemonic (`null`, `esc` or the character) and shortcut (`P A C S` letters, comma, character); texts are `{...}` with doubled braces and go through the DOS code page; strings with unmappable characters are listed in the UnmappedChars dialog. **Import** reads the whole ATF into memory (the asm reads it in pieces) and scans it with the asm's state machine: a keyword is only found outside a `{...}` text, `[endresrc]` ends the chunk search, a missing keyword is reported with the chunk's or resource's name, the version of the ATF is checked against the geode (the asm's comparison, which also warns when the geode has the lower major but the higher minor number, is kept), the translated text is unformatted (doubled braces undoubled), the mnemonic is made an offset into the text (or `NOT_IN_MKR_TEXT`, `CANCEL`, `NO_MNEMONIC`), the shortcut of an object becomes its translation text, resources and chunks that are not in the translation file go to the Import Results dialog. `InitializeDocumentFile` takes the geode from the import dialog while the import flag of `ResEditDocumentControl` is set, then sends `ASCII_IMPORT` to the new document and clears the flag. Deviation: if the import fails, the flag is cleared at once (the asm leaves it set, so the next File > New would import). The new document is made with `@send` (not `@call`): the document control runs in the UI thread, the group in the application thread, which asks the control for the flag. Test `app.resedit.build`: the word count against the translation file's texts, the search against an oracle of all occurrences (forwards, backwards), replace all, the ATF of `banner.geo` (28 chunks), and an edited ATF imported into a new document (braces, three mnemonic kinds, an unknown chunk and resource). The ATF offers no unmapped-characters check in the test. Fixed with them: `DocumentTransferTarget`, `DocumentSetCurTarget` and the chunk list addressed `OrigText` in the display block instead of the content block (`REDI_editText`'s).

**Still to port** (a message the document gets from the menu without a method is not an error until it is sent): Document/{Update (`UPDATE_TRANSLATION`, `COMMIT_UPDATE`, the merge), Print, Patch (and `CREATE_PATCH_FILE`, `CREATE_NULL_PATCH_FILE` of documentBuild.asm)}, Main/mainBatch parts that call them. ResEdit works on 16-bit geodes and `.vm` files only; the ELF/DXE3 geodes of the port are not translated by it.

**Text/textDraw, textManager, Document/documentList (second half), documentDraw** (stage 6): the text object (`ResEditTextClass`) and the glyph (`ResEditGlyphClass`) are in `Text/textDraw.goc`, their classes in `textManager.goc`. `SetDataParams` and `VisDrawParams` (localizeInt.goh) are native structs passed by a pointer (the asm's `ss:bp`; `MSG_RESEDIT_TEXT_SAVE_TEXT` takes the pointer in `dx:bp`, since `ss:bp` cannot be combined with another register). `MSG_RESEDIT_TEXT_SAVE_TEXT` returns a dword: the item in the high word, the mnemonic type in the high and the mnemonic character in the low byte of the low word (`RESEDIT_SAVE_*`). `MSG_RESEDIT_TEXT_GET_CHARACTER` returns the character in the low byte (0xff out of range), `FIND_CHARACTER` 0xffff if not found. The VisMoniker offsets of the 16-bit chunks (`MONIKER_TEXT_OFFSET` 4, `MONIKER_GSTRING_OFFSET` 5, `VM_DATA_OFFSET` 3) are in localizeInt.goh. The text objects are initialized in `documentList.goc` (`InitializeEdit`, `InitializeEditText`, `InitializeOrigText`, `InitializeTextCommon`, `InitializeMnemonicList`, `InitializeKbdShortcut`, `FinishEditGraphics`, `EditGraphicsCommon`) with a gstate from `MSG_VIS_VUP_CREATE_GSTATE` of the document or of the SourceView's content. `documentDraw.goc` has the exposed chunks' drawing (`MSG_RESEDIT_DOCUMENT_DRAW`, the callback of `ChunkArrayEnum`), the highlight (`DocumentChangeHighlight(doc, highlight, unhighlight)`: the asm took the two elements in cx and dx, and `DocumentChangeChunk` now passes the old chunk too), `RecalcChunkPositions` (returns the height of all chunks), `GetChunkHeight`, `MSG_RESEDIT_DOCUMENT_HEIGHT_NOTIFY`, `SAVE_CHUNK` and the three batch-mode overrides. `MSG_META_MUP_ALTER_FTVMC_EXCL` takes the optr as one argument (the first stage passed handle and chunk). Not in the asm port: the EC check of the class of a text object and the EC clamp of the glyph height. `GetMnemonicPosition` and `GetMnemonicCount` are in `documentMnemonic.goc`.

**Document/documentTransView, documentSourceView** (stage 6): the document (the TransView's content) and `ResEditContentClass` (the SourceView's) in one `.goc` per asm file. The mouse messages take `MouseReturnParams *retVal` (the asm's `ax`), and the content forwards `MSG_META_END_SELECT` / `MSG_META_PTR` to the document with a send: the pointer then goes to a static dummy (a stack pointer would be dangling when the document handles it later). `MSG_RESEDIT_DOCUMENT_START_SELECT`/`END_SELECT`/`PTR` and `VIEW_SIZE_CHANGED` have their registers as parameters (x, y, state; width, height = the document height). `SendToTarget` calls the superclass handler (`CObjCallSuperP`) of `ResEditDocumentClass` for the translation, of `ResEditContentClass` on `OrigContent` for the original. `FindChunkInView` keeps the asm's logic for a height outside of a chunk, including the recursion on the view bounds.
