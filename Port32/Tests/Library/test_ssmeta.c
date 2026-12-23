/*
 * test_ssmeta.c -- the spreadsheet meta library (Library/SSMeta,
 * ssmeta.geo) in the C kernel, each routine taken by its entry number
 * (ssmeta.gp's), on a VM file of the GEOS top directory SSMETATOP next
 * to the program and on the clipboard file:
 *   - the header block of a scrap in the DOS16 layout (the VM chain
 *     tree, the links of the five huge arrays, the records, the size);
 *   - entries added in row order, in token order (the binary search),
 *     at the end, from a passed position; LocateOrAddEntry;
 *   - entries walked, found by token and by coordinate (and not found,
 *     then SSMetaDataArrayUnlock), the Nth;
 *   - the scrap as data records: field names from the first row or the
 *     DAS_FIELD entries, the text of text, constant and formula cells
 *     (numbers formatted with a pre-defined and a user's format, against
 *     math.geo's own formatting), an empty cell, SSMetaFormatCellText;
 *   - the file closed and opened again (SSMetaInitForRetrieval);
 *   - the clipboard: no scrap, a scrap cut and pasted, its header
 *     without registering it.
 */
#include "kernelC.h"
#include "ghal.h"
#include <heap.h>
#include <file.h>
#include <vm.h>
#include <math.h>

typedef WordFlags ClipboardItemFlags;	/* (Objects/clipbrd.goh) */
#include <ssmeta.h>

#include <stdio.h>
#include <string.h>

extern const unsigned char ssmeta_geode[];
extern const unsigned long ssmeta_geode_size;
extern const unsigned char math_geode[];
extern const unsigned long math_geode_size;
extern const unsigned char ui_geode[];
extern const unsigned long ui_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';

static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300], *p;
    ghal_file *f;
    size_t done = 0;

    sprintf(path, "%s%c%s", top, sep, rel);
    for (p = path; *p; p++)
	if (*p == '/')
	    *p = sep;
    if (!size) {
	ghal_fs_mkdir(path);
	return;
    }
    CHECK(ghal_fs_open(path, GHAL_FS_WRITE | GHAL_FS_CREATE |
				 GHAL_FS_TRUNCATE, &f) == GHAL_OK);
    ghal_fs_write(f, data, size, &done);
    CHECK(done == size);
    ghal_fs_close(f);
}

/* the entries (ssmeta.gp) */
enum {
    E_INITFORSTORAGE, E_INITFORRETRIEVAL, E_INITFORCUTCOPY,
    E_DONEWITHCUTCOPY, E_INITFORPASTE, E_DONEWITHPASTE, E_SETSCRAPSIZE,
    E_LOCATEORADDENTRY, E_ADDENTRY, E_SEEIFSCRAPPRESENT, E_GETSCRAPSIZE,
    E_GETNUMENTRIES, E_RESETENTRYPOINTER, E_GETFIRSTENTRY, E_GETNEXTENTRY,
    E_GETENTRYBYTOKEN, E_GETENTRYBYCOORD, E_GETNTHENTRY, E_UNLOCK,
    E_C_FIRST = 19,		/* the C stubs: the 19 above again */
    E_C_GETNUMBEROFDATARECORDS = 38, E_C_RESETFORDATARECORDS,
    E_C_FIELDNAMELOCK, E_C_FIELDNAMEUNLOCK, E_C_DATARECORDFIELDLOCK,
    E_C_DATARECORDFIELDUNLOCK, E_C_FORMATCELLTEXT,
    E_GETNUMBEROFDATARECORDS, E_RESETFORDATARECORDS, E_FIELDNAMELOCK,
    E_FIELDNAMEUNLOCK, E_DATARECORDFIELDLOCK, E_DATARECORDFIELDUNLOCK,
    E_FORMATCELLTEXT, E_DONEWITHCUTCOPYNOREGISTER,
    E_C_DONEWITHCUTCOPYNOREGISTER
};
/* math.geo's and ui.geo's (math32.gp, ui32.gp) */
#define M_FLOATINIT		0
#define M_FLOATFLOATTOASCII	40
#define M_FLOATFORMATNUMBER	143
#define U_OPENCLIPBOARDFILE	161

