/*
 * test_csv.c -- the CSV translation library (Library/Trans/Database/CSV,
 * csv.lib, with DBCommon) on the spreadsheet meta library and impex, through
 * the routines impex calls (TR_GET_FORMAT, TR_IMPORT, TR_EXPORT):
 *   - the format of a file: text of printable characters (tab, line feed
 *     and CR allowed, a ^Z at the very end), not a file with a control
 *     character, not an empty one;
 *   - a comma separated file imported into a spreadsheet transfer item: the
 *     cells (text; what reads as a number, with a dollar sign, a sign,
 *     thousands separators, an exponent, spaces, is a constant: the value
 *     checked against the 80-bit float written out by hand), quoted fields
 *     with commas, doubled quotes, no cell for an empty field, the field
 *     infos (names "Field n", the largest size), the size of the scrap;
 *   - the import with a map list block (the fields in another order, one
 *     left out);
 *   - the export of a transfer item (made with ssmeta): the bytes of the
 *     file against the file written out by hand (quotes, commas, the
 *     apostrophe prefix, empty fields, empty rows), with and without a map;
 *   - the round trip: a file imported and exported is the file again;
 *   - what is refused: a file with a null, a field that is too long, an
 *     export of a bitmap or of nothing; the library goes on afterwards.
 */
#define XLAT		csv
#define XLAT_EXTRA_LIB	ssmeta
#define XLAT_TOP	"CSVXTOP"
#define XLAT_VM		"CSVX.VM"
#include "test_xlatbitmap.h"
#include <lmem.h>
#include <chunkarr.h>
#include <math.h>

typedef WordFlags ClipboardItemFlags;	/* (Objects/clipbrd.goh) */
#include <ssmeta.h>

#define MK(n, d, s) MakeFile(n, (const byte *) (d), s)

/* ssmeta.geo's entries (ssmeta32.gp) and math.geo's FloatInit */
enum {
    E_INITFORSTORAGE, E_INITFORRETRIEVAL, E_SETSCRAPSIZE = 6, E_ADDENTRY = 8,
    E_GETNEXTENTRY = 14, E_GETENTRYBYCOORD = 16, E_GETNTHENTRY,
    E_UNLOCK, E_GETFIRSTENTRY = 13, E_RESETENTRYPOINTER = 12
};
#define M_FLOATINIT	0

static void (*xInitForStorage)(SSMetaStruc *, VMFileHandle, optr);
static void (*xInitForRetrieval)(SSMetaStruc *, VMFileHandle, VMBlockHandle);
static void (*xSetScrapSize)(SSMetaStruc *, word, word);
static void (*xAddEntry)(SSMetaStruc *, SSMetaAddEntryFlags, word,
			 const void *);
static SSMetaEntry *(*xGetFirstEntry)(SSMetaStruc *);
static SSMetaEntry *(*xGetNextEntry)(SSMetaStruc *);
static SSMetaEntry *(*xGetEntryByCoord)(SSMetaStruc *);
static void (*xUnlock)(SSMetaStruc *);
static void (*xFloatInit)(word, FloatStackType);

static GeodeHandle ssmetaLib, mathLib;

static void *Entry(GeodeHandle g, word n)
{
    void *p = ProcGetLibraryEntry(g, n);

    CHECK(p != NULL);
    return p;
}

/* a transfer item cell as the spreadsheet makes it (ssheet.def: CellCommon
 * of 12 bytes, CT_TEXT 0, CT_CONSTANT 2) */
static word TextCell(byte *c, const char *s)
{
    memset(c, 0, 12);
    strcpy((char *) c + 12, s);
    return (word) (12 + strlen(s) + 1);
}

/* the 80-bit float: mantissa (8 bytes), sign and exponent */
static void Float80(byte *p, unsigned long long mant, word se)
{
    int i;

    for (i = 0; i < 8; i++)
	p[i] = (byte) (mant >> (8 * i));
    p[8] = (byte) se;
    p[9] = (byte) (se >> 8);
}

static word ConstCell(byte *c, unsigned long long mant, word se)
{
    memset(c, 0, 12);
    c[4] = 2;				/* CT_CONSTANT */
    Float80(c + 12, mant, se);
    return 22;
}

static void AddCell(SSMetaStruc *s, word row, word col, const byte *c,
		    word size)
{
    s->SSMDAS_dataArraySpecifier = DAS_CELL;
    s->SSMDAS_row = row;
    s->SSMDAS_col = col;
    xAddEntry(s, SSMETA_ADD_TO_END, size, c);
}

