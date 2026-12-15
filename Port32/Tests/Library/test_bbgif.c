/*
 * test_bbgif.c -- the Breadbox Gif translation library (Library/Breadbox/
 * Impex/GIF, built as bbgif.geo: gif.geo is the stock translator) over
 * giflib and extgraph; the tests of test_gif.c on the Dib library and impex, through the routines
 * impex calls (TR_GET_FORMAT, TR_IMPORT, TR_EXPORT):
 *   - the format of a file: "GIF87a" and "GIF89a", or not;
 *   - 256 and 16 color GIF files made here (LZW with a clear code often
 *     enough to need no table) imported into huge bitmaps: the size, the
 *     colors of the pixels;
 *   - the export of a graphics string (the option word 0, 1, 2: 1, 4 and
 *     8 bits), the file's header, and
 *     the files imported again;
 *   - a file that is no GIF.
 */
#define XLAT		bbgif
#define XLAT_EXTRA_LIB	giflib
#define XLAT_EXTRA_LIB2	extgraph
#define XLAT_TOP	"BBGIFTOP"
#define XLAT_VM		"BBGIF.VM"
#include "test_xlatbitmap.h"

/* the bits of the codes of the LZW stream */
static byte *wp;
static dword acc;
static int nacc;

static void PutCode(unsigned code, int size)
{
    acc |= (dword) code << nacc;
    nacc += size;
    while (nacc >= 8) {
	*wp++ = (byte) acc;
	acc >>= 8;
	nacc -= 8;
    }
}

/* the data at start (one byte is free before it) cut into blocks of up to 255
 * bytes, each behind its length; the end */
static byte *Blocks(byte *start, word total)
{
    static byte tmp[20000];
    byte *dst = start - 1;
    word off = 0;

    memcpy(tmp, start, total);
    while (off < total) {
	word len = total - off > 255 ? 255 : (word) (total - off);

	*dst++ = (byte) len;
	memcpy(dst, tmp + off, len);
	dst += len;
	off += len;
    }
    return dst;
}

/* a GIF87a of bits (4 or 8) bits per pixel, a global palette, one image
 * with the LZW codes: no compression, a clear code every few pixels */
static word MakeGif(byte *out, int bits, int w, int h)
{
    int ncol = 1 << bits, clear = ncol, size = bits + 1, run = (1 << size) -
	(clear + 2) - 2, n = 0, x, y, i;
    byte *p = out, *start;

    memcpy(p, "GIF87a", 6);
    p += 6;
    Le16(p, (word) w);
    Le16(p + 2, (word) h);
    p[4] = (byte) (0x80 | ((bits - 1) << 4) | (bits - 1));
    p[5] = 0;
    p[6] = 0;
    p += 7;
    for (i = 0; i < ncol; i++) {
	*p++ = defPal[i * 3];
	*p++ = defPal[i * 3 + 1];
	*p++ = defPal[i * 3 + 2];
    }
    *p++ = ',';
    Le16(p, 0);
    Le16(p + 2, 0);
    Le16(p + 4, (word) w);
    Le16(p + 6, (word) h);
    p[8] = 0;				/* no local palette, no interlace */
    p += 9;
    *p++ = (byte) bits;			/* the minimum code size */
    /* the data of the codes, in blocks of up to 255 bytes: made at once
     * behind the first length byte, then cut */
    start = p + 1;
    wp = start;
    acc = 0;
    nacc = 0;
    PutCode(clear, size);
    for (y = 0; y < h; y++)
	for (x = 0; x < w; x++) {
	    PutCode(PixelOf(bits, x, y), size);
	    if (++n == run) {
		PutCode(clear, size);
		n = 0;
	    }
	}
    PutCode(clear + 1, size);		/* the end code */
    if (nacc)
	*wp++ = (byte) acc;
    p = Blocks(start, (word) (wp - start));
    *p++ = 0;				/* the end of the data */
    *p++ = ';';
    return (word) (p - out);
}

static void Format(void)
{
    static byte buf[4000];
    word n = 99;
    FileHandle f;

    f = MakeFile("F.GIF", buf, MakeGif(buf, 4, 8, 8));
    CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == 0);
    FileClose(f, FALSE);
    f = MakeFile("G.GIF", (const byte *) "GIF89a", 6);
    CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == 0);
    FileClose(f, FALSE);
    f = MakeFile("H.GIF", (const byte *) "BM1234", 6);
    CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == (word) NO_IDEA_FORMAT);
    FileClose(f, FALSE);
}