static GeodeHandle lib, mathLib, uiLib;

static void *Entry(GeodeHandle g, word n)
{
    void *p = ProcGetLibraryEntry(g, n);

    CHECK(p != NULL);
    return p;
}

static void (*xInitForStorage)(SSMetaStruc *, VMFileHandle, optr);
static void (*xInitForRetrieval)(SSMetaStruc *, VMFileHandle, VMBlockHandle);
static void (*xInitForCutCopy)(SSMetaStruc *, ClipboardItemFlags, optr);
static void (*xDoneWithCutCopy)(SSMetaStruc *);
static void (*xDoneWithCutCopyNoRegister)(SSMetaStruc *);
static Boolean (*xInitForPaste)(SSMetaStruc *, ClipboardItemFlags);
static void (*xDoneWithPaste)(SSMetaStruc *);
static void (*xSetScrapSize)(SSMetaStruc *, word, word);
static Boolean (*xLocateOrAddEntry)(SSMetaStruc *, word, word, const void *);
static void (*xAddEntry)(SSMetaStruc *, SSMetaAddEntryFlags, word,
			 const void *);
static Boolean (*xSeeIfScrapPresent)(ClipboardItemFlags);
static word (*xGetNumEntries)(SSMetaStruc *);
static SSMetaEntry *(*xGetFirstEntry)(SSMetaStruc *);
static SSMetaEntry *(*xGetNextEntry)(SSMetaStruc *);
static SSMetaEntry *(*xGetEntryByToken)(SSMetaStruc *, word);
static SSMetaEntry *(*xGetEntryByCoord)(SSMetaStruc *);
static SSMetaEntry *(*xGetNthEntry)(SSMetaStruc *, word);
static void (*xUnlock)(SSMetaStruc *);
static word (*xGetNumberOfDataRecords)(SSMetaStruc *);
static void (*xResetForDataRecords)(SSMetaStruc *);
static char *(*xFieldNameLock)(SSMetaStruc *, MemHandle *, word *);
static void (*xFieldNameUnlock)(SSMetaStruc *, MemHandle);
static char *(*xDataRecordFieldLock)(SSMetaStruc *, MemHandle *, word *);
static void (*xDataRecordFieldUnlock)(SSMetaStruc *, MemHandle);
static char *(*xFormatCellText)(SSMetaStruc *, SSMetaEntry *, word,
				MemHandle *, word *);
static void (*xFloatInit)(word, FloatStackType);
static word (*xFloatFloatToAscii)(FFA_stackFrame *, char *, FloatNum *);
static word (*xFloatFormatNumber)(FormatIdType, VMBlockHandle, VMFileHandle,
				  FloatNum *, char *);

static word W(const byte *p)
{
    return (word) (p[0] | (p[1] << 8));
}

static void SetW(byte *p, word v)
{
    p[0] = (byte) v;
    p[1] = (byte) (v >> 8);
}

/* 1234.5 in GEOS-80: mantissa 0x9a50000000000000, exponent 0x4009 */
static void Num(byte *p)
{
    memset(p, 0, 10);
    p[7] = 0x9a;
    p[6] = 0x50;
    SetW(p + 8, 0x4009);
}

/* cells (the spreadsheet's DOS16 layout) */
static word TextCell(byte *c, const char *s)
{
    memset(c, 0, 12);
    c[4] = 0;			/* CT_TEXT */
    strcpy((char *) c + 12, s);
    return (word) (12 + strlen(s) + 1);
}

