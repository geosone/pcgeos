/*
 * test_lotus123.c -- the Lotus 1-2-3 translation library (Library/Trans/
 * SSheet/Lotus123, lot123ss.lib) on the spreadsheet meta library and impex,
 * through the routines impex calls (TR_GET_FORMAT, TR_IMPORT, TR_EXPORT):
 *   - the format of a file: the BOF record with the versions 0x0404 (1.0),
 *     0x0405 (1A), 0x0406 (2.0) and 0x1000 (3, which has the number 2),
 *     not a file of another version, a short one, an empty one;
 *   - a file written out by hand (BOF, RANGE, INTEGER, NUMBER, LABEL and
 *     FORMULA records, records the import skips, EOF) imported into a
 *     spreadsheet transfer item: the cells, the numbers against the 80 bit
 *     floats written out by hand, the labels with their justification
 *     character, the formulas (postfix to the infix tokens of GeoCalc:
 *     operators, a function with a range, AND as a function, a negation, a
 *     number, an integer), the size of the scrap;
 *   - what is refused: a record of the wrong length, a file without the EOF
 *     record, an unknown opcode;
 *   - the export of a transfer item made with ssmeta: the 1390 bytes of the
 *     header with the range, the records of the label (with the three
 *     justification characters and the default), the number, the blank, the
 *     formulas (infix tokens to postfix), a formula that has no Lotus
 *     equivalent (the function ERR), the EOF record, against the bytes
 *     written out by hand;
 *   - the round trip: what is exported imports again to the same cells;
 *   - what is refused: an export of a bitmap or of nothing; the library
 *     goes on afterwards.
 */
#define XLAT		lot123ss
#define XLAT_EXTRA_LIB	ssmeta
#define XLAT_TOP	"LOTXTOP"
#define XLAT_VM		"LOTX.VM"
#include "test_xlatbitmap.h"
#include <lmem.h>
#include <math.h>

typedef WordFlags ClipboardItemFlags;	/* (Objects/clipbrd.goh) */
#include <ssmeta.h>

#define MK(n, d, s) MakeFile(n, (const byte *) (d), s)

enum {
    E_INITFORSTORAGE, E_INITFORRETRIEVAL, E_SETSCRAPSIZE = 6, E_ADDENTRY = 8,
    E_GETNEXTENTRY = 14, E_GETENTRYBYCOORD = 16,
    E_UNLOCK = 18, E_GETFIRSTENTRY = 13, E_RESETENTRYPOINTER = 12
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

static void Float80(byte *p, unsigned long long mant, word se)
{
    int i;

    for (i = 0; i < 8; i++)
	p[i] = (byte) (mant >> (8 * i));
    p[8] = (byte) se;
    p[9] = (byte) (se >> 8);
}

/* the cells of a transfer item as the spreadsheet makes them (ssheet.def:
 * CellCommon of 12 bytes, CT_TEXT 0, CT_CONSTANT 2, CT_FORMULA 4, CT_EMPTY
 * 10; CellFormula of 25 bytes with the tokens after) */
static word TextCell(byte *c, const char *s)
{
    memset(c, 0, 12);
    strcpy((char *) c + 12, s);
    return (word) (12 + strlen(s) + 1);
}

static word ConstCell(byte *c, unsigned long long mant, word se)
{
    memset(c, 0, 12);
    c[4] = 2;
    Float80(c + 12, mant, se);
    return 22;
}

static word EmptyCell(byte *c)
{
    memset(c, 0, 12);
    c[4] = 10;
    return 12;
}

static word FormulaCell(byte *c, const byte *tokens, word n)
{
    memset(c, 0, 25);
    c[4] = 4;
    c[12] = 0;					/* RT_VALUE */
    Float80(c + 13, 0xC000000000000000ULL, 0x4000);	/* 3 */
    c[23] = (byte) n;
    c[24] = (byte) (n >> 8);
    memcpy(c + 25, tokens, n);
    return (word) (25 + n);
}

static void AddCell(SSMetaStruc *s, word row, word col, const byte *c,
		    word size)
{
    s->SSMDAS_dataArraySpecifier = DAS_CELL;
    s->SSMDAS_row = row;
    s->SSMDAS_col = col;
    xAddEntry(s, SSMETA_ADD_TO_END, size, c);
}

static TransError Import(FileHandle f, word fmt, VMChain *chain,
			 ClipboardItemFormat *cif)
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
    e = r(&frame, &res);
    *chain = res.TIR_transferVMChain;
    *cif = res.TIR_clipboardFormat;
    if (e == TE_NO_ERROR)
	CHECK(res.TIR_manufacturerID == MANUFACTURER_ID_GEOWORKS);
    return e;
}

