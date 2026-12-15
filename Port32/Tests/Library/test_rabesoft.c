/*
 * test_rabesoft.c -- the RabeSoft tool libraries (bmptools, rsftool) and
 * icmtool, called through their entries (ProcGetLibraryEntry, the order
 * of the 32.gp files) in a booted kernel with the memory video driver:
 *   - icmtool: RGB to HSV (8 bit values) for the primary colors, grey,
 *     black, and the way back (within the rounding);
 *   - rsftool: the path routines (DropBackslash, MakeParentPath,
 *     AddPathElement) and the comparison of protocol and release numbers;
 *   - bmptools: an 8 bit bitmap made without a GState
 *     (BTCreateOffscreenBitmap), its lines written through
 *     BTBitmapLock / Next, read back; the flips, the 180 degree rotation,
 *     the clip.
 */
#define XLAT		bmptools
#define XLAT_EXTRA_LIB	rsftool
#define XLAT_EXTRA_LIB2	icmtool
#define XLAT_TOP	"RABESTOP"
#define XLAT_VM		"RABESOFT.VM"
#include "test_xlatbitmap.h"

typedef struct { byte rt, gn, bl; } PaletteEntry;

typedef struct {
    VMFileHandle file;
    VMBlockHandle handle;
    byte *linePtr;
    byte *unlockPtr;
    word lineLen, numLines, curLine, linesLeft, linesLocked;
    Boolean needDirty;
} BitmapAccessRecord;

enum { CRP_SAME, CRP_OLDER, CRP_NEWER };

/* the entries (the order of the .gp files) */
enum { I_GETHSV = 6, I_GETRGB = 7 };
enum { R_COMPPROTO = 9, R_COMPRELEASE = 10, R_DROPBS = 13, R_PARENT = 14,
       R_ADDELEM = 15 };
enum { B_CREATE = 0, B_LOCK = 6, B_UNLOCK = 7, B_NEXT = 9, B_CLIP = 11,
       B_FLIPH = 35, B_FLIPV = 34, B_ROT180 = 36 };

#define W	16
#define H	8

static void HSV(GeodeHandle lib, int r, int g, int b, word *h, word *s,
		word *v)
{
    void (_pascal *get)(word *, word *, word *, PaletteEntry) =
	ProcGetLibraryEntry(lib, I_GETHSV);
    PaletteEntry c;

    c.rt = (byte) r;
    c.gn = (byte) g;
    c.bl = (byte) b;
    get(h, s, v, c);
}

static void TestIcm(void)
{
    GeodeLoadError e;
    GeodeHandle lib;
    void (_pascal *rgb)(PaletteEntry *, word, word, word);
    word h, s, v;
    int i;
    static const byte colors[][3] = {
	{ 255, 0, 0 }, { 0, 255, 0 }, { 0, 0, 255 }, { 255, 255, 0 },
	{ 128, 128, 128 }, { 0, 0, 0 }, { 255, 255, 255 }, { 200, 100, 50 }
    };

    FileSetStandardPath(SP_SYSTEM);
    lib = GeodeUseLibrary("icmtool.geo", 0, 0, &e);
    FileSetStandardPath(SP_TOP);
    CHECK(lib != 0);
    if (!lib)
	return;
    rgb = ProcGetLibraryEntry(lib, I_GETRGB);
    HSV(lib, 255, 0, 0, &h, &s, &v);
    CHECK(h == 0 && s == 255 && v == 255);
    HSV(lib, 0, 255, 0, &h, &s, &v);
    CHECK(h >= 84 && h <= 86 && s == 255 && v == 255);	/* 120 degrees */
    HSV(lib, 0, 0, 255, &h, &s, &v);
    CHECK(h >= 169 && h <= 171 && s == 255 && v == 255);	/* 240 */
    HSV(lib, 128, 128, 128, &h, &s, &v);
    CHECK(s == 0 && v == 128);
    HSV(lib, 0, 0, 0, &h, &s, &v);
    CHECK(s == 0 && v == 0);
    /* and back, within the rounding of 8 bit values */
    for (i = 0; i < (int) (sizeof(colors) / sizeof(colors[0])); i++) {
	PaletteEntry c;

	HSV(lib, colors[i][0], colors[i][1], colors[i][2], &h, &s, &v);
	rgb(&c, h, s, v);
	if (abs(c.rt - colors[i][0]) > 4 || abs(c.gn - colors[i][1]) > 4 ||
	    abs(c.bl - colors[i][2]) > 4)
	    printf("color %d: %d %d %d -> hsv %u %u %u -> %d %d %d\n", i,
		   colors[i][0], colors[i][1], colors[i][2], h, s, v, c.rt,
		   c.gn, c.bl);
	CHECK(abs(c.rt - colors[i][0]) <= 4 && abs(c.gn - colors[i][1]) <= 4 &&
	      abs(c.bl - colors[i][2]) <= 4);
    }
    GeodeFreeLibrary(lib);
}

