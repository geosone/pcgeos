/*
 * test_wmf.c -- the Windows metafile library (Library/Trans/Graphics/Vector/
 * Wmf, wmf.lib) through the routine impex calls (the entry 0, the
 * MetafileImportRoutine of ImpexImportFromMetafile).  The metafiles are
 * built here byte by byte from the file format (the header, the optional
 * Aldus placeable header, records of size in words, function and
 * parameters in reverse order), and the graphics string that comes out is
 * walked element by element (GrGetGStringElement and GSSPT_SKIP_1) and
 * compared with the bytes of the elements as the format of a graphics
 * string has them (CInclude/gstring.h), written down here, not read from
 * the library:
 *   - an empty metafile with the standard and with the Aldus header (the
 *     key in either order of its words): the default device context (the
 *     pen at (0,0), the font URW Roman 12) and the end of the string;
 *     what comes after the EOF record is not read;
 *   - brushes (solid, hatched), a pen, SelectObject and DeleteObject: the
 *     slot of a deleted object is the next one made, a pattern brush is
 *     not made but counts; the text color; Ellipse (filled and drawn);
 *     SaveDC and RestoreDC (which has a parameter: the records after it
 *     are read right); Polygon with an opaque and a transparent
 *     background, over a solid and a hatched area pattern (the string's
 *     gstate does not keep the pattern: never a fill of the background
 *     behind a hatch, as in the 16-bit kernel), with a dashed line (its
 *     outline in the background color first); the comment escape (and
 *     another escape that
 *     draws nothing); records that are skipped (MoveTo, LineTo, Rectangle,
 *     SetMapMode, TextOut) and the one after them;
 *   - a polygon of 1000 points;
 *   - what is refused, each with no string made: a file with no header, a
 *     file with no EOF record, a record that is cut off, an opcode that is
 *     none, a record of fewer than 3 words, an object that is not there,
 *     a deleted one, one past the number of objects of the header, an
 *     escape with a wrong count, a polygon with more points than the
 *     record, a record shorter than its parameters, a text file; the
 *     library goes on after each.
 */
#define XLAT		wmf
#define XLAT_TOP	"WMFXTOP"
#define XLAT_VM		"WMFX.VM"
#include <stdarg.h>
#include "test_xlatbitmap.h"

/* the metafile being made */
static byte mf[16384];
static word mfLen;

static void PutB(byte b) { mf[mfLen++] = b; }
static void PutW(word w) { PutB((byte) w); PutB((byte) (w >> 8)); }
static void PutD(dword d) { PutW((word) d); PutW((word) (d >> 16)); }

/* the file header; aldus 1: the placeable header with the key
 * 0x9ac6cdd7 (bytes d7 cd c6 9a), 2: the words of the key the other way */
static void Header(int aldus, word numObjects)
{
    mfLen = 0;
    if (aldus) {
	if (aldus == 1) {
	    PutW(0xcdd7); PutW(0x9ac6);
	} else {
	    PutW(0x9ac6); PutW(0xcdd7);
	}
	PutW(0);			/* hmf */
	PutW(0); PutW(0); PutW(320); PutW(200);	/* the bounding box */
	PutW(1440);			/* units per inch */
	PutD(0);			/* reserved */
	PutW(0);			/* checksum */
    }
    PutW(1);				/* metafile type: in memory */
    PutW(9);				/* the size of the header, words */
    PutW(0x300);			/* Windows version */
    PutD(0);				/* the size of the file: not read */
    PutW(numObjects);
    PutD(0);				/* the largest record */
    PutW(0);				/* parameters: not used */
}

/* a record: the function and n words of parameters */
static void Rec(word fn, int n, ...)
{
    va_list ap;
    int i;

    PutD(3 + n);
    PutW(fn);
    va_start(ap, n);
    for (i = 0; i < n; i++)
	PutW((word) va_arg(ap, int));
    va_end(ap);
}

/* the Windows values the metafile has */
#define WMF_TRANSPARENT	1
#define WMF_BS_PATTERN	3