static word ConstCell(byte *c, word attrs)
{
    memset(c, 0, 12);
    c[4] = 2;			/* CT_CONSTANT */
    SetW(c + 6, attrs);
    Num(c + 12);
    return 22;
}

static word FormulaCell(byte *c, word attrs, byte ret, const char *text)
{
    memset(c, 0, 25);
    c[4] = 4;			/* CT_FORMULA */
    SetW(c + 6, attrs);
    c[12] = ret;
    if (ret == 0)
	Num(c + 13);
    else
	SetW(c + 13, (word) strlen(text));
    SetW(c + 23, 3);		/* CF_formulaSize */
    memcpy(c + 25, "\x01\x02\x03", 3);
    if (text)
	strcpy((char *) c + 28, text);
    return (word) (28 + (text ? strlen(text) + 1 : 0));
}

static void AddCell(SSMetaStruc *s, SSMetaAddEntryFlags f, word row,
		    word col, const byte *c, word size)
{
    s->SSMDAS_dataArraySpecifier = DAS_CELL;
    s->SSMDAS_row = row;
    s->SSMDAS_col = col;
    xAddEntry(s, f, size, c);
}

/* the entries of the current array: their row*16+col or their token */
static int Walk(SSMetaStruc *s, word *out, Boolean tokens)
{
    SSMetaEntry *e;
    int n = 0;

    for (e = xGetFirstEntry(s); e; e = xGetNextEntry(s)) {
	CHECK(e->SSME_signature == 0x6307);
	out[n++] = tokens ? e->SSME_token :
	    (word) (e->SSME_coordRow * 16 + e->SSME_coordCol);
    }
    xUnlock(s);
    return n;
}

/* the text of a field lock: compared and released */
static void FieldIs(SSMetaStruc *s, Boolean name, const char *want,
		    Boolean block)
{
    MemHandle mh = (MemHandle) 0x1234;
    word len = 0;
    char *t = name ? xFieldNameLock(s, &mh, &len) :
	xDataRecordFieldLock(s, &mh, &len);

    CHECK(t != NULL);
    if (!t)
	return;
    CHECK(len == strlen(want) && !memcmp(t, want, len));
    if (len != strlen(want) || memcmp(t, want, len))
	printf("  got \"%.*s\" (%u), want \"%s\"\n", (int) len, t,
	       (unsigned) len, want);
    CHECK((mh != 0) == (block != 0));
    if ((mh != 0) != (block != 0))
	printf("  \"%s\": mh %lx\n", want, (unsigned long) mh);
    if (name)
	xFieldNameUnlock(s, mh);
    else
	xDataRecordFieldUnlock(s, mh);
}

static FloatFloatToAsciiParams userParams;

static void Expected(char *buf, Boolean user)
{
    byte nb[10];
    FloatNum n;
    FFA_stackFrame f;

    Num(nb);
    memcpy(&n, nb, sizeof n);
    if (!user) {
	buf[xFloatFormatNumber(FORMAT_ID_GENERAL, 0, 0, &n, buf)] = 0;
	return;
    }
    memset(&f, 0, sizeof f);
    f.FFA_float.FFA_params = userParams;
    f.FFA_float.FFA_params.formatFlags |= FFAF_FROM_ADDR;
    buf[xFloatFloatToAscii(&f, buf, &n)] = 0;
}

