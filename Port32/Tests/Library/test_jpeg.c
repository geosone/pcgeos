/*
 * test_jpeg.c -- the Jpeg translation library (Library/Breadbox/Impex/
 * JPEG, jpeg.lib) on the IJG library (ijgjpeg), the Dib library and
 * impex, through the routines impex calls (TR_GET_FORMAT, TR_IMPORT,
 * TR_EXPORT):
 *   - the format of a file: a JPEG (FFD8 FF), or not;
 *   - the export of a DIB bitmap into a JPEG file (the quality of its
 *     options block): the markers, the size in the frame header, the
 *     padding the export adds, a lower quality making a smaller file;
 *   - the file imported again into a 24 bit bitmap: its size, the colors
 *     of the blocks of the image within what JPEG keeps;
 *   - no options: the default quality;
 *   - a file that is no JPEG.
 */
#define XLAT		jpeg
#define XLAT_EXTRA_LIB	ijgjpeg
#define XLAT_TOP	"JJPEGTOP"
#define XLAT_VM		"JPEG.VM"
#include "test_xlatbitmap.h"

#define W	64
#define H	48
#define BLOCK	16

/* the color (palette index) of the block of the pixel */
static int BlockColor(int x, int y)
{
    return ((x / BLOCK) * 3 + (y / BLOCK) * 5) % 16;
}

/* the transfer item the export takes: a graphics string in the VM file
 * (the asm makes a bitmap of its bounds), the blocks as filled
 * rectangles in the colors of the first 16 palette entries */
static VMChain BlocksChain(void)
{
    VMBlockHandle block = 0;
    GStateHandle gs = GrCreateGString(vm, GST_VMEM, &block);
    int bx, by;

    for (by = 0; by < H / BLOCK; by++)
	for (bx = 0; bx < W / BLOCK; bx++) {
	    GrSetAreaColor(gs, CF_INDEX, BlockColor(bx * BLOCK, by * BLOCK),
			   0, 0);
	    GrFillRect(gs, bx * BLOCK, by * BLOCK, (bx + 1) * BLOCK,
		       (by + 1) * BLOCK);
	}
    GrEndGString(gs);
    GrDestroyGString(gs, 0, GSKT_LEAVE_DATA);
    return VMCHAIN_MAKE_FROM_VM_BLOCK(block);
}

/* the width and height of the frame header (SOF0 or SOF2) of a JPEG */
static int FrameSize(const byte *p, word size, int *w, int *h)
{
    word i = 2;

    while (i + 9 < size) {
	if (p[i] != 0xFF)
	    return 0;
	if (p[i + 1] == 0xC0 || p[i + 1] == 0xC2) {
	    *h = p[i + 5] << 8 | p[i + 6];
	    *w = p[i + 7] << 8 | p[i + 8];
	    return 1;
	}
	i += 2 + (p[i + 2] << 8 | p[i + 3]);
    }
    return 0;
}

static int Near(int a, int b, int tol)
{
    return a - b <= tol && b - a <= tol;
}

/* the color of the pixel (x, y) of a 24 bit huge bitmap */
static void PixelRGB(VMBlockHandle blk, int x, int y, int *rgb)
{
    void *elem;
    word size;
    const byte *p;

    HugeArrayLock(vm, blk, y, &elem, &size);
    p = (const byte *) elem + x * 3;
    rgb[0] = p[0];
    rgb[1] = p[1];
    rgb[2] = p[2];
    HugeArrayUnlock(elem);
}

/* the blocks of a bitmap made of the export of the image: the center of
 * each block has the color of the block, within tol */
static int BadBlocks(VMBlockHandle blk, int tol)
{
    int bx, by, bad = 0;

    for (by = 0; by < H / BLOCK - 1; by++)
	for (bx = 0; bx < W / BLOCK - 1; bx++) {
	    int rgb[3], c = BlockColor(bx * BLOCK, by * BLOCK);

	    PixelRGB(blk, bx * BLOCK + BLOCK / 2, by * BLOCK + BLOCK / 2, rgb);
	    if (!Near(rgb[0], defPal[c * 3], tol) ||
		!Near(rgb[1], defPal[c * 3 + 1], tol) ||
		!Near(rgb[2], defPal[c * 3 + 2], tol)) {
		printf("block %d,%d: %d %d %d, want %d %d %d\n", bx, by,
		       rgb[0], rgb[1], rgb[2], defPal[c * 3],
		       defPal[c * 3 + 1], defPal[c * 3 + 2]);
		bad++;
	    }
	}
    return bad;
}

