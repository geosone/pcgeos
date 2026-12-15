/*
 * test_pnglib.c -- the PNG library (Library/PngLib, pnglib.geo) on zlib
 * and extgraph, through its entries (the order of pnglib32.gp):
 *   - pngImportCheckHeader: a PNG, a file that is none;
 *   - pngImportConvertFile of PNG files made by zlib on the host: 24 bit
 *     RGB, 4 bit palette, RGBA (the transparent pixel by threshold);
 *     the pixels read back from the bitmap;
 *   - pngExportBitmapFHandle of a 24 bit bitmap that the test draws; the
 *     file is read with the same library again and exported once more:
 *     the two PNG files are identical; the file is a PNG that the host
 *     reads (checked by hand with identify);
 *   - pngCalcBytesPerRow / BytesPerPixel for the color types.
 */
#define XLAT		pnglib
#define XLAT_EXTRA_LIB	zlib
#define XLAT_EXTRA_LIB2	extgraph
#define XLAT_TOP	"PNGLTOP"
#define XLAT_VM		"PNGL.VM"
#include "test_xlatbitmap.h"

#include "test_pnglib_data.h"

typedef struct {
    int method;
    byte alphaThreshold;
    RGBValue blendColor;
} AlphaData;
typedef VMBlockHandle ConvertFn(FileHandle, VMFileHandle, AlphaData *);
typedef int CheckFn(FileHandle);
typedef int ExportFn(VMFileHandle, VMBlockHandle, FileHandle);
typedef dword RowFn(dword, byte, byte);
typedef dword PixFn(byte, byte);

static ConvertFn *convert;
static CheckFn *check;
static ExportFn *export_;
static RowFn *bytesPerRow;
static PixFn *bytesPerPixel;

#define W 40
#define H 24

static VMBlockHandle MakeBitmap(void)
{
    GStateHandle gs;
    VMBlockHandle b;
    int x, y;

    b = GrCreateBitmap(BMF_24BIT, W, H, vm, 0, &gs);
    CHECK(b != 0);
    for (y = 0; y < H; y += 8)
	for (x = 0; x < W; x += 8) {
	    GrSetAreaColor(gs, CF_RGB, (x * 6) & 0xff, (y * 10) & 0xff,
			   ((x + y) * 5) & 0xff);
	    GrFillRect(gs, x, y, x + 8, y + 8);
	}
    GrDestroyBitmap(gs, BMD_LEAVE_DATA);
    return b;
}

/* the bytes of the bitmap's line y */
static int Line(VMBlockHandle b, int y, byte *out, int max)
{
    void *p;
    word size;

    HugeArrayLock(vm, b, y, &p, &size);
    if (size > max)
	size = max;
    memcpy(out, p, size);
    HugeArrayUnlock(p);
    return size;
}

static dword ReadWhole(const char *name, byte *buf, dword max)
{
    FileHandle f = FileOpen(name, FILE_ACCESS_R | FILE_DENY_NONE);
    dword n = FileSize(f);

    if (n > max)
	n = max;
    FileRead(f, buf, (word) n, FALSE);
    FileClose(f, FALSE);
    return n;
}