/* the import */
static TransError Import(FileHandle f, word fmt, MemHandle map,
			 VMChain *chain, ClipboardItemFormat *cif)
{
    TransImportRoutine *r = (TransImportRoutine *)
	ProcGetLibraryEntry(xlat, TR_IMPORT);
    ImportFrame frame;
    TransImportResult res;
    TransError e;

    memset(&frame, 0, sizeof(frame));
    memset(&res, 0, sizeof(res));
    frame.IF_sourceFile = f;
    frame.IF_transferVMFile = vm;
    frame.IF_formatNumber = fmt;
    frame.IF_importOptions = map;
    e = r(&frame, &res);
    *chain = res.TIR_transferVMChain;
    *cif = res.TIR_clipboardFormat;
    if (e == TE_NO_ERROR)
	CHECK(res.TIR_manufacturerID == MANUFACTURER_ID_GEOWORKS);
    return e;
}

static TransError Export(FileHandle f, word fmt, MemHandle map, VMChain chain,
			 ClipboardItemFormat cif)
{
    TransExportRoutine *r = (TransExportRoutine *)
	ProcGetLibraryEntry(xlat, TR_EXPORT);
    ExportFrame frame;
    MemHandle msg = 0;

    memset(&frame, 0, sizeof(frame));
    frame.EF_outputFile = f;
    frame.EF_transferVMFile = vm;
    frame.EF_transferVMChain = chain;
    frame.EF_clipboardFormat = cif;
    frame.EF_manufacturerID = MANUFACTURER_ID_GEOWORKS;
    frame.EF_formatNumber = fmt;
    frame.EF_exportOptions = map;
    return r(&frame, &msg);
}

static void Format(const char *name, const void *data, word size, int is)
{
    word n = 99;
    FileHandle f = MK(name, data, size);

    CHECK(FormatOf(f, &n) == TE_NO_ERROR);
    CHECK(is ? n == 0 : n == (word) NO_IDEA_FORMAT);
    FileClose(f, FALSE);
}

/* a map list block (MapListBlockHeader: the LMem header, the number of
 * destination fields, the chunk of the array of ChunkMapList): n pairs of
 * source and destination field */
typedef struct {
    word	source;
    word	dest;
} MapPair;

static MemHandle MakeMap(word numDest, const MapPair *pairs, int n)
{
    MemHandle mh = MemAllocLMem(LMEM_TYPE_GENERAL, sizeof(LMemBlockHeader) + 4);
    byte *h;
    ChunkHandle arr;
    int i;

    MemLock(mh);
    arr = ChunkArrayCreate(mh, 4, 0, 0);
    for (i = 0; i < n; i++) {
	word *el = ChunkArrayAppend(ConstructOptr(mh, arr), 0);

	el[0] = pairs[i].source;
	el[1] = pairs[i].dest;
    }
    h = MemDeref(mh);
    ((word *) (h + sizeof(LMemBlockHeader)))[0] = numDest;
    ((word *) (h + sizeof(LMemBlockHeader)))[1] = arr;
    MemUnlock(mh);
    return mh;
}

/* the cell at (row, col) of a transfer item: its entry data, NULL if there
 * is none */
static SSMetaStruc rs;

static const byte *CellAt(word row, word col)
{
    SSMetaEntry *e;

    rs.SSMDAS_dataArraySpecifier = DAS_CELL;
    rs.SSMDAS_row = row;
    rs.SSMDAS_col = col;
    e = xGetEntryByCoord(&rs);
    return e ? (const byte *) (e + 1) : NULL;
}

static void Text(word row, word col, const char *want)
{
    const byte *c = CellAt(row, col);

    if (!c || c[4] != 0 || strcmp((const char *) c + 12, want)) {
	printf("cell (%u,%u): wanted text \"%s\", got %s\n", row, col, want,
	       !c ? "none" : c[4] != 0 ? "a number" : (const char *) c + 12);
	fails++;
    }
    if (c)
	xUnlock(&rs);
}

static void Num(word row, word col, unsigned long long mant, word se)
{
    byte want[10];
    const byte *c = CellAt(row, col);

    Float80(want, mant, se);
    if (!c || c[4] != 2 || memcmp(c + 12, want, 10)) {
	printf("cell (%u,%u): wanted a number\n", row, col);
	fails++;
    }
    if (c)
	xUnlock(&rs);
}