static TransError Export(FileHandle f, word fmt, VMChain chain,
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
    return r(&frame, &msg);
}

static void Format(const char *name, const void *data, word size, int want)
{
    word n = 99;
    FileHandle f = MK(name, data, size);
    TransError e = FormatOf(f, &n);

    if (e != TE_NO_ERROR || n != (word) (want < 0 ? NO_IDEA_FORMAT : want))
	printf("format of %s: error %d, number %d, wanted %d\n", name, (int) e,
	       (int) n, want);

    if (want < 0) {
	CHECK(e == TE_NO_ERROR && n == (word) NO_IDEA_FORMAT);
    } else {
	CHECK(e == TE_NO_ERROR && n == (word) want);
    }
    FileClose(f, FALSE);
}

static SSMetaStruc rs;

static const byte *CellAt(word row, word col, word *size)
{
    SSMetaEntry *e;

    rs.SSMDAS_dataArraySpecifier = DAS_CELL;
    rs.SSMDAS_row = row;
    rs.SSMDAS_col = col;
    e = xGetEntryByCoord(&rs);
    if (!e)
	return NULL;
    if (size)
	*size = e->SSME_entryDataSize;
    return (const byte *) (e + 1);
}

static void Text(word row, word col, const char *want)
{
    const byte *c = CellAt(row, col, NULL);

    if (!c || c[4] != 0 || strcmp((const char *) c + 12, want)) {
	printf("cell (%u,%u): wanted text \"%s\", got %s\n", row, col, want,
	       !c ? "none" : c[4] != 0 ? "another type" : (const char *) c + 12);
	fails++;
    }
    if (c)
	xUnlock(&rs);
}

static void Num(word row, word col, unsigned long long mant, word se)
{
    byte want[10];
    const byte *c = CellAt(row, col, NULL);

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
    const byte *c = CellAt(row, col, NULL);

    if (c) {
	printf("cell (%u,%u): wanted none\n", row, col);
	fails++;
	xUnlock(&rs);
    }
}

/* a formula cell: its tokens after the 25 bytes */
static void Formula(word row, word col, const byte *tokens, word n)
{
    word size = 0;
    const byte *c = CellAt(row, col, &size);

    if (!c || c[4] != 4 || size != 25 + n || c[12] != 0 ||
	c[23] != (byte) n || c[24] != (byte) (n >> 8) ||
	memcmp(c + 25, tokens, n)) {
	word i;

	printf("cell (%u,%u): formula wrong (%s, size %u wanted %u):",
	       row, col, !c ? "none" : c[4] != 4 ? "not a formula" : "a formula",
	       size, 25 + n);
	if (c)
	    for (i = 25; i < size; i++)
		printf(" %02x", c[i]);
	printf("\n");
	fails++;
    }
    if (c)
	xUnlock(&rs);
}

