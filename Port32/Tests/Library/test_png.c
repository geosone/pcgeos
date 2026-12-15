/*
 * test_png.c -- the PNG translation library (Library/Breadbox/Impex/PNG,
 * png.lib) on pnglib, zlib and extgraph, through the routines impex
 * calls (TR_GET_FORMAT, TR_IMPORT, TR_EXPORT):
 *   - the format of a file: a PNG (the signature), or not;
 *   - the export of a graphics string into a PNG file, in the formats of
 *     its options word (3: true color with a mask, 2: 256 colors, 1: 16
 *     colors): the signature, the size and the color type of IHDR, the
 *     end chunk, the zlib stream the file holds;
 *   - the file imported again: its size, the colors of the blocks;
 *   - a file that is no PNG.
 */
#define XLAT		png
#define XLAT_EXTRA_LIB	pnglib
#define XLAT_EXTRA_LIB2	zlib
#define XLAT_EXTRA_LIB3	extgraph
#define XLAT_EXTRA_LIB4	color
#define XLAT_TOP	"PNGXTOP"
#define XLAT_VM		"PNGX.VM"
#include "test_xlatbitmap.h"

#define W	64
#define H	48
#define BLOCK	16

static int BlockColor(int x, int y)
{
    return ((x / BLOCK) * 3 + (y / BLOCK) * 5) % 16;
}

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

static dword Be32(const byte *p)
{
    return ((dword) p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
}

/* the chunk of a PNG in buf: its data pointer and size, 0 if it is not
 * there */
static const byte *Chunk(const byte *buf, word size, const char *type,
			 dword *len)
{
    word i = 8;

    while (i + 12 <= size) {
	dword n = Be32(buf + i);

	if (!memcmp(buf + i + 4, type, 4)) {
	    *len = n;
	    return buf + i + 8;
	}
	i += 12 + (word) n;
    }
    return NULL;
}

static word ExportBlocks(word format, const char *name, TransError *e)
{
    VMChain chain = BlocksChain();
    FileHandle g = FileCreate(name, FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
				  FILE_DENY_NONE, 0);
    word got;

    *e = ExportTo(g, chain, &format, sizeof(format));
    got = ReadAll(g, outbuf, sizeof(outbuf));
    FileClose(g, FALSE);
    return got;
}

static void PixelRGB(VMBlockHandle blk, int x, int y, int *rgb)
{
    void *elem;
    word size;
    const byte *p;

    HugeArrayLock(vm, blk, y, &elem, &size);
    p = (const byte *) elem + x * 3;
    if (hdrOf.CB_simple.B_type & BMT_MASK)	/* the mask of the line first */
	p += (hdrOf.CB_simple.B_width + 7) / 8;
    rgb[0] = p[0];
    rgb[1] = p[1];
    rgb[2] = p[2];
    HugeArrayUnlock(elem);
}

int main(int argc, char **argv)
{
    static byte png24[20000];
    word n = 99, got24, got8, got4;
    TransError e;
    FileHandle f;
    VMChain chain = 0;
    VMBlockHandle blk;
    const byte *ih;
    dword len;
    int bx, by, bad = 0;
    static const byte notPng[] = "GIF89a is not a PNG file at all";
    static const byte sig[8] = { 0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a,
				 0x0a };

    (void) argc;
    if (XlatBoot(argv))
	return 1;

    /* the format */
    f = MakeFile("F.PNG", sig, sizeof(sig));
    CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == 0);
    FileClose(f, FALSE);
    f = MakeFile("N.PNG", notPng, sizeof(notPng));
    CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == (word) NO_IDEA_FORMAT);
    FileClose(f, FALSE);

    /* true color */
    got24 = ExportBlocks(3, "T24.PNG", &e);
    CHECK(e == TE_NO_ERROR);
    CHECK(got24 > 100 && !memcmp(outbuf, sig, 8));
    ih = Chunk(outbuf, got24, "IHDR", &len);
    CHECK(ih && len == 13);
    if (ih) {
	printf("exported %lu x %lu, depth %d, type %d, %u bytes\n",
	       (unsigned long) Be32(ih), (unsigned long) Be32(ih + 4), ih[8],
	       ih[9], got24);
	CHECK(Be32(ih) == W && Be32(ih + 4) == H && ih[8] == 8);
    }
    CHECK(Chunk(outbuf, got24, "IDAT", &len) != NULL && len > 20);
    CHECK(Chunk(outbuf, got24, "IEND", &len) != NULL && len == 0);
    memcpy(png24, outbuf, got24);

    got8 = ExportBlocks(2, "T8.PNG", &e);
    CHECK(e == TE_NO_ERROR && got8 > 100);
    ih = Chunk(outbuf, got8, "IHDR", &len);
    CHECK(ih && ih[8] == 8 && ih[9] == 3);
    CHECK(Chunk(outbuf, got8, "PLTE", &len) != NULL && len == 768);

    got4 = ExportBlocks(1, "T4.PNG", &e);
    CHECK(e == TE_NO_ERROR && got4 > 60);
    ih = Chunk(outbuf, got4, "IHDR", &len);
    CHECK(ih && ih[8] == 4 && ih[9] == 3);

    /* the true color file imported again: the colors of the blocks */
    f = MakeFile("IMP.PNG", png24, got24);
    CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == 0);
    FilePos(f, 0, FILE_POS_START);
    e = ImportFile(f, &chain);
    CHECK(e == TE_NO_ERROR);
    blk = VMCHAIN_GET_VM_BLOCK(chain);
    CHECK(blk != 0);
    if (e == TE_NO_ERROR && blk) {
	LockDir(blk);
	CHECK(hdrOf.CB_simple.B_width == W && hdrOf.CB_simple.B_height == H);
	for (by = 0; by < H / BLOCK; by++)
	    for (bx = 0; bx < W / BLOCK; bx++) {
		int rgb[3], c = BlockColor(bx * BLOCK, by * BLOCK);

		PixelRGB(blk, bx * BLOCK + 8, by * BLOCK + 8, rgb);
		if (rgb[0] != defPal[c * 3] || rgb[1] != defPal[c * 3 + 1] ||
		    rgb[2] != defPal[c * 3 + 2]) {
		    printf("block %d,%d: %d %d %d, want %d %d %d\n", bx, by,
			   rgb[0], rgb[1], rgb[2], defPal[c * 3],
			   defPal[c * 3 + 1], defPal[c * 3 + 2]);
		    bad++;
		}
	    }
	CHECK(!bad);
	VMFreeVMChain(vm, chain);
    }
    FileClose(f, FALSE);

    /* a file that is no PNG */
    f = MakeFile("BAD.PNG", notPng, sizeof(notPng));
    chain = 0;
    e = ImportFile(f, &chain);
    CHECK(e != TE_NO_ERROR);
    FileClose(f, FALSE);

    return XlatDone();
}
