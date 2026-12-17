# Document format library (geos16 / geos32+): design draft

Status: draft, nothing built. Decided with the user on 2026-12-17.

## Goal

Port32 keeps its own document format (geos32+, 32-bit handles, see ABI.md).
Documents written by the 16-bit GEOS (geos16, "DOS format") must stay usable
in both directions. One shared GEOS library offers this to every application
(Write, Paint, Calc, ...), the way MS Office handles doc / docx.

## Behaviour

**Save / Save As** (central, in the Document Control):
- The file-type dropdown offers "GEOS ... (DOS format)" (geos16) and
  "GEOS ... (new format)" (geos32+). The labels name the application's
  document kind.
- Choosing geos16 writes the 16-bit layout (the DOS16 LMem chunk-handle
  shift and packed structs that ABI.md already describes for loading).

**Open:**
- The library detects the format of the opened file (geos16 or geos32+).
- For a geos16 file the user is asked once: "Convert this file to the new
  format?"
  - Yes: the document is converted and from then on saved as geos32+.
  - No: the document is edited in a temporary geos32+ file and written back
    as geos16 on every save. The original name and format stay unchanged.
- geos32+ files open directly.

## Library

- One shared library (working name `docfmt`) with:
  - format detection (file header, VM header variant),
  - the generic conversion layer: VM file header, VM block/handle tables,
    LMem blocks (the chunk-handle shift), huge arrays, DB items,
  - a registration interface for per-document-type converters,
  - the temp-file handling and the "write back as geos16" step.
- Per-document-type converters stay in the application (or its library),
  because only it knows its block layout: object trees, text runs and
  styles, graphics, spreadsheet cells. Applications register them with the
  library; the Document Control calls them.
- The existing load-time conversion (documents already readable from DOS16)
  is the base for the geos16 reader. The writer is the new part.

## Decisions (user, 2026-12-17)

1. All applications get a write-side converter, in the order below.
2. New documents (for example a new GeoWrite document) can also be saved in
   the old format. Applications written new in the future must be able to
   write the old format too, so they stay portable to the DOS GEOS; the
   library is therefore part of the application template.
3. No recovery. A crash while a geos16 document is open in its temp file may
   leave the file defective; nothing is restored.

4. The user always decides. Choosing the old format in Save / Save As
   overwrites the file with the old format (an existing new-format file is
   replaced); answering "convert" on open converts it to the new format.
5. The default in the Save dialog is always the new format. The old format
   is only written when the user selects it explicitly.

## Order of the converters

1. Generic layer (VM header, VM block tables, LMem, huge array, DB items)
   with the geos16 reader/writer and its round-trip test on synthetic files.
2. Write/Text base (styles, text runs, paragraph attributes): GeoWrite,
   TEdit, Notepad, Banner.
3. Paint and Scrapbook (bitmaps, clipboard items).
4. Draw and GrObj-based apps (object trees, GrObj bodies).
5. Calc and the spreadsheet library, Chart.
6. GeoDex, Calendar and the other database and small apps.
7. Games saving files (Solitaire, Hearts, Sokoban and so on).

The order follows shared structures: each step reuses the previous one.

## Open questions

1. Each converter needs a round trip test geos16 -> geos32+ -> geos16 that
   must be byte-identical where the original had no 32+-only data.
2. How to treat data that exists only in geos32+ (new features) when saving
   as geos16: drop, warn, or refuse.
3. Where the temp file lives (no recovery after a crash, see Decisions).
4. File header: a flag in the 256-byte GEOS header to tell the formats
   apart (see the geos-file-header decision); the DOS16 header must stay
   unchanged for geos16 files.
5. Whether the Document Control prompt can be turned off (a setting per
   application or global).

## Tests

- Round trip per document type: geos16 sample (the geos12 test documents
  are used locally only, never committed) -> open without converting ->
  save -> byte compare.
- Open with conversion, save as geos32+, reopen.
- Save As switch between both formats.
- Dialogs answered in the test driver, waiting for settled state.

## Which format a plain Save writes

- A file keeps the format it has: opened as old and not converted, a plain
  Save writes the old format again.
- A new document starts in the new format. If the user later selects the old
  format when saving, the file becomes an old-format file from then on, and
  plain Saves keep writing the old format.
- Only an explicit choice (Save As / the format dropdown, or "convert" on
  open) changes the format of a file.

## Still to confirm

- Data that exists only in the new format, when the user explicitly picks
  the old format: dropped silently, warned, or refused. (Not answered yet;
  a warning is the suggested default.)

## Library structure (user proposal 2026-12-17)

- One main library (working name `docfmt`) used by all programs: format
  detection, the generic layer, temp-file handling, the registry, and the
  Save/Open dialog parts.
- One sub-library per application format (for example one for GeoWrite,
  one for GeoPaint), each registering its converter with the main library
  when it is loaded.
- Applications without a sub-library have no old-format equivalent: their
  files stay new-format only and their Save dialog does not offer the old
  format. Only applications with a registered sub-library offer it.
- Suggested pattern: the Impex translation libraries (a directory of
  libraries that announce their formats to the main library); the sub-library
  announces itself in its library entry (attach) and is found by scanning a
  directory or an ini list.
- DOS naming: file names are 8.3 and permanent names 8 characters, so the
  names must be short (for example `docfmt`, `dfwrite`, `dfpaint`).