static void None(word row, word col)
{
    const byte *c = CellAt(row, col);

    if (c) {
	printf("cell (%u,%u): wanted none\n", row, col);
	fails++;
	xUnlock(&rs);
    }
}

/* the field name and size of the column (a DAS_FIELD entry: FieldInfoBlock,
 * the name at 1, the size at 43) */
static void Field(word col, const char *name, word size)
{
    SSMetaEntry *e;

    rs.SSMDAS_dataArraySpecifier = DAS_FIELD;
    rs.SSMDAS_row = 0;
    rs.SSMDAS_col = col;
    e = xGetEntryByCoord(&rs);
    if (!e) {
	printf("field %u: none\n", col);
	fails++;
	return;
    }
    {
	const byte *b = (const byte *) (e + 1);

	if (strcmp((const char *) b + 1, name) || Rd16(b + 43) != size) {
	    printf("field %u: \"%s\" size %u, wanted \"%s\" %u\n", col,
		   (const char *) b + 1, Rd16(b + 43), name, size);
	    fails++;
	}
    }
    xUnlock(&rs);
}

static int CountEntries(DataArraySpecifier das)
{
    SSMetaEntry *e;
    int n = 0;

    rs.SSMDAS_dataArraySpecifier = das;
    for (e = xGetFirstEntry(&rs); e; e = xGetNextEntry(&rs))
	n++;
    xUnlock(&rs);
    return n;
}

static void Open(VMChain chain)
{
    xInitForRetrieval(&rs, vm, VMCHAIN_GET_VM_BLOCK(chain));
}

/* the text of an export: the whole file */
static char out[4000];

static word ExportedText(FileHandle o)
{
    word got;

    FilePos(o, 0, FILE_POS_START);
    got = ReadAll(o, (byte *) out, sizeof(out) - 1);
    out[got] = 0;
    return got;
}

static const char sample[] =
    "Name,Qty,Price\r\n"
    "\"Smith, J\",3,$4.50\r\n"
    "\"say \"\"hi\"\"\",-2.5e1,\"1,234\"\r\n"
    "last,,0.5\r\n"
    "\" 12 \",1e5,12abc\r\n"
    "-,1.2.3,\r\n";