static void TestRsf(void)
{
    GeodeLoadError e;
    GeodeHandle lib;
    int (_pascal *cmpProto)(ProtocolNumber, ProtocolNumber);
    int (_pascal *cmpRel)(ReleaseNumber, ReleaseNumber);
    int (_pascal *drop)(char *, Boolean);
    Boolean (_pascal *parent)(char *, Boolean);
    int (_pascal *add)(char *, char *);
    ProtocolNumber a = { 2, 1 }, b = { 2, 1 };
    ReleaseNumber ra = { 1, 2, 3, 4 }, rb = { 1, 2, 3, 4 };
    char path[80];

    FileSetStandardPath(SP_SYSTEM);
    lib = GeodeUseLibrary("rsftool.geo", 0, 0, &e);
    FileSetStandardPath(SP_TOP);
    CHECK(lib != 0);
    if (!lib)
	return;
    cmpProto = ProcGetLibraryEntry(lib, R_COMPPROTO);
    cmpRel = ProcGetLibraryEntry(lib, R_COMPRELEASE);
    drop = ProcGetLibraryEntry(lib, R_DROPBS);
    parent = ProcGetLibraryEntry(lib, R_PARENT);
    add = ProcGetLibraryEntry(lib, R_ADDELEM);

    CHECK(cmpProto(a, b) == CRP_SAME);
    b.PN_minor = 2;
    CHECK(cmpProto(a, b) == CRP_OLDER && cmpProto(b, a) == CRP_NEWER);
    b.PN_major = 1;
    CHECK(cmpProto(a, b) == CRP_NEWER);
    CHECK(cmpRel(ra, rb) == CRP_SAME);
    rb.RN_change++;
    CHECK(cmpRel(ra, rb) == CRP_OLDER && cmpRel(rb, ra) == CRP_NEWER);

    strcpy(path, "C:\\DIR\\");
    CHECK(drop(path, FALSE) == 6 && !strcmp(path, "C:\\DIR"));
    CHECK(drop(path, FALSE) == 6 && !strcmp(path, "C:\\DIR"));
    strcpy(path, "A/B/");
    CHECK(drop(path, FALSE) == 4 && !strcmp(path, "A/B/"));
    CHECK(drop(path, TRUE) == 3 && !strcmp(path, "A/B"));
    path[0] = 0;
    CHECK(drop(path, TRUE) == 0);

    strcpy(path, "C:\\A\\B\\C");
    CHECK(!parent(path, FALSE) && !strcmp(path, "C:\\A\\B"));
    CHECK(!parent(path, FALSE) && !strcmp(path, "C:\\A"));
    strcpy(path, "PAUL\\");
    CHECK(!parent(path, FALSE) && !strcmp(path, ""));
    CHECK(parent(path, FALSE));
    strcpy(path, "X/Y");
    CHECK(!parent(path, TRUE) && !strcmp(path, "X"));

    strcpy(path, "C:\\A");
    CHECK(add(path, "B") == 4 && !strcmp(path, "C:\\A\\B"));
    CHECK(add(path, "FILE.TXT") == 6 && !strcmp(path, "C:\\A\\B\\FILE.TXT"));
    path[0] = 0;
    CHECK(add(path, "TOP") == 0 && !strcmp(path, "TOP"));
    GeodeFreeLibrary(lib);
}

/* the pixel (x, y) of the pattern, the bitmap's 8 bit values */
static byte Pat(int x, int y)
{
    return (byte) (y * 16 + x);
}