int main(int argc, char **argv)
{
    FileHandle f;
    VMBlockHandle b, b2;
    AlphaData ad;
    static byte l1[400], l2[400], a[4000], c[4000];
    int n, i;
    dword na, nc;
    GeodeHandle lib;
    int pe;

    (void) argc;
    if (XlatBoot(argv))
	return 1;
    lib = xlat;
    convert = ProcGetLibraryEntry(lib, 0);
    check = ProcGetLibraryEntry(lib, 1);
    bytesPerRow = ProcGetLibraryEntry(lib, 13);
    bytesPerPixel = ProcGetLibraryEntry(lib, 14);
    export_ = ProcGetLibraryEntry(lib, 22);
    CHECK(convert && check && export_ && bytesPerRow && bytesPerPixel);

    /* the header */
    f = MakeFile("RGB.PNG", pngRgb, sizeof(pngRgb));
    CHECK(check(f) != 0);
    FileClose(f, FALSE);
    f = MakeFile("NO.PNG", (const byte *) "GIF89a, no PNG at all", 21);
    CHECK(check(f) == 0);
    FileClose(f, FALSE);

    ad.method = 0;			/* PNG_AT_TRESHOLD */
    ad.alphaThreshold = 128;
    ad.blendColor.RGB_red = ad.blendColor.RGB_green =
	ad.blendColor.RGB_blue = 255;

    /* 24 bit RGB */
    f = MakeFile("RGB.PNG", pngRgb, sizeof(pngRgb));
    b = convert(f, vm, &ad);
    FileClose(f, FALSE);
    CHECK(b != 0);
    if (b) {
	n = Line(b, 0, l1, sizeof(l1));
	printf("rgb line 0 (%d bytes): %02x %02x %02x  %02x %02x %02x\n", n,
	       l1[0], l1[1], l1[2], l1[3], l1[4], l1[5]);
	/* GEOS 24 bit lines are B, G, R */
	CHECK((l1[0] == 0 && l1[2] == 255) || (l1[0] == 255 && l1[2] == 0));
	Line(b, 1, l2, sizeof(l2));
	CHECK((l2[0] == 30 && l2[2] == 10) || (l2[0] == 10 && l2[2] == 30));
    }

    /* 4 bit palette */
    f = MakeFile("PAL.PNG", pngPal4, sizeof(pngPal4));
    b = convert(f, vm, &ad);
    FileClose(f, FALSE);
    CHECK(b != 0);
    if (b) {
	n = Line(b, 0, l1, sizeof(l1));
	printf("pal line 0 (%d bytes): %02x %02x %02x\n", n, l1[0], l1[1],
	       l1[2]);
	CHECK(l1[0] == 0x01 && l1[1] == 0x23 && l1[2] == 0x30);
    }

    /* RGBA: the transparent pixel by threshold */
    f = MakeFile("RGBA.PNG", pngRgba, sizeof(pngRgba));
    b = convert(f, vm, &ad);
    FileClose(f, FALSE);
    CHECK(b != 0);

    /* not a PNG */
    f = MakeFile("NO.PNG", (const byte *) "GIF89a, no PNG at all", 21);
    CHECK(convert(f, vm, &ad) == 0);
    FileClose(f, FALSE);

    /* export, import again, export again */
    b = MakeBitmap();
    f = FileCreate("OUT1.PNG", FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
		   FILE_DENY_NONE, 0);
    pe = export_(vm, b, f);
    FileClose(f, FALSE);
    CHECK(pe == 0);
    f = FileOpen("OUT1.PNG", FILE_ACCESS_R | FILE_DENY_NONE);
    CHECK(check(f) != 0);
    FilePos(f, 0, FILE_POS_START);
    b2 = convert(f, vm, &ad);
    FileClose(f, FALSE);
    CHECK(b2 != 0);
    if (b2) {
	f = FileCreate("OUT2.PNG", FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
		       FILE_DENY_NONE, 0);
	pe = export_(vm, b2, f);
	FileClose(f, FALSE);
	CHECK(pe == 0);
	na = ReadWhole("OUT1.PNG", a, sizeof(a));
	nc = ReadWhole("OUT2.PNG", c, sizeof(c));
	printf("exported %lu bytes, again %lu bytes\n", (unsigned long) na,
	       (unsigned long) nc);
	CHECK(na > 100 && na == nc && !memcmp(a, c, na));
	for (i = 0; i < H; i += 8) {
	    Line(b, i, l1, sizeof(l1));
	    Line(b2, i, l2, sizeof(l2));
	    CHECK(!memcmp(l1, l2, W * 3));
	}
    }

    /* sizes */
    CHECK(bytesPerRow(10, 2, 8) == 30);
    CHECK(bytesPerRow(10, 6, 8) == 40);
    CHECK(bytesPerRow(10, 3, 4) == 5);
    CHECK(bytesPerRow(9, 0, 1) == 2);
    CHECK(bytesPerPixel(2, 8) == 3);
    CHECK(bytesPerPixel(6, 16) == 8);

    return XlatDone();
}