#define WR_EOF		0x0000
#define WR_SAVEDC	0x001e
#define WR_SETBKMODE	0x0102
#define WR_SETMAPMODE	0x0103
#define WR_RESTOREDC	0x0127
#define WR_SELECTOBJECT	0x012d
#define WR_DELETEOBJECT	0x01f0
#define WR_SETBKCOLOR	0x0201
#define WR_SETTEXTCOLOR	0x0209
#define WR_LINETO	0x0213
#define WR_MOVETO	0x0214
#define WR_CREATEPEN	0x02fa
#define WR_CREATEBRUSH	0x02fc
#define WR_POLYGON	0x0324
#define WR_ELLIPSE	0x0418
#define WR_RECTANGLE	0x041b
#define WR_TEXTOUT	0x0521
#define WR_ESCAPE	0x0626

/* an escape: the number, the count and the data (to a word) */
static void Escape(word num, const char *data, word count)
{
    word i;

    PutD(3 + 2 + (count + 1) / 2);
    PutW(WR_ESCAPE);
    PutW(num);
    PutW(count);
    for (i = 0; i < count; i++)
	PutB((byte) data[i]);
    if (count & 1)
	PutB(0);
}

/* the polygon of the points (x, y) pairs */
static void Polygon(int n, const sword *xy)
{
    int i;

    PutD(3 + 1 + 2 * n);
    PutW(WR_POLYGON);
    PutW(n);
    for (i = 0; i < 2 * n; i++)
	PutW((word) xy[i]);
}

static const sword tri[] = { 10, 10, 60, 10, 35, 50 };

static VMChain ImportMf(FileHandle f, TransError *e)
{
    MetafileImportRoutine *r = (MetafileImportRoutine *)
	ProcGetLibraryEntry(xlat, 0);
    VMChain chain = 0;
    MemHandle msg = 0;

    *e = r(f, vm, NULL, &chain, &msg);
    CHECK(msg == 0);
    return chain;
}

/* the elements of the graphics string of a chain */
#define MAXEL	48
static struct {
    byte op;
    word len;
    byte b[40];
} got[MAXEL];
static int nGot;
static GStateHandle plain;

static void Walk(VMChain chain)
{
    GStateHandle ld = GrLoadGString(vm, GST_VMEM, VMCHAIN_GET_VM_BLOCK(chain));
    byte buf[4100];
    word n;
    GStringElement op;

    nGot = 0;
    for (;;) {
	op = GrGetGStringElement(plain, ld, sizeof(buf), buf, &n);
	if (nGot < MAXEL) {
	    got[nGot].op = (byte) op;
	    got[nGot].len = n;
	    memcpy(got[nGot].b, buf, n < sizeof(got[0].b) ? n
						 : sizeof(got[0].b));
	}
	nGot++;
	if (op == GR_END_GSTRING || nGot >= 200)
	    break;
	GrSetGStringPos(ld, GSSPT_SKIP_1, 0);
    }
    GrDestroyGString(ld, 0, GSKT_KILL_DATA);
}

/* the element i is these bytes */
static int expectFails;
static void El(int i, const byte *e, word n)
{
    word k;
    int bad = i >= nGot || i >= MAXEL || got[i].len != n ||
	      memcmp(got[i].b, e, n < sizeof(got[0].b) ? n : sizeof(got[0].b));

    if (bad) {
	expectFails++;
	printf("element %d: expected %u bytes:", i, n);
	for (k = 0; k < n && k < 24; k++)
	    printf(" %02x", e[k]);
	if (i < nGot && i < MAXEL) {
	    printf("; got %u bytes:", got[i].len);
	    for (k = 0; k < got[i].len && k < 24; k++)
		printf(" %02x", got[i].b[k]);
	}
	printf("\n");
    }
    CHECK(!bad);
}
#define EL(i, ...) \
    do { static const byte e_[] = { __VA_ARGS__ }; El(i, e_, sizeof(e_)); } \
    while (0)

#define W16(w)	(byte) (w), (byte) ((w) >> 8)
#define P(x, y)	W16(x), W16(y)
#define TRI_BYTES P(10, 10), P(60, 10), P(35, 50)

/* what a metafile with no drawing has: the default device context */
#define EL_DEFAULT(i) \
    EL(i, GR_MOVE_TO, 0, 0, 0, 0); \
    EL((i) + 1, GR_SET_FONT, 0, 12, 0, 0x00, 0x10)