/* the blocks exported with a quality, the file in outbuf */
static word ExportBlocks(word quality, const char *name, TransError *e)
{
    VMChain chain = BlocksChain();
    FileHandle g = FileCreate(name, FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
				  FILE_DENY_NONE, 0);
    word got;

    *e = ExportTo(g, chain, quality ? &quality : NULL, sizeof(quality));
    got = ReadAll(g, outbuf, sizeof(outbuf));
    FileClose(g, FALSE);
    return got;
}

int main(int argc, char **argv)
{
    static byte hi[65535];
    word n = 99, got, gotHi, gotLo;
    TransError e;
    FileHandle f;
    VMChain chain = 0;
    VMBlockHandle blk;
    int w = 0, h = 0, bad;
    static const byte notJpeg[] = "GIF89a is not a JPEG file at all";
    static const byte shortJpeg[] = { 0xFF, 0xD8 };

    (void) argc;
    if (XlatBoot(argv))
	return 1;

    /* the format */
    memset(inbuf, 0, 32);
    inbuf[0] = 0xFF; inbuf[1] = 0xD8; inbuf[2] = 0xFF; inbuf[3] = 0xE0;
    f = MakeFile("F.JPG", inbuf, 32);
    CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == 0);
    FileClose(f, FALSE);
    NotThisFormat(notJpeg, sizeof(notJpeg));
    f = MakeFile("SHORT.JPG", shortJpeg, sizeof(shortJpeg));
    CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == (word) NO_IDEA_FORMAT);
    FileClose(f, FALSE);

    /* the export: a JPEG file */
    gotHi = ExportBlocks(95, "HI.JPG", &e);
    CHECK(e == TE_NO_ERROR);
    CHECK(gotHi > 200 && outbuf[0] == 0xFF && outbuf[1] == 0xD8);
    CHECK(gotHi > 2 && outbuf[gotHi - 2] == 0xFF && outbuf[gotHi - 1] == 0xD9);
    CHECK(FrameSize(outbuf, gotHi, &w, &h));
    printf("exported %d x %d, %u bytes\n", w, h, gotHi);
    CHECK(w >= W - 4 && w <= W + 2 && h >= H - 4 && h <= H + 2);
    memcpy(hi, outbuf, gotHi);

    /* a lower quality: a smaller file */
    gotLo = ExportBlocks(10, "LO.JPG", &e);
    CHECK(e == TE_NO_ERROR);
    CHECK(gotLo > 100 && gotLo < gotHi);

    /* no options: the default (75) */
    got = ExportBlocks(0, "DEF.JPG", &e);
    CHECK(e == TE_NO_ERROR);
    CHECK(got > gotLo && got < gotHi);

    /* the import of the file: a 24 bit bitmap */
    f = MakeFile("IMP.JPG", hi, gotHi);
    CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == 0);
    FilePos(f, 0, FILE_POS_START);
    e = ImportFile(f, &chain);
    CHECK(e == TE_NO_ERROR);
    blk = VMCHAIN_GET_VM_BLOCK(chain);
    CHECK(blk != 0);
    if (e == TE_NO_ERROR && blk) {
	LockDir(blk);
	CHECK((hdrOf.CB_simple.B_type & BMT_FORMAT) == BMF_24BIT);
	CHECK(hdrOf.CB_simple.B_width == w && hdrOf.CB_simple.B_height == h);
	bad = BadBlocks(blk, 48);
	if (bad)
	    printf("%d bad blocks\n", bad);
	CHECK(!bad);
	VMFreeVMChain(vm, chain);
    }
    FileClose(f, FALSE);

    /* the lower quality file imports too */
    got = ExportBlocks(10, "LO2.JPG", &e);
    f = MakeFile("IMP2.JPG", outbuf, got);
    chain = 0;
    CHECK(ImportFile(f, &chain) == TE_NO_ERROR);
    if (VMCHAIN_GET_VM_BLOCK(chain))
	VMFreeVMChain(vm, chain);
    FileClose(f, FALSE);

    /* a file with the start of a JPEG and a body that is none: the error
     * exit of the IJG library returns into the import, which gives an
     * error, and the library goes on */
    memset(inbuf, 0xFF, 100);
    inbuf[0] = 0xFF; inbuf[1] = 0xD8; inbuf[2] = 0xFF; inbuf[3] = 0x00;
    f = MakeFile("CUT.JPG", inbuf, 100);
    chain = 0;
    e = ImportFile(f, &chain);
    CHECK(e == TE_IMPORT_ERROR);
    FileClose(f, FALSE);
    f = MakeFile("IMP3.JPG", hi, gotHi);
    chain = 0;
    CHECK(ImportFile(f, &chain) == TE_NO_ERROR);
    if (VMCHAIN_GET_VM_BLOCK(chain))
	VMFreeVMChain(vm, chain);
    FileClose(f, FALSE);

    return XlatDone();
}