static VMBlockHandle TestStorage(VMFileHandle vm)
{
    SSMetaStruc s, t;
    MemHandle mh;
    byte *h, c[64], attrs[40], fib[80];
    word out[32], i;
    VMBlockHandle ha[5];
    SSMetaEntry *e;
    char want[64];
    int n;
    static const word tokens[] = { 10, 30, 20, 40, 25, 5, 35 };

    xInitForStorage(&s, vm, 0x123456789aULL);
    CHECK(s.SSMDAS_vmFileHan == vm && s.SSMDAS_hdrBlkVMHan != 0);
    CHECK(s.SSMDAS_sourceID == 0x123456789aULL);
    xSetScrapSize(&s, 3, 2);
    CHECK(s.SSMDAS_scrapRows == 3 && s.SSMDAS_scrapCols == 2);
    /* the header block, DOS16: tree, links, records, size */
    h = VMLock(vm, s.SSMDAS_hdrBlkVMHan, &mh);
    CHECK(W(h) == 0xffff && W(h + 2) == 6 && W(h + 4) == 5);
    for (i = 0; i < 5; i++) {
	CHECK(W(h + 6 + 4 * i) == 0);
	ha[i] = W(h + 8 + 4 * i);
	CHECK(ha[i] != 0);
	CHECK(W(h + 26 + 6 * i) == 0x3107 && W(h + 28 + 6 * i) == 0 &&
	      W(h + 30 + 6 * i) == 6 + 4 * i);
    }
    CHECK(W(h + 56) == 3 && W(h + 58) == 2);
    CHECK(sizeof(SSMetaHeaderBlock) == 60 && sizeof(SSMetaEntry) == 12);
    VMUnlock(mh);
    for (i = 0; i < 5; i++) {
	s.SSMDAS_dataArraySpecifier = (DataArraySpecifier) i;
	CHECK(xGetNumEntries(&s) == 0);
	CHECK(xGetFirstEntry(&s) == NULL);
	xUnlock(&s);
    }

    /* styles in token order: 5 (General), 9 (the user's 0x10) */
    memset(attrs, 0, sizeof attrs);
    SetW(attrs + 25, FORMAT_ID_GENERAL);
    s.SSMDAS_dataArraySpecifier = DAS_STYLE;
    s.SSMDAS_token = 5;
    CHECK(!xLocateOrAddEntry(&s, 5, sizeof attrs, attrs));
    SetW(attrs + 25, 0x10);
    s.SSMDAS_token = 9;
    CHECK(!xLocateOrAddEntry(&s, 9, sizeof attrs, attrs));
    s.SSMDAS_token = 2;
    CHECK(!xLocateOrAddEntry(&s, 2, sizeof attrs, attrs));
    CHECK(xLocateOrAddEntry(&s, 5, sizeof attrs, attrs));	/* there */
    CHECK(xGetNumEntries(&s) == 3);
    n = Walk(&s, out, TRUE);
    CHECK(n == 3 && out[0] == 2 && out[1] == 5 && out[2] == 9);
    /* the user's format 0x10 at the end */
    memset(&userParams, 0, sizeof userParams);
    userParams.totalDigits = 12;
    userParams.decimalLimit = 3;
    userParams.formatFlags = FFAF_USE_COMMAS;
    strcpy(userParams.header, "<");
    userParams.formatFlags |= FFAF_HEADER_PRESENT;
    s.SSMDAS_dataArraySpecifier = DAS_FORMAT;
    s.SSMDAS_token = 0x10;
    xAddEntry(&s, SSMETA_ADD_TO_END, sizeof userParams, &userParams);

    /* names in token order by binary search */
    s.SSMDAS_dataArraySpecifier = DAS_NAME;
    for (i = 0; i < sizeof tokens / sizeof tokens[0]; i++) {
	s.SSMDAS_token = tokens[i];
	xAddEntry(&s, SSMAEF_ADD_IN_TOKEN_ORDER, 2, &tokens[i]);
    }
    n = Walk(&s, out, TRUE);
    CHECK(n == 7);
    for (i = 1; i < 7; i++)
	CHECK(out[i - 1] < out[i]);
    e = xGetEntryByToken(&s, 25);
    CHECK(e && e->SSME_token == 25 && W((byte *) (e + 1)) == 25);
    CHECK(s.SSMDAS_nameEntry.SSMED_ptr == e &&
	  s.SSMDAS_nameEntry.SSMED_size == 14);
    xUnlock(&s);
    CHECK(xGetEntryByToken(&s, 26) == NULL);
    CHECK(s.SSMDAS_nameEntry.SSMED_ptr == NULL);
    xUnlock(&s);
    CHECK(xGetEntryByToken(&s, 99) == NULL);
    xUnlock(&s);
    e = xGetNthEntry(&s, 6);
    CHECK(e && e->SSME_token == 40);
    xUnlock(&s);
    CHECK(xGetNthEntry(&s, 7) == NULL);

    /* cells in row order, out of order */
    AddCell(&s, SSMAEF_ADD_IN_ROW_ORDER, 1, 1, c, ConstCell(c, 5));
    AddCell(&s, SSMAEF_ADD_IN_ROW_ORDER, 0, 0, c, TextCell(c, "Name"));
    AddCell(&s, SSMAEF_ADD_IN_ROW_ORDER, 2, 0, c,
	    FormulaCell(c, 5, 1, "xyz"));
    AddCell(&s, SSMAEF_ADD_IN_ROW_ORDER, 0, 1, c, TextCell(c, "Value"));
    AddCell(&s, SSMAEF_ADD_IN_ROW_ORDER, 1, 0, c, TextCell(c, "abc"));
    AddCell(&s, SSMAEF_ADD_IN_ROW_ORDER, 2, 1, c, FormulaCell(c, 9, 0, NULL));
    n = Walk(&s, out, FALSE);
    CHECK(n == 6 && out[0] == 0 && out[1] == 1 && out[2] == 16 &&
	  out[3] == 17 && out[4] == 32 && out[5] == 33);
    s.SSMDAS_row = 1;
    s.SSMDAS_col = 0;
    e = xGetEntryByCoord(&s);
    CHECK(e && e->SSME_coordRow == 1 && e->SSME_coordCol == 0 &&
	  e->SSME_entryDataSize == 16 &&
	  !strcmp((char *) (e + 1) + 12, "abc"));
    xUnlock(&s);
    s.SSMDAS_col = 3;
    CHECK(xGetEntryByCoord(&s) == NULL);
    xUnlock(&s);

    /* the scrap as data records: the first row has the names */
    CHECK(xGetNumberOfDataRecords(&s) == 2);
    xResetForDataRecords(&s);
    CHECK(s.SSMDAS_row == 1 && s.SSMDAS_col == 0);
    FieldIs(&s, TRUE, "Name", FALSE);
    s.SSMDAS_col = 1;
    FieldIs(&s, TRUE, "Value", FALSE);
    s.SSMDAS_col = 0;
    FieldIs(&s, FALSE, "abc", FALSE);
    s.SSMDAS_col = 1;
    Expected(want, FALSE);
    FieldIs(&s, FALSE, want, TRUE);
    s.SSMDAS_row = 2;
    s.SSMDAS_col = 0;
    FieldIs(&s, FALSE, "xyz", FALSE);
    s.SSMDAS_col = 1;
    Expected(want, TRUE);
    CHECK(want[0] == '<');
    FieldIs(&s, FALSE, want, TRUE);
    s.SSMDAS_col = 5;
    {
	MemHandle m = 0;
	word len;

	CHECK(xDataRecordFieldLock(&s, &m, &len) == NULL);
    }
    /* SSMetaFormatCellText on an entry */
    e = xGetNthEntry(&s, 3);
    {
	MemHandle m = 0;
	word len = 0;
	char *txt = xFormatCellText(&s, e, s.SSMDAS_cellEntry.SSMED_size,
				    &m, &len);

	Expected(want, FALSE);
	CHECK(txt && m && len == strlen(want) && !memcmp(txt, want, len));
	xDataRecordFieldUnlock(&s, m);
    }
    /* an empty cell: none, and its entry unlocked */
    memset(c, 0, 12);
    c[4] = 10;		/* CT_EMPTY */
    AddCell(&s, SSMAEF_ADD_IN_ROW_ORDER, 3, 0, c, 12);
    s.SSMDAS_row = 3;
    s.SSMDAS_col = 0;
    {
	MemHandle m = (MemHandle) 1;
	word len;

	CHECK(xDataRecordFieldLock(&s, &m, &len) == NULL);
	CHECK(s.SSMDAS_cellEntry.SSMED_ptr == NULL);
    }

    /* field names from DAS_FIELD */
    memset(fib, 0, sizeof fib);
    strcpy((char *) fib + 1, "First");
    s.SSMDAS_dataArraySpecifier = DAS_FIELD;
    xAddEntry(&s, SSMETA_ADD_TO_END, sizeof fib, fib);
    fib[0] = 1;
    strcpy((char *) fib + 1, "Second");
    xAddEntry(&s, SSMETA_ADD_TO_END, sizeof fib, fib);
    s.SSMDAS_dataArraySpecifier = DAS_CELL;
    CHECK(xGetNumberOfDataRecords(&s) == 3);
    xResetForDataRecords(&s);
    CHECK(s.SSMDAS_row == 0);
    s.SSMDAS_col = 1;
    FieldIs(&s, TRUE, "Second", FALSE);
    CHECK(s.SSMDAS_dataArraySpecifier == DAS_CELL &&
	  s.SSMDAS_fieldEntry.SSMED_ptr == NULL);

    /* a second scrap: at the end and from a passed position */
    xInitForStorage(&t, vm, 0);
    TextCell(c, "x");
    AddCell(&t, SSMETA_ADD_TO_END, 0, 0, c, 14);
    AddCell(&t, SSMETA_ADD_TO_END, 0, 2, c, 14);
    AddCell(&t, SSMETA_ADD_TO_END, 1, 0, c, 14);
    t.SSMDAS_entryPos = 0;
    AddCell(&t, SSMAEF_ENTRY_POS_PASSED, 0, 1, c, 14);
    CHECK(t.SSMDAS_entryPos == 1);
    t.SSMDAS_entryPos = 1;
    AddCell(&t, SSMAEF_ENTRY_POS_PASSED, 5, 0, c, 14);
    n = Walk(&t, out, FALSE);
    CHECK(n == 5 && out[0] == 0 && out[1] == 1 && out[2] == 2 &&
	  out[3] == 16 && out[4] == 80);

    /* many cells (several huge array blocks) by binary search */
    for (i = 0; i < 300; i++) {
	word r = (word) ((i * 37) % 300);

	AddCell(&t, SSMAEF_ADD_IN_ROW_ORDER, (word) (r + 10), 0, c, 14);
    }
    CHECK(xGetNumEntries(&t) == 305);
    {
	word prev = 0, k = 0;

	for (e = xGetFirstEntry(&t); e; e = xGetNextEntry(&t), k++) {
	    word v = (word) (e->SSME_coordRow * 16 + e->SSME_coordCol);

	    CHECK(!k || v > prev);
	    prev = v;
	}
	CHECK(k == 305);
	xUnlock(&t);
    }
    return s.SSMDAS_hdrBlkVMHan;
}

