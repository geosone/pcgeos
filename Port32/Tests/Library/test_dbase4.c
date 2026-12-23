/*
 * test_dbase4.c -- the dBase IV translation library (Library/Trans/
 * Database/DBase4, dbase4.lib, with DBCommon) on the spreadsheet meta
 * library and impex, through the routines impex calls (TR_GET_FORMAT,
 * TR_IMPORT, TR_EXPORT):
 *   - the format of a file: the version byte, the header size that is
 *     the descriptors and the byte after them, the types of the fields;
 *   - a dBase IV file written out by hand (text, numeric, decimal,
 *     logical, date and memo fields, a deleted record, blank fields)
 *     imported into a spreadsheet transfer item: the cells (the number
 *     fields as 80-bit floats, the logical ones as Yes/No/True/False,
 *     the blank ones none, the trailing spaces of the text cut), the
 *     field infos (names, types, sizes) and the size of the scrap;
 *   - the import with a map list block;
 *   - the export of that item: the bytes of the file against the file
 *     written out by hand (the header, the fixed width records, ^Z at
 *     the end), the item made by hand without field infos (names,
 *     widths and types from its first two rows), with a map, the round
 *     trip of the dates;
 *   - what is refused: a wrong version byte, a cut file, a record that
 *     starts with another byte, an export of a bitmap or of nothing.
 */
#define XLAT		dbase4
#define XLAT_EXTRA_LIB	ssmeta
#define XLAT_TOP	"DB4XTOP"
#define XLAT_VM		"DB4X.VM"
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

/* a dBase IV file written out by hand: the header (32 bytes, the
 * descriptors of NAME C(10), QTY N(6), PRICE N(8,2), OK L(1), DAY D(8),
 * NOTE M(10) and the CR), the records */
#define DB_FIELDS	6
#define DB_HEADER	(32 + DB_FIELDS * 32 + 1)
#define DB_RECORD	(1 + 10 + 6 + 8 + 1 + 8 + 10)

static byte file[2000];
static word fileSize;

static void PutB(const void *p, word n)
{
    memcpy(file + fileSize, p, n);
    fileSize += n;
}

static void Desc(const char *name, char type, int len, int dec)
{
    byte d[32];

    memset(d, 0, sizeof(d));
    strcpy((char *) d, name);
    d[11] = (byte) type;
    d[16] = (byte) len;
    d[17] = (byte) dec;
    PutB(d, 32);
}

static void Header(int nrec, int version)
{
    byte h[32];

    memset(h, 0, sizeof(h));
    h[0] = (byte) version;
    h[1] = 20;
    h[2] = 12;
    h[3] = 23;
    h[4] = (byte) nrec;
    h[8] = DB_HEADER & 0xff;
    h[9] = DB_HEADER >> 8;
    h[10] = DB_RECORD & 0xff;
    h[11] = DB_RECORD >> 8;
    fileSize = 0;
    PutB(h, 32);
    Desc("NAME", 'C', 10, 0);
    Desc("QTY", 'N', 6, 0);
    Desc("PRICE", 'F', 8, 2);
    Desc("OK", 'L', 1, 0);
    Desc("DAY", 'D', 8, 0);
    Desc("NOTE", 'M', 10, 0);
    PutB("\r", 1);
}

static void Rec(const char *flag, const char *s)
{
    PutB(flag, 1);
    PutB(s, (word) strlen(s));
}

static void Rec3(const char *flag, const char *name, const char *qty,
		 const char *price, const char *ok, const char *day,
		 const char *note)
{
    char s[64];

    sprintf(s, "%-10s%6s%8s%1s%8s%-10s", name, qty, price, ok, day, note);
    Rec(flag, s);
}

static void Sample(void)
{
    Header(4, 3);
    Rec3(" ", "Smith", "3", "4.50", "Y", "20201231", "");
    Rec3("*", "gone", "", "", "", "", "");
    Rec3(" ", "Jo", "-2", "10.25", "F", "", "");
    Rec3(" ", "", "", "", " ", "19991201", "");
    PutB("\x1a", 1);
}

static TransError ImportBuf(const void *d, word n, word fmt, MemHandle map,
			    VMChain *chain, ClipboardItemFlags *dummy)
{
    ClipboardItemFormat cif;
    FileHandle f = MK("IN.DBF", d, n);
    TransError e = Import(f, fmt, map, chain, &cif);

    (void) dummy;
    FileClose(f, FALSE);
    return e;
}

