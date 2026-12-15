/*
 * test_pcx.c -- the Pcx translation library (Library/Trans/Graphics/
 * Bitmap/Pcx, pcx.lib) on the Dib library and impex, through the routines
 * impex calls (TR_GET_FORMAT, TR_IMPORT, TR_EXPORT):
 *   - the format of a file: the header or not;
 *   - a 256 color and a monochrome PCX made here (the RLE of ZSoft) imported
 *     into huge bitmaps: the size, the colors of the pixels;
 *   - the export of DIB bitmaps of 1, 4 and 8 bits, the file's header, and
 *     the files imported again;
 *   - a file that is no PCX.
 */
#define XLAT		pcx
#define XLAT_TOP	"GPCXTOP"
#define XLAT_VM		"PCX.VM"
#include "test_xlatbitmap.h"

/* the PCXExportBlock: the bits per pixel */
typedef struct {
    byte bits;
} PcxOpts;

/* a PCX file of 1 plane, 8 bits (version 5, the palette at the end) or
 * 1 bit (the header's palette of black and white) */
static word MakePcx(byte *out, int bits, int w, int h)
{
    int line = (w * bits + 7) / 8, x, y;
    byte *p = out;

    line += line & 1;			/* bytesPerLine: even */
    memset(out, 0, 128);
    out[0] = 10;			/* ZSoft */
    out[1] = 5;
    out[2] = 1;				/* RLE */
    out[3] = (byte) bits;
    Le16(out + 8, (word) (w - 1));
    Le16(out + 10, (word) (h - 1));
    Le16(out + 12, 75);
    Le16(out + 14, 75);
    if (bits == 1) {
	out[16 + 3] = out[16 + 4] = out[16 + 5] = 255;	/* color 1: white */
    }
    out[64] = 0;
    out[65] = 1;			/* planes */
    Le16(out + 66, (word) line);
    Le16(out + 68, 1);			/* color */
    p = out + 128;
    for (y = 0; y < h; y++) {
	byte row[512];

	memset(row, 0, sizeof(row));
	for (x = 0; x < w; x++) {
	    unsigned v = PixelOf(bits, x, y);

	    if (bits == 8)
		row[x] = (byte) v;
	    else
		row[x / 8] |= (byte) (v << (7 - x % 8));
	}
	for (x = 0; x < line; x++) {
	    if (row[x] >= 0xc0)
		*p++ = 0xc1;		/* a run of 1: the byte is a value */
	    *p++ = row[x];
	}
    }
    if (bits == 8) {
	*p++ = 12;			/* the 256 color palette */
	memcpy(p, defPal, 768);
	p += 768;
    }
    return (word) (p - out);
}

static void Format(void)
{
    byte buf[1200];
    word n = 99;
    FileHandle f;

    f = MakeFile("F.PCX", buf, MakePcx(buf, 8, 4, 4));
    CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == 0);
    FileClose(f, FALSE);
    f = MakeFile("G.PCX", (const byte *) "GIF89a", 6);
    CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == (word) NO_IDEA_FORMAT);
    FileClose(f, FALSE);
}

static void Sample(const char *name, int bits, int w, int h)
{
    static byte buf[30000];
    word size = MakePcx(buf, bits, w, h);

    ImportSample(name, buf, size, bits, w, h, bits == 1);
}

static void RoundTrip(const char *name, int bits, int w, int h)
{
    PcxOpts o;
    word got;

    o.bits = (byte) bits;
    got = RoundTripFile(name, bits, w, h, &o, sizeof(o), bits == 1);
    /* the file: ZSoft's header, version 5 for 8 bits (the palette at
     * the end), RLE */
    CHECK(got > 128 && outbuf[0] == 10 && outbuf[2] == 1);
    CHECK(Rd16(outbuf + 8) + 1 == w && Rd16(outbuf + 10) + 1 == h);
    if (bits == 8)
	CHECK(outbuf[got - 769] == 12);
}

int main(int argc, char **argv)
{
    (void) argc;
    if (XlatBoot(argv))
	return 1;
    Format();
    Sample("S8.PCX", 8, 37, 21);
    Sample("S1.PCX", 1, 29, 9);
    RoundTrip("R8.PCX", 8, 41, 17);
    RoundTrip("R4.PCX", 4, 23, 11);
    RoundTrip("R1.PCX", 1, 35, 13);
    NotThisFormat((const byte *) "plain text, no picture at all, 200 bytes of it", 46);
    return XlatDone();
}