static void Sample(const char *name, int bits, int w, int h)
{
    static byte buf[20000];
    word size = MakeGif(buf, bits, w, h);

    ImportSample(name, buf, size, bits, w, h, 0);
}

#define GW	64
#define GH	48
#define BLOCK	16

static int BlockColor(int x, int y)
{
    return ((x / BLOCK) * 3 + (y / BLOCK) * 5) % 16;
}

/* a graphics string of colored blocks (as impex gets it from an application) */
static VMChain BlocksChain(void)
{
    VMBlockHandle block = 0;
    GStateHandle gs = GrCreateGString(vm, GST_VMEM, &block);
    int bx, by;

    for (by = 0; by < GH / BLOCK; by++)
	for (bx = 0; bx < GW / BLOCK; bx++) {
	    GrSetAreaColor(gs, CF_INDEX, BlockColor(bx * BLOCK, by * BLOCK),
			   0, 0);
	    GrFillRect(gs, bx * BLOCK, by * BLOCK, (bx + 1) * BLOCK,
		       (by + 1) * BLOCK);
	}
    GrEndGString(gs);
    GrDestroyGString(gs, 0, GSKT_LEAVE_DATA);
    return VMCHAIN_MAKE_FROM_VM_BLOCK(block);
}

/* the pixel (x, y) of a 4 or 8 bit bitmap (the 8 bit values, the 4 bit
 * nibbles) */
static unsigned PixelIdx(VMBlockHandle blk, int bits, int x, int y)
{
    void *elem;
    word size;
    const byte *p;
    unsigned v;

    HugeArrayLock(vm, blk, y, &elem, &size);
    p = (const byte *) elem;
    if (bits == 8)
	v = p[x];
    else
	v = (x & 1) ? (p[x / 2] & 0x0f) : (p[x / 2] >> 4);
    HugeArrayUnlock(elem);
    return v;
}

/* the graphics string exported in the colors of the option (0, 1, 2),
 * the file read again: the header, the end, the size, the blocks (each
 * has one value, its neighbours another) */
static void ExportBlocks(const char *name, word option, int bits)
{
    VMChain chain = BlocksChain(), again = 0;
    FileHandle g = FileCreate(name, FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
				  FILE_DENY_NONE, 0);
    TransError e = ExportTo(g, chain, &option, sizeof(option));
    word got;
    int bx, by, bad = 0;

    CHECK(e == TE_NO_ERROR);
    got = ReadAll(g, outbuf, sizeof(outbuf));
    CHECK(got > 13 && !memcmp(outbuf, "GIF8", 4) && outbuf[5] == 'a');
    CHECK(Rd16(outbuf + 6) == GW && Rd16(outbuf + 8) == GH);
    /* (giflib ends the raster data with the block terminator 0 and writes
     * no trailer ";", as the 16-bit original) */
    CHECK(outbuf[got - 1] == 0);
    FilePos(g, 0, FILE_POS_START);
    e = ImportFile(g, &again);
    CHECK(e == TE_NO_ERROR);
    if (e == TE_NO_ERROR && bits) {
	VMBlockHandle blk = VMCHAIN_GET_VM_BLOCK(again);
	unsigned seen[GW / BLOCK][GH / BLOCK];

	LockDir(blk);
	CHECK(hdrOf.CB_simple.B_width == GW && hdrOf.CB_simple.B_height == GH);
	for (by = 0; by < GH / BLOCK; by++)
	    for (bx = 0; bx < GW / BLOCK; bx++) {
		unsigned c = PixelIdx(blk, bits, bx * BLOCK + 2, by * BLOCK + 2);

		seen[bx][by] = c;
		if (PixelIdx(blk, bits, bx * BLOCK + 13, by * BLOCK + 11) != c)
		    bad++;
		if (bx && seen[bx - 1][by] == c)
		    bad++;
	    }
	if (bad)
	    printf("%s: %d bad blocks\n", name, bad);
	CHECK(!bad);
	VMFreeVMChain(vm, again);
    }
    FileClose(g, FALSE);
}

int main(int argc, char **argv)
{
    (void) argc;
    if (XlatBoot(argv))
	return 1;
    Format();
    Sample("S8.GIF", 8, 37, 21);
    Sample("S4.GIF", 4, 19, 12);
    ExportBlocks("E8.GIF", 2, 8);
    ExportBlocks("E4.GIF", 1, 4);
    ExportBlocks("E1.GIF", 0, 0);
    NotThisFormat((const byte *) "plain text, no picture at all, 200 bytes of it", 46);
    return XlatDone();
}