static void TestRetrieval(VMFileHandle vm, VMBlockHandle hdr)
{
    SSMetaStruc s;
    word out[16];
    int n;

    xInitForRetrieval(&s, vm, hdr);
    CHECK(s.SSMDAS_scrapRows == 3 && s.SSMDAS_scrapCols == 2);
    s.SSMDAS_dataArraySpecifier = DAS_CELL;
    CHECK(xGetNumEntries(&s) == 7);
    n = Walk(&s, out, FALSE);
    CHECK(n == 7 && out[0] == 0 && out[5] == 33 && out[6] == 48);
    s.SSMDAS_dataArraySpecifier = DAS_NAME;
    n = Walk(&s, out, TRUE);
    CHECK(n == 7 && out[0] == 5 && out[6] == 40);
    s.SSMDAS_dataArraySpecifier = DAS_CELL;
    s.SSMDAS_row = 2;
    s.SSMDAS_col = 0;
    FieldIs(&s, FALSE, "xyz", FALSE);
    CHECK(xGetNumberOfDataRecords(&s) == 3);
}

static void TestClipboard(void)
{
    word (*open)(void) = Entry(uiLib, U_OPENCLIPBOARDFILE);
    SSMetaStruc s, p;
    byte c[32];
    word out[8];
    int n;

    CHECK(open() == 0);
    CHECK(xSeeIfScrapPresent(0) == TRUE);	/* TRUE: none */
    CHECK(!xInitForPaste(&p, 0));
    xDoneWithPaste(&p);

    xInitForCutCopy(&s, 0, 0xabcd0012ULL);
    CHECK(s.SSMDAS_vmFileHan != 0);
    AddCell(&s, SSMAEF_ADD_IN_ROW_ORDER, 1, 0, c, TextCell(c, "b"));
    AddCell(&s, SSMAEF_ADD_IN_ROW_ORDER, 0, 0, c, TextCell(c, "a"));
    xSetScrapSize(&s, 2, 1);
    xDoneWithCutCopy(&s);
    CHECK(s.SSMDAS_tferItemHdrVMHan != 0);
    CHECK(xSeeIfScrapPresent(0) == FALSE);
    CHECK(xSeeIfScrapPresent(0x4000) == TRUE);	/* no quick item */

    CHECK(xInitForPaste(&p, 0));
    CHECK(p.SSMDAS_scrapRows == 2 && p.SSMDAS_scrapCols == 1);
    CHECK(p.SSMDAS_hdrBlkVMHan == s.SSMDAS_hdrBlkVMHan);
    CHECK(p.SSMDAS_sourceID == 0xabcd0012ULL);
    p.SSMDAS_dataArraySpecifier = DAS_CELL;
    n = Walk(&p, out, FALSE);
    CHECK(n == 2 && out[0] == 0 && out[1] == 16);
    p.SSMDAS_row = 1;
    FieldIs(&p, FALSE, "b", FALSE);
    xDoneWithPaste(&p);

    /* a header not registered: its name and format */
    xInitForCutCopy(&s, 0, 0);
    xDoneWithCutCopyNoRegister(&s);
    {
	MemHandle mh;
	byte *b = VMLock(s.SSMDAS_vmFileHan, s.SSMDAS_tferItemHdrVMHan, &mh);
	word sz = (word) MemGetInfo(mh, MGIT_SIZE), i;
	Boolean found = FALSE;

	for (i = 0; i + 22 <= sz; i++)
	    if (!memcmp(b + i, "Spreadsheet Scrap V1.0", 23))
		found = TRUE;
	CHECK(found);
	VMUnlock(mh);
    }
    CHECK(xSeeIfScrapPresent(0) == FALSE);	/* the old one still */
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    VMFileHandle vm;
    VMBlockHandle hdr;
    word i;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 10);
    top[sizeof(top) - 10] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	slash[1] = 0;
    } else
	top[0] = 0;
    strcat(top, "SSMETATOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("PRIVDATA", NULL, 0);
    {
        char clip[300];

        /* no clipboard file of an earlier run: the runs share the
         * top, and what one leaves in it must not reach the next */
        snprintf(clip, sizeof(clip), "%s%cPRIVDATA%cClipboard", top, sep,
                 sep);
        (void) ghal_fs_delete(clip);
    }
    Put("SYSTEM/ssmeta.geo", ssmeta_geode, ssmeta_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    lib = GeodeUseLibrary("ssmeta.geo", 0, 0, &e);
    CHECK(lib != 0);
    if (!lib) {
	printf("ssmeta.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    mathLib = GeodeUseLibrary("math.geo", 0, 0, &e);
    uiLib = GeodeUseLibrary("ui.geo", 0, 0, &e);
    CHECK(mathLib && uiLib);
    for (i = 0; i < 19; i++)
	CHECK(Entry(lib, i) == Entry(lib, (word) (E_C_FIRST + i)));
    for (i = 0; i < 7; i++)
	CHECK(Entry(lib, (word) (E_C_GETNUMBEROFDATARECORDS + i)) ==
	      Entry(lib, (word) (E_GETNUMBEROFDATARECORDS + i)));
    CHECK(Entry(lib, E_DONEWITHCUTCOPYNOREGISTER) ==
	  Entry(lib, E_C_DONEWITHCUTCOPYNOREGISTER));
    xInitForStorage = Entry(lib, E_INITFORSTORAGE);
    xInitForRetrieval = Entry(lib, E_INITFORRETRIEVAL);
    xInitForCutCopy = Entry(lib, E_INITFORCUTCOPY);
    xDoneWithCutCopy = Entry(lib, E_DONEWITHCUTCOPY);
    xDoneWithCutCopyNoRegister = Entry(lib, E_DONEWITHCUTCOPYNOREGISTER);
    xInitForPaste = Entry(lib, E_INITFORPASTE);
    xDoneWithPaste = Entry(lib, E_DONEWITHPASTE);
    xSetScrapSize = Entry(lib, E_SETSCRAPSIZE);
    xLocateOrAddEntry = Entry(lib, E_LOCATEORADDENTRY);
    xAddEntry = Entry(lib, E_ADDENTRY);
    xSeeIfScrapPresent = Entry(lib, E_SEEIFSCRAPPRESENT);
    xGetNumEntries = Entry(lib, E_GETNUMENTRIES);
    xGetFirstEntry = Entry(lib, E_GETFIRSTENTRY);
    xGetNextEntry = Entry(lib, E_GETNEXTENTRY);
    xGetEntryByToken = Entry(lib, E_GETENTRYBYTOKEN);
    xGetEntryByCoord = Entry(lib, E_GETENTRYBYCOORD);
    xGetNthEntry = Entry(lib, E_GETNTHENTRY);
    xUnlock = Entry(lib, E_UNLOCK);
    xGetNumberOfDataRecords = Entry(lib, E_GETNUMBEROFDATARECORDS);
    xResetForDataRecords = Entry(lib, E_RESETFORDATARECORDS);
    xFieldNameLock = Entry(lib, E_FIELDNAMELOCK);
    xFieldNameUnlock = Entry(lib, E_FIELDNAMEUNLOCK);
    xDataRecordFieldLock = Entry(lib, E_DATARECORDFIELDLOCK);
    xDataRecordFieldUnlock = Entry(lib, E_DATARECORDFIELDUNLOCK);
    xFormatCellText = Entry(lib, E_FORMATCELLTEXT);
    xFloatInit = Entry(mathLib, M_FLOATINIT);
    xFloatFloatToAscii = Entry(mathLib, M_FLOATFLOATTOASCII);
    xFloatFormatNumber = Entry(mathLib, M_FLOATFORMATNUMBER);
    xFloatInit(FP_DEFAULT_STACK_ELEMENTS, FLOAT_STACK_GROW);

    FileSetStandardPath(SP_TOP);
    FileDelete("SSMETA.VM");
    vm = VMOpen("SSMETA.VM", 0, VMO_CREATE_ONLY, 0);
    CHECK(vm != 0);
    hdr = TestStorage(vm);
    VMSetMapBlock(vm, hdr);
    VMClose(vm, FALSE);
    vm = VMOpen("SSMETA.VM", 0, VMO_OPEN, 0);
    CHECK(vm != 0 && VMGetMapBlock(vm) == hdr);
    CHECK(hdr != 0);
    if (hdr)
	TestRetrieval(vm, hdr);
    VMClose(vm, FALSE);

    TestClipboard();

    printf("%s: %d failure(s)\n", fails ? "FAIL" : "PASS", fails);
    return fails != 0;
}