static void Open(VMChain chain)
{
    xInitForRetrieval(&rs, vm, VMCHAIN_GET_VM_BLOCK(chain));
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

static byte out[8000];

static word ExportedBytes(FileHandle o)
{
    word got;

    FilePos(o, 0, FILE_POS_START);
    got = ReadAll(o, out, sizeof(out));
    return got;
}

/* a record: opcode and length words, then the data bytes */
#define R(op, len)	(op) & 0xff, (op) >> 8, (len) & 0xff, (len) >> 8
#define W(x)		(x) & 0xff, (x) >> 8
/* a cell reference of a formula: the column and the row, absolute */
#define REF(col, row)	W(col), W(row)
/* the GeoCalc cell token: the row, then the column, 0x8000 is absolute */
#define CELLTOK(col, row) 2, W(0x8000 | (row)), W(0x8000 | (col))

static const byte lotusFile[] = {
    R(0, 2), W(0x0406),				/* BOF */
    R(6, 8), W(0), W(0), W(3), W(5),		/* RANGE: A1..D6 */
    R(2, 1), 0,					/* CALC_MODE: skipped */
    R(0x0d, 7), 0xff, W(0), W(0), W(42),	/* A1: the integer 42 */
    R(0x0d, 7), 0xff, W(1), W(0), W(0xffff),	/* B1: -1 */
    R(0x0e, 13), 0xff, W(2), W(0),
	0, 0, 0, 0, 0, 0, 0xf8, 0x3f,		/* C1: 1.5 */
    R(0x0f, 12), 0xff, W(0), W(1), '\'', 'H', 'e', 'l', 'l', 'o', 0,
						/* A2: 'Hello */
    R(0x0f, 10), 0xff, W(1), W(1), '"', 'r', 'g', 't', 0,	/* B2: "rgt */
    R(0x0f, 9), 0xff, W(2), W(1), '^', 'c', 'e', 0,	/* C2: ^ce */
    /* A3: A1+B1 */
    R(0x10, 5 + 8 + 2 + 12), 0xff, W(0), W(2), 0, 0, 0, 0, 0, 0, 0, 0,
	W(12), 1, REF(0, 0), 1, REF(1, 0), 0x09, 0x03,
    /* B3: SUM(A1..B1) */
    R(0x10, 5 + 8 + 2 + 12), 0xff, W(1), W(2), 0, 0, 0, 0, 0, 0, 0, 0,
	W(12), 2, REF(0, 0), REF(1, 0), 0x50, 1, 0x03,
    /* C3: A1*7 (an integer constant) */
    R(0x10, 5 + 8 + 2 + 10), 0xff, W(2), W(2), 0, 0, 0, 0, 0, 0, 0, 0,
	W(10), 1, REF(0, 0), 5, W(7), 0x0b, 0x03,
    /* D3: -A1 (the unary minus) */
    R(0x10, 5 + 8 + 2 + 7), 0xff, W(3), W(2), 0, 0, 0, 0, 0, 0, 0, 0,
	W(7), 1, REF(0, 0), 0x08, 0x03,
    /* A4: AND(A1, B1): the binary operator of Lotus is a function */
    R(0x10, 5 + 8 + 2 + 12), 0xff, W(0), W(3), 0, 0, 0, 0, 0, 0, 0, 0,
	W(12), 1, REF(0, 0), 1, REF(1, 0), 0x14, 0x03,
    /* B4: ABS(7.5) (a number constant) */
    R(0x10, 5 + 8 + 2 + 11), 0xff, W(1), W(3), 0, 0, 0, 0, 0, 0, 0, 0,
	W(11), 0, 0, 0, 0, 0, 0, 0, 0x1e, 0x40, 0x21, 0x03,
    /* the records that are skipped: COLW1, a record of a name */
    R(0x08, 3), 0, 0, 0,
    R(0x0b, 24), 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0,
    R(1, 0)					/* EOF */
};

int main(int argc, char **argv)
{
    FileHandle f, o;
    VMChain chain = 0, again = 0, junk = 0;
    ClipboardItemFormat cif = 0;
    TransError e;
    word got;
    SSMetaStruc ws;
    byte c[600];

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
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
    {
	static const byte v0404[] = { R(0, 2), W(0x0404), 0, 0, 0, 0 };
	static const byte v0405[] = { R(0, 2), W(0x0405), 0, 0, 0, 0 };
	static const byte v0406[] = { R(0, 2), W(0x0406), 0, 0, 0, 0 };
	static const byte v1000[] = { R(0, 0x1a), W(0x1000), W(4), 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
	static const byte v1000s[] = { R(0, 2), W(0x1000), W(4), 0, 0, 0, 0 };
	static const byte v0407[] = { R(0, 2), W(0x0407), 0, 0, 0, 0 };
	static const byte noBof[] = { R(1, 2), W(0x0406), 0, 0, 0, 0 };
	static const byte shortBof[] = { R(0, 2), W(0x0406) };

	Format("A.WKS", v0404, sizeof(v0404), 0);
	Format("B.WKS", v0405, sizeof(v0405), 0);
	Format("C.WK1", v0406, sizeof(v0406), 1);
	Format("D.WK3", v1000, sizeof(v1000), 2);
	Format("D2.WK3", v1000s, sizeof(v1000s), -1);
	Format("E.WK1", v0407, sizeof(v0407), -1);
	Format("F.WK1", noBof, sizeof(noBof), -1);
	Format("G.WK1", shortBof, sizeof(shortBof), -1);
	Format("H.WK1", "", 0, -1);
	Format("I.WK1", "hello, this is not a spreadsheet", 32, -1);
    }

    {
	word pos = 0;
	static byte pre[sizeof(lotusFile) + 4];

	while (pos < sizeof(lotusFile)) {
	    word len = lotusFile[pos + 2] | (lotusFile[pos + 3] << 8);

	    pos += 4 + len;
	    memcpy(pre, lotusFile, pos);
	    pre[pos] = 1; pre[pos + 1] = 0; pre[pos + 2] = 0; pre[pos + 3] = 0;
	    f = MK("P.WK1", pre, pos + 4);
	    junk = 0;
	    e = Import(f, 1, &junk, &cif);
	    CHECK(e == TE_NO_ERROR);
	    FileClose(f, FALSE);
	}
    }
    /* the import */
    f = MK("A.WK1", lotusFile, sizeof(lotusFile));
    e = Import(f, 1, &chain, &cif);
    printf("import: %d, chain %lx, format %d\n", (int) e,
	   (unsigned long) chain, (int) cif);
    CHECK(e == TE_NO_ERROR);
    CHECK(VMCHAIN_GET_VM_BLOCK(chain) != 0);
    CHECK(cif == CIF_SPREADSHEET);
    FileClose(f, FALSE);
    if (e == TE_NO_ERROR) {
	static const byte sum[] = {
	    7, 0x98, 0, CELLTOK(0, 0), 0x0a, 0, CELLTOK(1, 0), 9, 8, 3 };
	static const byte plus[] = {
	    CELLTOK(0, 0), 0x0a, 7, CELLTOK(1, 0), 3 };
	static const byte times[] = {
	    CELLTOK(0, 0), 0x0a, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0xE0, 0x01, 0x40, 3 };
	static const byte neg[] = { 0x0a, 1, CELLTOK(0, 0), 3 };
	static const byte and[] = {
	    7, 6, 0, CELLTOK(0, 0), 9, CELLTOK(1, 0), 9, 8, 3 };
	static const byte abs7[] = {
	    7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xf0, 0x01, 0x40, 9, 8, 3 };

	Open(chain);
	CHECK(rs.SSMDAS_scrapRows == 4 && rs.SSMDAS_scrapCols == 4);
	Num(0, 0, 0xA800000000000000ULL, 0x4004);	/* 42 */
	Num(0, 1, 0x8000000000000000ULL, 0xBFFF);	/* -1 */
	Num(0, 2, 0xC000000000000000ULL, 0x3FFF);	/* 1.5 */
	Text(1, 0, "'Hello");
	Text(1, 1, "\"rgt");
	Text(1, 2, "^ce");
	Formula(2, 0, plus, sizeof(plus));
	Formula(2, 1, sum, sizeof(sum));
	Formula(2, 2, times, sizeof(times));
	Formula(2, 3, neg, sizeof(neg));
	Formula(3, 0, and, sizeof(and));
	Formula(3, 1, abs7, sizeof(abs7));
	CHECK(CountEntries(DAS_CELL) == 12);
    }

    /* what is refused: a record of the wrong length (INTEGER with 6
     * bytes), a file without EOF, an unknown opcode */
    {
	static const byte badLen[] = {
	    R(0, 2), W(0x0406), R(0x0d, 6), 0xff, W(0), W(0), 42, R(1, 0) };
	static const byte noEof[] = {
	    R(0, 2), W(0x0406), R(0x0d, 7), 0xff, W(0), W(0), W(42) };
	static const byte badOp[] = {
	    R(0, 2), W(0x0406), R(0x7777, 1), 0, R(1, 0) };

	f = MK("B.WK1", badLen, sizeof(badLen));
	junk = 0;
	e = Import(f, 1, &junk, &cif);
	CHECK(e == TE_INVALID_FORMAT);
	FileClose(f, FALSE);
	f = MK("C.WK1", noEof, sizeof(noEof));
	e = Import(f, 1, &junk, &cif);
	CHECK(e == TE_FILE_READ);
	FileClose(f, FALSE);
	f = MK("D.WK1", badOp, sizeof(badOp));
	e = Import(f, 1, &junk, &cif);
	CHECK(e == TE_INVALID_FORMAT);
	FileClose(f, FALSE);
    }

    /* the export of a transfer item made by hand */
    xInitForStorage(&ws, vm, 0);
    AddCell(&ws, 0, 0, c, TextCell(c, "abc"));		/* default: ' */
    AddCell(&ws, 0, 1, c, TextCell(c, "^mid"));
    AddCell(&ws, 0, 2, c, TextCell(c, "\"r"));
    AddCell(&ws, 1, 0, c, ConstCell(c, 0xC000000000000000ULL, 0x4000));
    AddCell(&ws, 1, 1, c, EmptyCell(c));
    {
	/* A1+B1 */
	static const byte plus[] = {
	    CELLTOK(0, 0), 0x0a, 7, CELLTOK(1, 0), 3 };
	/* SUM(A1:B1): the range */
	static const byte sum[] = {
	    7, 0x98, 0, CELLTOK(0, 0), 0x0a, 0, CELLTOK(1, 0), 9, 8, 3 };
	/* (A1+B1)*2: parentheses, an operator with a higher priority */
	static const byte mul[] = {
	    4, CELLTOK(0, 0), 0x0a, 7, CELLTOK(1, 0), 5, 0x0a, 4, 0,
	    0, 0, 0, 0, 0, 0, 0, 0x80, 0x00, 0x40, 3 };
	/* the percent: Lotus has none */
	static const byte pct[] = { CELLTOK(0, 0), 0x0a, 2, 3 };
	/* "text" */
	static const byte str[] = { 1, 4, 0, 't', 'e', 'x', 't', 3 };

	AddCell(&ws, 2, 0, c, FormulaCell(c, plus, sizeof(plus)));
	AddCell(&ws, 2, 1, c, FormulaCell(c, sum, sizeof(sum)));
	AddCell(&ws, 2, 2, c, FormulaCell(c, mul, sizeof(mul)));
	AddCell(&ws, 2, 3, c, FormulaCell(c, pct, sizeof(pct)));
	AddCell(&ws, 3, 0, c, FormulaCell(c, str, sizeof(str)));
	{
	    static const byte t1[] = { CELLTOK(0, 0), 0x0a, 4, 0, 0,0,0,0,0,0,0,0x80, 0,0x40, 3 }; /* A1*2 */
	    static const byte t2[] = { 4, CELLTOK(0, 0), 5, 3 }; /* (A1) */
	    static const byte t3[] = { CELLTOK(0, 0), 0x0a, 4, CELLTOK(1, 0), 3 }; /* A1*B1 */
	    AddCell(&ws, 3, 1, c, FormulaCell(c, t1, sizeof(t1)));
	    AddCell(&ws, 3, 2, c, FormulaCell(c, t2, sizeof(t2)));
	    AddCell(&ws, 3, 3, c, FormulaCell(c, t3, sizeof(t3)));
	}
    }
    xSetScrapSize(&ws, 4, 4);
    chain = VMCHAIN_MAKE_FROM_VM_BLOCK(ws.SSMDAS_hdrBlkVMHan);
    o = FileCreate("OUT.WK1", FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
		   FILE_DENY_NONE, 0);
    e = Export(o, 1, chain, CIF_SPREADSHEET);
    got = ExportedBytes(o);
    printf("export: %d, %u bytes\n", (int) e, got);
    CHECK(e == TE_NO_ERROR);
    {
	static const byte tail[] = {
	    R(0x0f, 5 + 1 + 4), 0xf1, W(0), W(0), '\'', 'a', 'b', 'c', 0,
	    R(0x0f, 5 + 1 + 4), 0xf1, W(1), W(0), '^', 'm', 'i', 'd', 0,
	    R(0x0f, 5 + 1 + 2), 0xf1, W(2), W(0), '"', 'r', 0,
	    R(0x0e, 13), 0xf1, W(0), W(1), 0, 0, 0, 0, 0, 0, 0x08, 0x40,
	    R(0x0c, 5), 0xf1, W(1), W(1),
	    /* A1+B1 */
	    R(0x10, 5 + 8 + 2 + 12), 0xf1, W(0), W(2),
		0, 0, 0, 0, 0, 0, 0x08, 0x40, W(12),
		1, REF(0, 0), 1, REF(1, 0), 0x09, 0x03,
	    /* SUM(A1:B1) */
	    R(0x10, 5 + 8 + 2 + 12), 0xf1, W(1), W(2),
		0, 0, 0, 0, 0, 0, 0x08, 0x40, W(12),
		2, REF(0, 0), REF(1, 0), 0x50, 1, 0x03,
	    /* (A1+B1)*2 */
	    R(0x10, 5 + 8 + 2 + 23), 0xf1, W(2), W(2),
		0, 0, 0, 0, 0, 0, 0x08, 0x40, W(23),
		1, REF(0, 0), 1, REF(1, 0), 0x09, 0x04,
		0, 0, 0, 0, 0, 0, 0, 0, 0x40, 0x0b, 0x03,
	    /* the percent: the function ERR */
	    R(0x10, 5 + 8 + 2 + 2), 0xf1, W(3), W(2),
		0, 0, 0, 0, 0, 0, 0x08, 0x40, W(2), 0x20, 0x03,
	    /* "text" */
	    R(0x10, 5 + 8 + 2 + 7), 0xf1, W(0), W(3),
		0, 0, 0, 0, 0, 0, 0x08, 0x40, W(7),
		6, 't', 'e', 'x', 't', 0, 0x03,
	    /* A1*2 */
	    R(0x10, 5 + 8 + 2 + 16), 0xf1, W(1), W(3),
		0, 0, 0, 0, 0, 0, 0x08, 0x40, W(16),
		1, REF(0, 0), 0, 0, 0, 0, 0, 0, 0, 0, 0x40, 0x0b, 0x03,
	    /* (A1) */
	    R(0x10, 5 + 8 + 2 + 7), 0xf1, W(2), W(3),
		0, 0, 0, 0, 0, 0, 0x08, 0x40, W(7),
		1, REF(0, 0), 0x04, 0x03,
	    /* A1*B1 */
	    R(0x10, 5 + 8 + 2 + 12), 0xf1, W(3), W(3),
		0, 0, 0, 0, 0, 0, 0x08, 0x40, W(12),
		1, REF(0, 0), 1, REF(1, 0), 0x0b, 0x03,
	    R(1, 0)
	};
	static const byte head[] = {
	    R(0, 2), W(0x0406), R(6, 8), W(0), W(0), W(3), W(3) };

	CHECK(got == 1390 + sizeof(tail));
	CHECK(!memcmp(out, head, sizeof(head)));
	if (got > 1390) {
	    word i;

	    for (i = 0; i < sizeof(tail) && 1390 + i < got; i++)
		if (out[1390 + i] != tail[i]) {
		    printf("export differs at %u of the records: %02x, "
			   "wanted %02x\n", i, out[1390 + i], tail[i]);
		    fails++;
		    break;
		}
	}
    }
    /* the round trip: what is exported imports again */
    f = o;
    FilePos(f, 0, FILE_POS_START);
    again = 0;
    e = Import(f, 1, &again, &cif);
    CHECK(e == TE_NO_ERROR && VMCHAIN_GET_VM_BLOCK(again) != 0);
    if (e == TE_NO_ERROR) {
	static const byte plus[] = {
	    CELLTOK(0, 0), 0x0a, 7, CELLTOK(1, 0), 3 };

	Open(again);
	CHECK(rs.SSMDAS_scrapRows == 4 && rs.SSMDAS_scrapCols == 4);
	Text(0, 0, "'abc");
	Text(0, 1, "^mid");
	Text(0, 2, "\"r");
	Num(1, 0, 0xC000000000000000ULL, 0x4000);
	Formula(2, 0, plus, sizeof(plus));
	None(1, 1);				/* the blank: no cell */
    }
    FileClose(o, FALSE);

    /* what is refused */
    o = FileCreate("OUT4.WK1", FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
		   FILE_DENY_NONE, 0);
    CHECK(Export(o, 1, chain, CIF_BITMAP) ==
	  TE_EXPORT_INVALID_CLIPBOARD_FORMAT);
    CHECK(Export(o, 1, 0, CIF_SPREADSHEET) == TE_EXPORT_FILE_EMPTY);
    FileClose(o, FALSE);

    /* and the library goes on */
    f = MK("A.WK1", lotusFile, sizeof(lotusFile));
    again = 0;
    e = Import(f, 1, &again, &cif);
    CHECK(e == TE_NO_ERROR && VMCHAIN_GET_VM_BLOCK(again) != 0);
    FileClose(f, FALSE);

    return XlatDone();
}
