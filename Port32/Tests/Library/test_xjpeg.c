/*
 * test_xjpeg.c -- the XJpeg translation library (Library/Breadbox/Impex/
 * Xjpeg, xjpeg.lib) on the fast decoder (Library/Breadbox/Fjpeg, fjpeg.lib),
 * impex and the Dib library, through the routines impex calls
 * (TR_GET_FORMAT, TR_IMPORT):
 *   - the format of a file: a JPEG (FFD8 FF), or not;
 *   - two baseline files made by the host's cjpeg (no subsampling, and
 *     2x2) imported into a 24 bit bitmap: the size, the colors of the 12
 *     blocks of the image within what JPEG keeps;
 *   - a file that is no JPEG; the library goes on after an error.
 */
#define XLAT		xjpeg
#define XLAT_EXTRA_LIB	fjpeg
#define XLAT_TOP	"XJPEGTOP"
#define XLAT_VM		"XJPEG.VM"
#include "test_xlatbitmap.h"
#include "test_xjpeg_data.h"

#define W	64
#define H	48
#define BLOCK	16

static int Near(int a, int b, int tol)
{
    return a - b <= tol && b - a <= tol;
}

/* the color of the pixel (x, y) of a 24 bit huge bitmap (R, G, B) */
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

/* the center of each block has the color of the block, within tol */
static int BadBlocks(VMBlockHandle blk, int tol)
{
    int bx, by, bad = 0;

    for (by = 0; by < H / BLOCK; by++)
	for (bx = 0; bx < W / BLOCK; bx++) {
	    int rgb[3];
	    const byte *c = blockColors[by * 4 + bx];

	    PixelRGB(blk, bx * BLOCK + BLOCK / 2, by * BLOCK + BLOCK / 2, rgb);
	    if (!Near(rgb[0], c[0], tol) || !Near(rgb[1], c[1], tol) ||
		!Near(rgb[2], c[2], tol)) {
		printf("block %d,%d: %d %d %d, want %d %d %d\n", bx, by,
		       rgb[0], rgb[1], rgb[2], c[0], c[1], c[2]);
		bad++;
	    }
	}
    return bad;
}

static void ImportAndCheck(const char *name, const byte *data, word size,
			   int tol)
{
    FileHandle f = MakeFile(name, data, size);
    word n = 99;
    VMChain chain = 0;
    VMBlockHandle blk;
    TransError e;
    int bad;

    CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == 0);
    FilePos(f, 0, FILE_POS_START);
    e = ImportFile(f, &chain);
    CHECK(e == TE_NO_ERROR);
    blk = VMCHAIN_GET_VM_BLOCK(chain);
    CHECK(blk != 0);
    if (e == TE_NO_ERROR && blk) {
	LockDir(blk);
	CHECK((hdrOf.CB_simple.B_type & BMT_FORMAT) == BMF_24BIT);
	printf("%s: %d x %d\n", name, hdrOf.CB_simple.B_width,
	       hdrOf.CB_simple.B_height);
	CHECK(hdrOf.CB_simple.B_width == W && hdrOf.CB_simple.B_height == H);
	bad = BadBlocks(blk, tol);
	if (bad)
	    printf("%d bad blocks\n", bad);
	CHECK(!bad);
	VMFreeVMChain(vm, chain);
    }
    FileClose(f, FALSE);
}

int main(int argc, char **argv)
{
    word n = 99;
    TransError e;
    FileHandle f;
    VMChain chain = 0;
    static const byte notJpeg[] = "GIF89a is not a JPEG file at all";
    static const byte shortJpeg[] = { 0xFF, 0xD8 };
    static byte cut[200];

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

    /* the imports: no subsampling, then 2x2 (a looser tolerance: the
     * chroma of the block edges bleeds into the 16 pixel block's center
     * only a little) */
    ImportAndCheck("FULL.JPG", jpegFULL, sizeof(jpegFULL), 24);
    ImportAndCheck("SUB.JPG", jpegSUB, sizeof(jpegSUB), 24);

    /* the start of a JPEG and a body that is none: an error, and the
     * library goes on */
    memset(cut, 0xFF, sizeof(cut));
    cut[0] = 0xFF; cut[1] = 0xD8; cut[2] = 0xFF; cut[3] = 0x00;
    f = MakeFile("CUT.JPG", cut, sizeof(cut));
    chain = 0;
    e = ImportFile(f, &chain);
    CHECK(e != TE_NO_ERROR);
    FileClose(f, FALSE);
    ImportAndCheck("AGAIN.JPG", jpegFULL, sizeof(jpegFULL), 24);

    return XlatDone();
}