int main(int argc, char **argv)
{
    FileHandle f, o;
    VMChain chain = 0, again = 0, junk = 0;
    ClipboardItemFormat cif = 0;
    TransError e;
    word got;
    SSMetaStruc ws;
    byte c[64];
    MemHandle map;

    (void) argc;
    if (XlatBoot(argv))
	return 1;
    ssmetaLib = GeodeFind("ssmeta  ", GEODE_NAME_SIZE, 0, 0);
    mathLib = GeodeFind("math    ", GEODE_NAME_SIZE, 0, 0);
    CHECK(ssmetaLib && mathLib);
    xInitForStorage = Entry(ssmetaLib, E_INITFORSTORAGE);
    xInitForRetrieval = Entry(ssmetaLib, E_INITFORRETRIEVAL);
    xSetScrapSize = Entry(ssmetaLib, E_SETSCRAPSIZE);
    xAddEntry = Entry(ssmetaLib, E_ADDENTRY);
    xGetFirstEntry = Entry(ssmetaLib, E_GETFIRSTENTRY);
    xGetNextEntry = Entry(ssmetaLib, E_GETNEXTENTRY);
    xGetEntryByCoord = Entry(ssmetaLib, E_GETENTRYBYCOORD);
    xUnlock = Entry(ssmetaLib, E_UNLOCK);
    xFloatInit = Entry(mathLib, M_FLOATINIT);
    xFloatInit(FP_DEFAULT_STACK_ELEMENTS, FLOAT_STACK_GROW);

    /* the format */
    Format("A.CSV", sample, sizeof(sample) - 1, 1);
    Format("B.CSV", "a,b\r\n\x1a", 6, 1);		/* ^Z at the end */
    Format("C.CSV", "a,b\x1a\r\nc", 8, 0);		/* ^Z inside */
    Format("D.CSV", "a,\x01,b", 5, 0);			/* a control char */
    Format("E.CSV", "", 0, 0);				/* empty */
    Format("F.CSV", "a\tb\r\nc\n", 7, 1);		/* tab, LF */

    /* the import */
    f = MK("A.CSV", sample, sizeof(sample) - 1);
    e = Import(f, 0, 0, &chain, &cif);
    printf("import: %d, chain %lx, format %d\n", (int) e,
	   (unsigned long) chain, (int) cif);
    CHECK(e == TE_NO_ERROR);
    CHECK(VMCHAIN_GET_VM_BLOCK(chain) != 0);
    CHECK(cif == CIF_SPREADSHEET);
    FileClose(f, FALSE);
    if (e == TE_NO_ERROR) {
	Open(chain);
	CHECK(rs.SSMDAS_scrapRows == 6 && rs.SSMDAS_scrapCols == 3);
	Text(0, 0, "Name");
	Text(0, 1, "Qty");
	Text(0, 2, "Price");
	Text(1, 0, "Smith, J");
	Num(1, 1, 0xC000000000000000ULL, 0x4000);	/* 3 */
	Num(1, 2, 0x9000000000000000ULL, 0x4001);	/* $4.50 */
	Text(2, 0, "say \"hi\"");
	Num(2, 1, 0xC800000000000000ULL, 0xC003);	/* -2.5e1 = -25 */
	Num(2, 2, 0x9a40000000000000ULL, 0x4009);	/* "1,234" */
	Text(3, 0, "last");
	None(3, 1);					/* the empty field */
	Num(3, 2, 0x8000000000000000ULL, 0x3ffe);	/* 0.5 */
	Num(4, 0, 0xC000000000000000ULL, 0x4002);		/* " 12 " */
	Num(4, 1, 0xC350000000000000ULL, 0x400f);	/* 1e5 */
	Text(4, 2, "12abc");
	Text(5, 0, "-");
	Text(5, 1, "1.2.3");
	None(5, 2);
	CHECK(CountEntries(DAS_CELL) == 16);
	CHECK(CountEntries(DAS_FIELD) == 3);
	Field(0, "Field 1", 10);
	Field(1, "Field 2", 10);
	Field(2, "Field 3", 10);
    }

    /* the export of it, without a map: the file again (the number fields
     * in the general format, the empty field, the quotes) */
    o = FileCreate("OUT.CSV", FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
		   FILE_DENY_NONE, 0);
    e = Export(o, 0, 0, chain, CIF_SPREADSHEET);
    got = ExportedText(o);
    printf("export: %d, %u bytes\n", (int) e, got);
    CHECK(e == TE_NO_ERROR);
    CHECK(strstr(out, "Name,Qty,Price\r\n\"Smith, J\",3,4.5\r\n"
		   "\"say \"\"hi\"\"\",-25,1234\r\nlast,,0.5\r\n") == out);
    CHECK(strstr(out, "\r\n12,100000,12abc\r\n-,1.2.3,\r\n") != NULL);
    CHECK(got > 0 && !(e != TE_NO_ERROR));
    /* (without a map: no ^Z at the end of the file? the asm writes one) */
    CHECK(out[got - 1] == 0x1a);
    /* the exported file is a CSV and imports again */
    {
	word n = 99;

	FilePos(o, 0, FILE_POS_START);
	CHECK(FormatOf(o, &n) == TE_NO_ERROR && n == 0);
	FilePos(o, 0, FILE_POS_START);
	e = Import(o, 0, 0, &again, &cif);
	CHECK(e == TE_NO_ERROR && VMCHAIN_GET_VM_BLOCK(again) != 0);
	if (e == TE_NO_ERROR) {
	    Open(again);
	    Text(1, 0, "Smith, J");
	    Num(1, 2, 0x9000000000000000ULL, 0x4001);
	    Num(4, 1, 0xC350000000000000ULL, 0x400f);
	    xUnlock(&rs);
	}
    }
    FileClose(o, FALSE);

    /* the import with a map: the columns of the file 0, 1, 2 to the
     * fields 2, (none), 0 of the item */
    {
	static const MapPair pairs[] = { { 0, 2 }, { 2, 0 } };

	map = MakeMap(3, pairs, 2);
    }
    f = MK("A.CSV", sample, sizeof(sample) - 1);
    again = 0;
    e = Import(f, 0, map, &again, &cif);
    CHECK(e == TE_NO_ERROR && VMCHAIN_GET_VM_BLOCK(again) != 0);
    FileClose(f, FALSE);
    if (e == TE_NO_ERROR) {
	Open(again);
	Text(1, 2, "Smith, J");
	Num(1, 0, 0x9000000000000000ULL, 0x4001);
	None(1, 1);
	Text(2, 2, "say \"hi\"");
	Num(2, 0, 0x9a40000000000000ULL, 0x4009);
	CHECK(CountEntries(DAS_FIELD) == 2);
	Field(0, "Field 1", 10);
	Field(2, "Field 3", 10);
	xUnlock(&rs);
    }

    /* the export of a transfer item made by hand: sparse cells, the quote
     * and apostrophe handling, a CR in the text */
    xInitForStorage(&ws, vm, 0);
    AddCell(&ws, 0, 0, c, TextCell(c, "plain"));
    AddCell(&ws, 0, 2, c, TextCell(c, "a,b"));
    AddCell(&ws, 1, 1, c, ConstCell(c, 0x9a50000000000000ULL, 0x4009));
    AddCell(&ws, 1, 3, c, TextCell(c, "'123"));
    AddCell(&ws, 3, 0, c, TextCell(c, "say \"x\""));
    AddCell(&ws, 3, 1, c, TextCell(c, "l1\rl2"));
    xSetScrapSize(&ws, 4, 4);
    chain = VMCHAIN_MAKE_FROM_VM_BLOCK(ws.SSMDAS_hdrBlkVMHan);
    o = FileCreate("OUT2.CSV", FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
		   FILE_DENY_NONE, 0);
    e = Export(o, 0, 0, chain, CIF_SPREADSHEET);
    got = ExportedText(o);
    CHECK(e == TE_NO_ERROR);
    printf("export 2: %u bytes\n", got);
    CHECK(!strcmp(out, "plain,,\"a,b\",\r\n"
			",1234.5,,\"123\"\r\n"
			",,,\r\n"
			"\"say \"\"x\"\"\",\"l1\rl2\",,\r\n\x1a"));
    FileClose(o, FALSE);

    /* the same with a map: file field 0 from item field 2, file field 1
     * from item field 0 (the item field 1 and 3 are not in the file) */
    {
	static const MapPair pairs[] = { { 2, 0 }, { 0, 1 } };

	map = MakeMap(2, pairs, 2);
    }
    o = FileCreate("OUT3.CSV", FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
		   FILE_DENY_NONE, 0);
    e = Export(o, 0, map, chain, CIF_SPREADSHEET);
    got = ExportedText(o);
    CHECK(e == TE_NO_ERROR);
    printf("export 3: %u bytes\n", got);
    CHECK(!strcmp(out, "\"a,b\",plain\r\n"
			",\r\n"
			",\r\n"
			",\"say \"\"x\"\"\"\r\n\x1a"));
    FileClose(o, FALSE);

    /* what is refused */
    f = MK("N.CSV", "a,b\0c\r\n", 8);
    junk = 0;
    e = Import(f, 0, 0, &junk, &cif);
    CHECK(e == TE_INVALID_FORMAT);
    FileClose(f, FALSE);
    {
	static char longField[400];

	memset(longField, 'x', sizeof(longField));
	memcpy(longField + 300, "\r\n", 2);
	f = MK("L.CSV", longField, 302);
	e = Import(f, 0, 0, &junk, &cif);
	CHECK(e == TE_INVALID_FORMAT);	/* more than 254 characters */
	FileClose(f, FALSE);
	longField[0] = '"';
	longField[299] = '"';
	f = MK("L2.CSV", longField, 302);
	e = Import(f, 0, 0, &junk, &cif);
	CHECK(e == TE_NO_ERROR);	/* quoted: it is not cut */
	FileClose(f, FALSE);
    }
    o = FileCreate("OUT4.CSV", FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
		   FILE_DENY_NONE, 0);
    CHECK(Export(o, 0, 0, chain, CIF_BITMAP) ==
	  TE_EXPORT_INVALID_CLIPBOARD_FORMAT);
    CHECK(Export(o, 0, 0, 0, CIF_SPREADSHEET) == TE_EXPORT_FILE_EMPTY);
    FileClose(o, FALSE);

    /* and the library goes on */
    f = MK("A.CSV", sample, sizeof(sample) - 1);
    again = 0;
    e = Import(f, 0, 0, &again, &cif);
    CHECK(e == TE_NO_ERROR && VMCHAIN_GET_VM_BLOCK(again) != 0);
    FileClose(f, FALSE);

    return XlatDone();
}
