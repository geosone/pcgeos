/*
 * test_tif.c -- the Tif translation library (Library/Trans/Graphics/
 * Bitmap/Tif, tif.lib) on the Dib library and impex, through the routines
 * impex calls (TR_GET_FORMAT, TR_IMPORT, TR_EXPORT):
 *   - the format of a file: "II" or "MM" and the version 42, or not;
 *   - an 8 bit palette TIFF and a monochrome one made here (little endian,
 *     no compression) imported into huge bitmaps: the size, the colors of
 *     the pixels;
 *   - the export of DIB bitmaps of 1, 4 and 8 bits without and with
 *     compression, the file's header, and the files imported again;
 *   - a file that is no TIFF.
 */
#define XLAT		tif
#define XLAT_TOP	"GTIFTOP"
#define XLAT_VM		"TIF.VM"
#include "test_xlatbitmap.h"

#define TIF_NOCOMP	0
#define TIF_AUTOCMPR	4

/* the TIFExportBlock: the bits per pixel and the compression */
typedef struct {
    byte bits;
    byte pad;
    word compress;
} TifOpts;

static void Entry(byte *p, word tag, word type, dword count, dword value)
{
    Le16(p, tag);
    Le16(p + 2, type);
    Le32(p + 4, count);
    if (type == 3 && count == 1)
	Le16(p + 8, (word) value);	/* a SHORT: left in the field */
    else
	Le32(p + 8, value);
}

/* a little endian TIFF with one strip, no compression: 8 bits with a
 * palette (photometric 3) or 1 bit black is zero (photometric 1) */
static word MakeTif(byte *out, int bits, int w, int h)
{
    int line = (w * bits + 7) / 8, x, y, i;
    int nent = bits == 8 ? 10 : 9;
    dword ifd = 8, mapOff = ifd + 2 + nent * 12 + 4;
    dword dataOff = bits == 8 ? mapOff + 768 * 2 : mapOff;
    byte *p, *e;

    memset(out, 0, dataOff + (dword) line * h);
    out[0] = 'I';
    out[1] = 'I';
    Le16(out + 2, 42);
    Le32(out + 4, ifd);
    Le16(out + 8, (word) nent);
    e = out + 10;
    Entry(e, 256, 3, 1, (dword) w); e += 12;
    Entry(e, 257, 3, 1, (dword) h); e += 12;
    Entry(e, 258, 3, 1, (dword) bits); e += 12;
    Entry(e, 259, 3, 1, 1); e += 12;			/* no compression */
    Entry(e, 262, 3, 1, bits == 8 ? 3 : 1); e += 12;
    Entry(e, 273, 4, 1, dataOff); e += 12;		/* the strip */
    Entry(e, 277, 3, 1, 1); e += 12;
    Entry(e, 278, 3, 1, (dword) h); e += 12;
    Entry(e, 279, 4, 1, (dword) line * h); e += 12;
    if (bits == 8) {
	Entry(e, 320, 3, 768, mapOff);			/* the color map */
	for (i = 0; i < 768; i++)
	    Le16(out + mapOff + i * 2,
		 (word) (defPal[(i % 256) * 3 + i / 256] * 257));
    }
    p = out + dataOff;
    for (y = 0; y < h; y++)
	for (x = 0; x < w; x++) {
	    unsigned v = PixelOf(bits, x, y);

	    if (bits == 8)
		p[(dword) y * line + x] = (byte) v;
	    else
		p[(dword) y * line + x / 8] |= (byte) (v << (7 - x % 8));
	}
    return (word) (dataOff + (dword) line * h);
}

static void Format(void)
{
    static byte buf[4000];
    word n = 99;
    FileHandle f;

    f = MakeFile("F.TIF", buf, MakeTif(buf, 8, 4, 4));
    CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == 0);
    FileClose(f, FALSE);
    f = MakeFile("G.TIF", (const byte *) "GIF89a", 6);
    CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == (word) NO_IDEA_FORMAT);
    FileClose(f, FALSE);
}

static void Sample(const char *name, int bits, int w, int h)
{
    static byte buf[20000];
    word size = MakeTif(buf, bits, w, h);

    ImportSample(name, buf, size, bits, w, h, bits == 1);
}

static void RoundTrip(const char *name, int bits, int w, int h, word compress)
{
    TifOpts o;
    word got;

    memset(&o, 0, sizeof(o));
    o.bits = (byte) bits;
    o.compress = compress;
    got = RoundTripFile(name, bits, w, h, &o, sizeof(o), bits == 1);
    /* the file: a TIFF header of either byte order, version 42 */
    CHECK(got > 8 && (outbuf[0] == 'I' || outbuf[0] == 'M') &&
	  outbuf[1] == outbuf[0]);
    CHECK((outbuf[0] == 'I' ? Rd16(outbuf + 2) :
	   (word) (outbuf[2] << 8 | outbuf[3])) == 42);
}

int main(int argc, char **argv)
{
    (void) argc;
    if (XlatBoot(argv))
	return 1;
    Format();
    Sample("S8.TIF", 8, 37, 21);
    Sample("S1.TIF", 1, 29, 9);
    RoundTrip("R8.TIF", 8, 41, 17, TIF_NOCOMP);
    RoundTrip("R4.TIF", 4, 23, 11, TIF_NOCOMP);
    RoundTrip("R1.TIF", 1, 35, 13, TIF_NOCOMP);
    RoundTrip("Z8.TIF", 8, 41, 17, TIF_AUTOCMPR);	/* LZW */
    RoundTrip("Z4.TIF", 4, 23, 11, TIF_AUTOCMPR);
    RoundTrip("Z1.TIF", 1, 35, 13, TIF_AUTOCMPR);	/* PackBits */
    NotThisFormat((const byte *) "plain text, no picture at all, 200 bytes of it", 46);
    return XlatDone();
}