static byte PixelAt(VMBlockHandle blk, int x, int y)
{
    BitmapAccessRecord rec;
    void *(_pascal *lock)(VMFileHandle, VMBlockHandle, BitmapAccessRecord *,
			  word) = ProcGetLibraryEntry(xlat, B_LOCK);
    void (_pascal *unlock)(BitmapAccessRecord *, Boolean) =
	ProcGetLibraryEntry(xlat, B_UNLOCK);
    byte *p = lock(vm, blk, &rec, (word) y), v = 0;

    CHECK(p != NULL);
    if (p) {
	v = p[x];
	unlock(&rec, FALSE);
    }
    return v;
}

/* the bitmap blk's pixel (x, y) is the pattern's (sx(x), sy(y)) */
static int BadMapped(VMBlockHandle blk, int flipH, int flipV)
{
    int x, y, bad = 0;

    for (y = 0; y < H; y++)
	for (x = 0; x < W; x++)
	    if (PixelAt(blk, x, y) !=
		Pat(flipH ? W - 1 - x : x, flipV ? H - 1 - y : y))
		bad++;
    return bad;
}

static void TestBmp(void)
{
    VMBlockHandle (_pascal *create)(VMFileHandle, BMFormat, word, word,
				    PaletteEntry *) =
	ProcGetLibraryEntry(xlat, B_CREATE);
    void *(_pascal *lock)(VMFileHandle, VMBlockHandle, BitmapAccessRecord *,
			  word) = ProcGetLibraryEntry(xlat, B_LOCK);
    void *(_pascal *next)(BitmapAccessRecord *, Boolean) =
	ProcGetLibraryEntry(xlat, B_NEXT);
    void (_pascal *unlock)(BitmapAccessRecord *, Boolean) =
	ProcGetLibraryEntry(xlat, B_UNLOCK);
    VMBlockHandle (_pascal *flipH)(VMFileHandle, VMBlockHandle, VMFileHandle,
				   optr) = ProcGetLibraryEntry(xlat, B_FLIPH);
    VMBlockHandle (_pascal *flipV)(VMFileHandle, VMBlockHandle, VMFileHandle,
				   optr) = ProcGetLibraryEntry(xlat, B_FLIPV);
    VMBlockHandle (_pascal *rot180)(VMFileHandle, VMBlockHandle, VMFileHandle,
				    optr) = ProcGetLibraryEntry(xlat, B_ROT180);
    VMBlockHandle (_pascal *clip)(VMFileHandle, VMBlockHandle, VMFileHandle,
				  int, int, int, int) =
	ProcGetLibraryEntry(xlat, B_CLIP);
    static PaletteEntry pal[256];
    BitmapAccessRecord rec;
    VMBlockHandle blk, f;
    byte *line;
    int x, y;

    memset(pal, 0, sizeof(pal));
    blk = create(vm, BMF_8BIT, W, H, pal);
    CHECK(blk != 0);
    if (!blk)
	return;
    line = lock(vm, blk, &rec, 0);
    CHECK(line != NULL && rec.numLines == H && rec.lineLen >= W);
    for (y = 0; line && y < H; y++) {
	for (x = 0; x < W; x++)
	    line[x] = Pat(x, y);
	line = next(&rec, TRUE);
    }
    unlock(&rec, TRUE);
    CHECK(BadMapped(blk, 0, 0) == 0);

    f = flipH(vm, blk, vm, 0);
    CHECK(f != 0 && f != blk);
    if (f)
	CHECK(BadMapped(f, 1, 0) == 0);
    f = flipV(vm, blk, vm, 0);
    CHECK(f != 0);
    if (f)
	CHECK(BadMapped(f, 0, 1) == 0);
    f = rot180(vm, blk, vm, 0);
    CHECK(f != 0);
    if (f)
	CHECK(BadMapped(f, 1, 1) == 0);
    /* a clip: the pixels 4..11, the lines 2..5 (inclusive) */
    f = clip(vm, blk, vm, 4, 2, 11, 5);
    CHECK(f != 0);
    if (f) {
	for (y = 0; y < 4; y++)
	    for (x = 0; x < 8; x++)
		CHECK(PixelAt(f, x, y) == Pat(x + 4, y + 2));
    }
}

int main(int argc, char **argv)
{
    (void) argc;
    if (XlatBoot(argv))
	return 1;
    TestIcm();
    TestRsf();
    TestBmp();
    return XlatDone();
}