/* a number cell is there (a constant), whatever its value */
static void IsNum(word row, word col)
{
    const byte *c = CellAt(row, col);

    if (!c || c[4] != 2) {
	printf("cell (%u,%u): wanted a number\n", row, col);
	fails++;
    }
    if (c)
	xUnlock(&rs);
}

/* the FieldDataType of the field info of a column */
static void FieldType(word col, byte type)
{
    SSMetaEntry *e;

    rs.SSMDAS_dataArraySpecifier = DAS_FIELD;
    rs.SSMDAS_row = 0;
    rs.SSMDAS_col = col;
    e = xGetEntryByCoord(&rs);
    if (!e || ((const byte *) (e + 1))[42] != type) {
	printf("field %u: wanted the type %u\n", col, type);
	fails++;
    }
    if (e)
	xUnlock(&rs);
}

/* a file of one float field without decimals */
static void OneFloat(void)
{
    byte h[32];

    memset(h, 0, sizeof(h));
    h[0] = 3;
    h[4] = 1;
    h[8] = 65;
    h[10] = 7;
    fileSize = 0;
    PutB(h, 32);
    Desc("F1", 'F', 6, 0);
    PutB("\r", 1);
    PutB(" ", 1);
    PutB("    12", 6);
    PutB("\x1a", 1);
}