static void Defaults(int aldus)
{
    FileHandle f;
    VMChain chain;
    TransError e;

    Header(aldus, 0);
    Rec(WR_EOF, 0);
    PutW(0x1234); PutW(0x5678); PutW(0x9abc);	/* behind the EOF: not read */
    f = MakeFile("E.WMF", mf, mfLen);
    chain = ImportMf(f, &e);
    printf("aldus %d: %d, chain %lx\n", aldus, (int) e,
	   (unsigned long) chain);
    CHECK(e == TE_NO_ERROR && VMCHAIN_GET_VM_BLOCK(chain) != 0);
    if (e == TE_NO_ERROR) {
	Walk(chain);
	CHECK(nGot == 3);
	EL_DEFAULT(0);
	EL(2, GR_END_GSTRING);
    }
    FileClose(f, FALSE);
}

/* a metafile that is refused: the error, no string */
static void Refused(const char *what, TransError want)
{
    FileHandle f = MakeFile("R.WMF", mf, mfLen);
    VMChain chain = 0;
    TransError e;

    chain = ImportMf(f, &e);
    printf("%s: %d\n", what, (int) e);
    CHECK(e == want);
    CHECK(chain == 0);
    FileClose(f, FALSE);
}

int main(int argc, char **argv)
{
    FileHandle f;
    VMChain chain;
    TransError e;
    sword big[2000];
    int i;

    (void) argc;
    if (XlatBoot(argv))
	return 1;
    plain = GrCreateState(0);

    /* the default device context, two kinds of header */
    Defaults(0);
    Defaults(1);
    Defaults(2);

    /* the drawing */
    Header(0, 4);
    /* brush 0: solid, red 255, green 128, blue 0 (the COLORREF 0x000080ff) */
    Rec(WR_CREATEBRUSH, 4, 0, 0x80ff, 0x0000, 0);
    /* pen 1: dashed, width 3, blue 255 (0x00ff0000) */
    Rec(WR_CREATEPEN, 5, 1, 3, 0, 0x0000, 0x00ff);
    /* brush 2: hatched, vertical */
    Rec(WR_CREATEBRUSH, 4, 2, 0, 0, 1);
    Rec(WR_SELECTOBJECT, 1, 0);
    Rec(WR_SELECTOBJECT, 1, 1);
    Rec(WR_SETTEXTCOLOR, 2, 0x0201, 0x0003);	/* red 1, green 2, blue 3 */
    Rec(WR_ELLIPSE, 4, 220, 110, 20, 10);	/* bottom, right, top, left */
    Rec(WR_SAVEDC, 0);
    Polygon(3, tri);
    Rec(WR_RESTOREDC, 1, 0xffff);
    Rec(WR_MOVETO, 2, 7, 5);
    Rec(WR_LINETO, 2, 70, 50);
    Rec(WR_RECTANGLE, 4, 5, 6, 7, 8);
    Rec(WR_SETMAPMODE, 1, 8);
    Rec(WR_TEXTOUT, 5, 3, 0x4241, 0x0043, 40, 30);
    Rec(WR_SELECTOBJECT, 1, 2);
    Rec(WR_SETBKCOLOR, 2, 0x0809, 0x0007);	/* red 9, green 8, blue 7 */
    Polygon(3, tri);
    Rec(WR_SETBKMODE, 1, WMF_TRANSPARENT);
    Polygon(3, tri);
    Escape(0x000f, "hello", 5);
    Escape(0x0001, "x", 1);
    Rec(WR_DELETEOBJECT, 1, 1);
    Rec(WR_CREATEPEN, 5, 2, 5, 0, 0x0707, 0x0007);	/* dotted, width 5 */
    Rec(WR_SELECTOBJECT, 1, 1);
    Rec(WR_CREATEBRUSH, 4, WMF_BS_PATTERN, 0, 0, 0);	/* not made: counts */
    Rec(WR_CREATEPEN, 5, 7, 2, 0, 0x0000, 0x0000);	/* style 7: solid */
    Rec(WR_SELECTOBJECT, 1, 3);
    Rec(WR_EOF, 0);
    f = MakeFile("D.WMF", mf, mfLen);
    chain = ImportMf(f, &e);
    printf("drawing: %d, chain %lx\n", (int) e, (unsigned long) chain);
    CHECK(e == TE_NO_ERROR && VMCHAIN_GET_VM_BLOCK(chain) != 0);
    if (e == TE_NO_ERROR) {
	int k = 0;

	Walk(chain);
	printf("drawing: %d elements\n", nGot);
	EL_DEFAULT(0); k = 2;
	/* select 0: the brush, solid */
	EL(k++, GR_SET_AREA_PATTERN, PT_SOLID, 0);
	EL(k++, GR_SET_AREA_ATTR, CF_RGB, 255, 128, 0, SDM_100, CMT_DITHER);
	/* select 1: the pen, dashed, 3 wide */
	EL(k++, GR_SET_LINE_ATTR, CF_RGB, 0, 0, 255, SDM_100, CMT_DITHER,
	   LE_BUTTCAP, LJ_MITERED, LS_DASHED, 0, 0, 3, 0);
	/* the text color: red, green and blue in their places */
	EL(k++, GR_SET_TEXT_COLOR, 1, 2, 3);
	/* the ellipse: left, top, right, bottom */
	EL(k++, GR_FILL_ELLIPSE, P(10, 20), P(110, 220));
	EL(k++, GR_DRAW_ELLIPSE, P(10, 20), P(110, 220));
	EL(k++, GR_SAVE_STATE);
	/* the polygon: a solid area, an opaque white background, a dashed
	 * line: filled, outlined in the background color, outlined */
	EL(k++, GR_FILL_POLYGON, 3, 0, ODD_EVEN, TRI_BYTES);
	EL(k++, GR_SAVE_STATE);
	EL(k++, GR_SET_LINE_COLOR, 255, 255, 255);
	EL(k++, GR_DRAW_POLYGON, 3, 0, TRI_BYTES);
	EL(k++, GR_RESTORE_STATE);
	EL(k++, GR_DRAW_POLYGON, 3, 0, TRI_BYTES);
	/* RestoreDC and the records after the skipped ones are read right */
	EL(k++, GR_RESTORE_STATE);
	/* select 2: the hatch */
	EL(k++, GR_SET_AREA_PATTERN, PT_SYSTEM_HATCH, SDM_VERTICAL);
	/* a hatch and an opaque background: the gstate of a graphics string
	 * does not keep the pattern (GrGetAreaPattern is the default one, as
	 * in the 16-bit kernel), so the background is not filled first */
	EL(k++, GR_FILL_POLYGON, 3, 0, ODD_EVEN, TRI_BYTES);
	EL(k++, GR_SAVE_STATE);
	EL(k++, GR_SET_LINE_COLOR, 9, 8, 7);
	EL(k++, GR_DRAW_POLYGON, 3, 0, TRI_BYTES);
	EL(k++, GR_RESTORE_STATE);
	EL(k++, GR_DRAW_POLYGON, 3, 0, TRI_BYTES);
	/* a transparent background: no fill behind the hatch */
	EL(k++, GR_FILL_POLYGON, 3, 0, ODD_EVEN, TRI_BYTES);
	EL(k++, GR_SAVE_STATE);
	EL(k++, GR_SET_LINE_COLOR, 9, 8, 7);
	EL(k++, GR_DRAW_POLYGON, 3, 0, TRI_BYTES);
	EL(k++, GR_RESTORE_STATE);
	EL(k++, GR_DRAW_POLYGON, 3, 0, TRI_BYTES);
	/* the comment, not the other escape */
	EL(k++, GR_COMMENT, 5, 0, 'h', 'e', 'l', 'l', 'o');
	/* slot 1 is the new pen: dotted, 5 wide, 7 7 7 */
	EL(k++, GR_SET_LINE_ATTR, CF_RGB, 7, 7, 7, SDM_100, CMT_DITHER,
	   LE_BUTTCAP, LJ_MITERED, LS_DOTTED, 0, 0, 5, 0);
	/* the pattern brush is not made, the next pen is object 3 */
	EL(k++, GR_SET_LINE_ATTR, CF_RGB, 0, 0, 0, SDM_100, CMT_DITHER,
	   LE_BUTTCAP, LJ_MITERED, LS_SOLID, 0, 0, 2, 0);
	EL(k++, GR_END_GSTRING);
	CHECK(nGot == k);
	if (nGot != k)
	    printf("drawing: %d elements, expected %d\n", nGot, k);
    }
    FileClose(f, FALSE);

    /* a polygon of 1000 points */
    for (i = 0; i < 1000; i++) {
	big[2 * i] = (sword) (i * 3);
	big[2 * i + 1] = (sword) (i % 200);
    }
    Header(0, 0);
    Polygon(1000, big);
    Rec(WR_EOF, 0);
    f = MakeFile("B.WMF", mf, mfLen);
    chain = ImportMf(f, &e);
    CHECK(e == TE_NO_ERROR && VMCHAIN_GET_VM_BLOCK(chain) != 0);
    if (e == TE_NO_ERROR) {
	Walk(chain);
	/* the white background of the line style is solid: fill, outline */
	printf("polygon of 1000 points: %d elements\n", nGot);
	CHECK(nGot == 5);
	CHECK(got[2].op == GR_FILL_POLYGON && got[2].len == 4 + 4000);
	CHECK(got[2].b[1] == (1000 & 255) && got[2].b[2] == (1000 >> 8));
	CHECK(got[3].op == GR_DRAW_POLYGON && got[3].len == 3 + 4000);
    }
    FileClose(f, FALSE);

    /* what is refused */
    mfLen = 0;
    Refused("an empty file", TE_FILE_READ);
    Header(0, 0);
    Refused("no records, no EOF", TE_FILE_READ);
    Header(0, 0);
    Rec(WR_SAVEDC, 0);
    Refused("no EOF record", TE_FILE_READ);
    Header(0, 0);
    Rec(WR_ELLIPSE, 4, 220, 110, 20, 10);
    mfLen -= 4;
    Refused("a record cut off", TE_FILE_READ);
    Header(0, 0);
    Rec(0x1234, 0);
    Refused("an opcode that is none", TE_INVALID_FORMAT);
    Header(0, 0);
    PutD(2);
    PutW(WR_SAVEDC);
    Refused("a record of 2 words", TE_INVALID_FORMAT);
    Header(0, 4);
    Rec(WR_SELECTOBJECT, 1, 1);
    Rec(WR_EOF, 0);
    Refused("an object not made", TE_INVALID_FORMAT);
    Header(0, 4);
    Rec(WR_CREATEPEN, 5, 0, 1, 0, 0, 0);
    Rec(WR_SELECTOBJECT, 1, 4);
    Rec(WR_EOF, 0);
    Refused("an object past the number of objects", TE_INVALID_FORMAT);
    Header(0, 4);
    Rec(WR_CREATEPEN, 5, 0, 1, 0, 0, 0);
    Rec(WR_DELETEOBJECT, 1, 0);
    Rec(WR_SELECTOBJECT, 1, 0);
    Rec(WR_EOF, 0);
    Refused("a deleted object", TE_INVALID_FORMAT);
    Header(0, 0);
    PutD(3 + 2 + 2);
    PutW(WR_ESCAPE);
    PutW(0x000f);
    PutW(9);			/* nine bytes in a record of four */
    PutD(0);
    Rec(WR_EOF, 0);
    Refused("an escape with a wrong count", TE_INVALID_FORMAT);
    Header(0, 0);
    PutD(3 + 1 + 4);
    PutW(WR_POLYGON);
    PutW(100);			/* a hundred points in a record of two */
    PutD(0); PutD(0);
    Rec(WR_EOF, 0);
    Refused("a polygon with more points than the record", TE_INVALID_FORMAT);
    Header(0, 0);
    Rec(WR_ELLIPSE, 2, 1, 2);
    Rec(WR_EOF, 0);
    Refused("a record shorter than its parameters", TE_INVALID_FORMAT);
    {
	static const char text[] =
	    "this is just some text, not a metafile of any kind at all\n";

	memcpy(mf, text, sizeof(text) - 1);
	mfLen = sizeof(text) - 1;
	f = MakeFile("T.WMF", mf, mfLen);
	chain = ImportMf(f, &e);
	printf("a text file: %d\n", (int) e);
	CHECK(e != TE_NO_ERROR && chain == 0);
	FileClose(f, FALSE);
    }

    /* and the library goes on */
    Defaults(1);

    GrDestroyState(plain);
    return XlatDone();
}
