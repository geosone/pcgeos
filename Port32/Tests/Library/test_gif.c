/*
 * test_gif.c -- the Gif translation library (Library/Trans/Graphics/
 * Bitmap/Gif, gif.lib) on the Dib library and impex, through the routines
 * impex calls (TR_GET_FORMAT, TR_IMPORT, TR_EXPORT):
 *   - the format of a file: "GIF87a" and "GIF89a", or not;
 *   - 256 and 16 color GIF files made here (LZW with a clear code often
 *     enough to need no table) imported into huge bitmaps: the size, the
 *     colors of the pixels;
 *   - the export of DIB bitmaps of 1, 4 and 8 bits, the file's header, and
 *     the files imported again;
 *   - a file that is no GIF.
 */
#define XLAT		gif
#define XLAT_TOP	"GGIFTOP"
#define XLAT_VM		"GIF.VM"
#include "test_xlatbitmap.h"

/* the GIFExportBlock: the bits per pixel */
typedef struct {
    byte bits;
} GifOpts;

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

static void RoundTrip(const char *name, int bits, int w, int h)
{
    GifOpts o;
    word got;

    o.bits = (byte) bits;
    got = RoundTripFile(name, bits, w, h, &o, sizeof(o), bits == 1);
    /* the file: "GIF87a" and the size of the screen */
    CHECK(got > 13 && !memcmp(outbuf, "GIF8", 4) && outbuf[5] == 'a');
    CHECK(Rd16(outbuf + 6) == w && Rd16(outbuf + 8) == h);
    CHECK(outbuf[got - 1] == ';');
}

int main(int argc, char **argv)
{
    (void) argc;
    if (XlatBoot(argv))
	return 1;
    Format();
    Sample("S8.GIF", 8, 37, 21);
    Sample("S4.GIF", 4, 19, 12);
    RoundTrip("R8.GIF", 8, 41, 17);
    RoundTrip("R4.GIF", 4, 23, 11);
    RoundTrip("R1.GIF", 1, 35, 13);
    NotThisFormat((const byte *) "plain text, no picture at all, 200 bytes of it", 46);
    return XlatDone();
}