int main(int argc, char **argv)
{
    FileHandle o;
    VMChain chain = 0, again = 0, junk = 0;
    ClipboardItemFormat cif = 0;
    TransError e;
    word got;
    SSMetaStruc ws;
    byte c[64];
    MemHandle map;
    int i;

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
    Sample();
    Format("A.DBF", file, fileSize, 1);
    Header(1, 0x43);
    Format("B.DBF", file, fileSize, 1);		/* with an MDX file */
    Header(1, 0x8b);
    Format("C.DBF", file, fileSize, 1);		/* with a memo */
    Header(1, 0x83);
    Format("D.DBF", file, fileSize, 0);		/* dBase III with a memo */
    Header(1, 0x30);
    Format("E.DBF", file, fileSize, 0);		/* another version */
    Format("F.DBF", "", 0, 0);

    /* the import */
    Sample();
    e = ImportBuf(file, fileSize, 0, 0, &chain, NULL);
    printf("import: %d, chain %lx\n", (int) e, (unsigned long) chain);
    CHECK(e == TE_NO_ERROR);
    CHECK(VMCHAIN_GET_VM_BLOCK(chain) != 0);
    if (e == TE_NO_ERROR) {
	Open(chain);
	CHECK(rs.SSMDAS_scrapRows == 3 && rs.SSMDAS_scrapCols == 6);
	Text(0, 0, "Smith");
	Num(0, 1, 0xC000000000000000ULL, 0x4000);	/* 3 */
	Num(0, 2, 0x9000000000000000ULL, 0x4001);	/* 4.50 */
	Text(0, 3, "Yes");
	IsNum(0, 4);					/* 20201231 */
	None(0, 5);					/* the memo */
	Text(1, 0, "Jo");
	Num(1, 1, 0x8000000000000000ULL, 0xC000);	/* -2 */
	Num(1, 2, 0xA400000000000000ULL, 0x4002);	/* 10.25 */
	Text(1, 3, "False");
	None(1, 4);					/* a blank date */
	None(1, 5);
	None(2, 0);					/* a blank name */
	IsNum(2, 1);				/* (a blank number) */
	IsNum(2, 2);
	None(2, 3);
	IsNum(2, 4);					/* 19991201 */
	CHECK(CountEntries(DAS_FIELD) == 6);
	Field(0, "NAME", 10);
	Field(1, "QTY", 6);
	Field(2, "PRICE", 8);
	Field(3, "OK", 32);
	Field(4, "DAY", 8);
	Field(5, "NOTE", 10);
	FieldType(1, 2);				/* QTY: FDT_INTEGER */
	FieldType(2, 3);				/* PRICE: FDT_REAL */
    }

    /* the export of it, no map: the field infos give the names, types and
     * widths */
    o = FileCreate("OUT.DBF", FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
		   FILE_DENY_NONE, 0);
    e = Export(o, 0, 0, chain, CIF_SPREADSHEET);
    got = ExportedText(o);
    printf("export: %d, %u bytes\n", (int) e, got);
    CHECK(e == TE_NO_ERROR);
    CHECK(got == 32 + DB_FIELDS * 32 + 1 + 3 * 93 + 1);
    if (got > 100) {
	const byte *h = (const byte *) out;

	CHECK(h[0] == 3 && h[4] == 3 && Rd16(h + 8) == 225 &&
	      Rd16(h + 10) == 93);
	CHECK(!strcmp(out + 32, "NAME") && out[32 + 11] == 'C' &&
	      h[32 + 16] == 10);
	CHECK(!strcmp(out + 64, "QTY") && out[64 + 11] == 'N' &&
	      h[64 + 16] == 16 && h[64 + 17] == 0);
	CHECK(!strcmp(out + 96, "PRICE") && out[96 + 11] == 'F' &&
	      h[96 + 16] == 16 && h[96 + 17] == 2);
	CHECK(!strcmp(out + 128, "OK") && out[128 + 11] == 'C' &&
	      h[128 + 16] == 32);
	CHECK(!strcmp(out + 160, "DAY") && out[160 + 11] == 'D' &&
	      h[160 + 16] == 8);
	CHECK(!strcmp(out + 192, "NOTE") && out[192 + 11] == 'C' &&
	      h[192 + 16] == 10);
	CHECK(out[224] == '\r');
	CHECK(!memcmp(out + 225, " Smith     " "               3"
		      "            4.50", 1 + 10 + 16 + 16));
	CHECK(!memcmp(out + 225 + 93 - 10 - 8, "20201231", 8));
	CHECK(!memcmp(out + 225 + 93, " Jo        "
		      "              -2", 1 + 10 + 16));
	CHECK(!memcmp(out + 225 + 93 * 2 + 93 - 10 - 8, "19991201", 8));
	CHECK((byte) out[got - 1] == 0x1a);
    }
    /* the exported file is a dBase IV file and imports again */
    {
	word n = 99;

	FilePos(o, 0, FILE_POS_START);
	CHECK(FormatOf(o, &n) == TE_NO_ERROR && n == 0);
	FilePos(o, 0, FILE_POS_START);
	again = 0;
	e = Import(o, 0, 0, &again, &cif);
	CHECK(e == TE_NO_ERROR && VMCHAIN_GET_VM_BLOCK(again) != 0);
	if (e == TE_NO_ERROR) {
	    Open(again);
	    CHECK(rs.SSMDAS_scrapRows == 3);
	    Text(0, 0, "Smith");
	    Num(0, 1, 0xC000000000000000ULL, 0x4000);
	    Num(1, 1, 0x8000000000000000ULL, 0xC000);
	    Num(1, 2, 0xA400000000000000ULL, 0x4002);
	    IsNum(0, 4);
	    IsNum(2, 4);
	    xUnlock(&rs);
	}
    }
    FileClose(o, FALSE);

    /* a float field without decimals is an integer */
    OneFloat();
    again = 0;
    e = ImportBuf(file, fileSize, 0, 0, &again, NULL);
    CHECK(e == TE_NO_ERROR && VMCHAIN_GET_VM_BLOCK(again) != 0);
    if (e == TE_NO_ERROR) {
	Open(again);
	Num(0, 0, 0xC000000000000000ULL, 0x4002);	/* 12 */
	FieldType(0, 2);
	xUnlock(&rs);
    }

    /* the import with a map: the fields 0 and 2 of the file to the
     * columns 2 and 0 of the item */
    {
	static const MapPair pairs[] = { { 0, 2 }, { 2, 0 } };

	map = MakeMap(3, pairs, 2);
    }
    Sample();
    again = 0;
    e = ImportBuf(file, fileSize, 0, map, &again, NULL);
    CHECK(e == TE_NO_ERROR && VMCHAIN_GET_VM_BLOCK(again) != 0);
    if (e == TE_NO_ERROR) {
	Open(again);
	Text(0, 2, "Smith");
	Num(0, 0, 0x9000000000000000ULL, 0x4001);
	None(0, 1);
	Text(1, 2, "Jo");
	Num(1, 0, 0xA400000000000000ULL, 0x4002);
	CHECK(CountEntries(DAS_FIELD) == 2);
	xUnlock(&rs);
    }

    /* the export of an item made by hand: no field infos, the names, the
     * widths and the types from the first two rows */
    xInitForStorage(&ws, vm, 0);
    AddCell(&ws, 0, 0, c, TextCell(c, "Name"));
    AddCell(&ws, 0, 1, c, TextCell(c, "Qty"));
    AddCell(&ws, 1, 0, c, TextCell(c, "abc"));
    AddCell(&ws, 1, 1, c, ConstCell(c, 0xC000000000000000ULL, 0x4000));
    AddCell(&ws, 2, 0, c, TextCell(c, "x"));
    AddCell(&ws, 3, 1, c, ConstCell(c, 0x9a50000000000000ULL, 0x4009));
    xSetScrapSize(&ws, 4, 2);
    chain = VMCHAIN_MAKE_FROM_VM_BLOCK(ws.SSMDAS_hdrBlkVMHan);
    o = FileCreate("OUT2.DBF", FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
		   FILE_DENY_NONE, 0);
    e = Export(o, 0, 0, chain, CIF_SPREADSHEET);
    got = ExportedText(o);
    CHECK(e == TE_NO_ERROR);
    printf("export 2: %u bytes\n", got);
    CHECK(got == 32 + 2 * 32 + 1 + 4 * 15 + 1);
    if (got > 97) {
	const byte *h = (const byte *) out;

	CHECK(h[0] == 3 && h[4] == 4 && Rd16(h + 8) == 97 &&
	      Rd16(h + 10) == 15);
	CHECK(!strcmp(out + 32, "Name") && out[32 + 11] == 'C' &&
	      h[32 + 16] == 8);
	CHECK(!strcmp(out + 64, "Qty") && out[64 + 11] == 'F' &&
	      h[64 + 16] == 6);
	CHECK(out[96] == '\r');
	for (i = 0; i < 4; i++) {
	    char rec[16];

	    memcpy(rec, out + 97 + i * 15, 15);
	    rec[15] = 0;
	    printf("rec %d: [%s]\n", i, rec);
	}
	CHECK(!memcmp(out + 97, " Name           ", 15));	/* text in N: blank */
	CHECK(!memcmp(out + 97 + 15, " abc       3.00", 15));
	CHECK(!memcmp(out + 97 + 30, " x             ", 15));
	CHECK(!memcmp(out + 97 + 45, "         1234.5", 15));
	CHECK((byte) out[got - 1] == 0x1a);
    }
    FileClose(o, FALSE);

    /* the same with a map: file field 0 from item column 1, field 1 from
     * column 0 */
    {
	static const MapPair pairs[] = { { 1, 0 }, { 0, 1 } };

	map = MakeMap(2, pairs, 2);
    }
    o = FileCreate("OUT3.DBF", FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
		   FILE_DENY_NONE, 0);
    e = Export(o, 0, map, chain, CIF_SPREADSHEET);
    got = ExportedText(o);
    CHECK(e == TE_NO_ERROR);
    printf("export 3: %u bytes\n", got);
    CHECK(got > 97 && !strcmp(out + 32, "Qty") && !strcmp(out + 64, "Name"));
    FileClose(o, FALSE);

    /* what is refused */
    Sample();
    file[0] = 0x30;
    junk = 0;
    CHECK(ImportBuf(file, fileSize, 0, 0, &junk, NULL) == TE_INVALID_FORMAT);
    Sample();
    CHECK(ImportBuf(file, 100, 0, 0, &junk, NULL) == TE_FILE_ERROR);
    CHECK(ImportBuf(file, fileSize - 30, 0, 0, &junk, NULL) ==
	  TE_FILE_ERROR);
    file[DB_HEADER] = 'Q';			/* the flag of a record */
    CHECK(ImportBuf(file, fileSize, 0, 0, &junk, NULL) == TE_FILE_ERROR);
    Sample();
    file[DB_HEADER + 1 + 10 + 6 + 8] = 'x';	/* a logical value */
    CHECK(ImportBuf(file, fileSize, 0, 0, &junk, NULL) == TE_FILE_ERROR);
    o = FileCreate("OUT4.DBF", FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
		   FILE_DENY_NONE, 0);
    CHECK(Export(o, 0, 0, chain, CIF_BITMAP) ==
	  TE_EXPORT_INVALID_CLIPBOARD_FORMAT);
    CHECK(Export(o, 0, 0, 0, CIF_SPREADSHEET) == TE_EXPORT_FILE_EMPTY);
    FileClose(o, FALSE);

    /* and the library goes on */
    Sample();
    again = 0;
    e = ImportBuf(file, fileSize, 0, 0, &again, NULL);
    CHECK(e == TE_NO_ERROR && VMCHAIN_GET_VM_BLOCK(again) != 0);

    return XlatDone();
}
