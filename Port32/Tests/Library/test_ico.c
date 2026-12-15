/*
 * test_ico.c -- the Ico translation library (Library/Trans/Graphics/
 * Bitmap/Ico, ico.lib) on the Dib library and impex, through the routines
 * impex calls (TR_GET_FORMAT, TR_IMPORT, TR_EXPORT):
 *   - the format of a file: the icon directory or not;
 *   - a 16 color and a monochrome icon made here imported into huge
 *     bitmaps: the size, the colors of the pixels;
 *   - the export: as in the 16-bit library it writes nothing (no error);
 *   - a file that is no icon.
 */
#define XLAT		ico
#define XLAT_TOP	"GICOTOP"
#define XLAT_VM		"ICO.VM"
#include "test_xlatbitmap.h"

#define ICO_WIN30	6
#define ICO_PM10	7

/* the ICOExportBlock: the bits per pixel and the format */
typedef struct {
    byte bits;
    byte pad;
    word format;
} IcoOpts;

/* an icon file: the directory of one image, the image a DIB (the height
 * twice: the colors, then the AND mask, all opaque) */
static word MakeIco(byte *out, int bits, int w, int h)
{
    int scan = ((w * bits + 31) / 32) * 4, mscan = ((w + 31) / 32) * 4;
    int ncol = 1 << bits, x, y, i;
    dword imgsize = 40 + ncol * 4 + (dword) scan * h + (dword) mscan * h;
    dword off = 6 + 16;
    byte *p;

    memset(out, 0, off + imgsize);
    Le16(out + 2, 1);			/* the type: icon */
    Le16(out + 4, 1);			/* one image */
    out[6] = (byte) w;
    out[7] = (byte) h;
    out[8] = (byte) ncol;
    Le16(out + 10, 1);
    Le16(out + 12, (word) bits);
    Le32(out + 14, imgsize);
    Le32(out + 18, off);
    p = out + off;
    Le32(p, 40);
    Le32(p + 4, w);
    Le32(p + 8, 2 * h);
    Le16(p + 12, 1);
    Le16(p + 14, (word) bits);
    Le32(p + 20, (dword) scan * h);
    for (i = 0; i < ncol; i++) {
	p[40 + i * 4 + 0] = defPal[i * 3 + 2];
	p[40 + i * 4 + 1] = defPal[i * 3 + 1];
	p[40 + i * 4 + 2] = defPal[i * 3];
    }
    for (y = 0; y < h; y++) {
	byte *row = p + 40 + ncol * 4 + (dword) scan * (h - 1 - y);

	for (x = 0; x < w; x++) {
	    unsigned v = PixelOf(bits, x, y);

	    if (bits == 4)
		row[x / 2] |= x & 1 ? v : v << 4;
	    else
		row[x / 8] |= v << (7 - x % 8);
	}
    }
    return (word) (off + imgsize);
}

static void Format(void)
{
    static byte buf[1000];
    word n = 99;
    FileHandle f;

    f = MakeFile("F.ICO", buf, MakeIco(buf, 4, 16, 16));
    CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == 0);
    FileClose(f, FALSE);
    f = MakeFile("G.ICO", (const byte *) "GIF89a", 6);
    CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == (word) NO_IDEA_FORMAT);
    FileClose(f, FALSE);
}

static void Sample(const char *name, int bits, int w, int h)
{
    static byte buf[4000];
    word size = MakeIco(buf, bits, w, h);

    ImportSample(name, buf, size, bits, w, h, bits == 1);
}

static void Export(const char *name, int bits, int w, int h, word format)
{
    IcoOpts o;
    VMChain chain = DibChain(name, bits, w, h);
    FileHandle g = FileCreate("OUT.ICO", FILE_CREATE_TRUNCATE |
			      FILE_ACCESS_RW | FILE_DENY_NONE, 0);

    memset(&o, 0, sizeof(o));
    o.bits = (byte) bits;
    o.format = format;
    /* the 16-bit library has no icon export either: ExportIco calls no
     * conversion (its HSISaveICO is commented out), the export succeeds and
     * the file stays empty */
    CHECK(ExportTo(g, chain, &o, sizeof(o)) == TE_NO_ERROR);
    CHECK(ReadAll(g, outbuf, sizeof(outbuf)) == 0);
    FileClose(g, FALSE);
}

int main(int argc, char **argv)
{
    (void) argc;
    if (XlatBoot(argv))
	return 1;
    Format();
    Sample("S4.ICO", 4, 32, 32);
    Sample("S1.ICO", 1, 32, 32);
    Export("R4.ICO", 4, 32, 32, ICO_WIN30);
    Export("R1.ICO", 1, 32, 32, ICO_WIN30);
    Export("P4.ICO", 4, 32, 32, ICO_PM10);
    NotThisFormat((const byte *) "plain text, no icon at all, 200 bytes of it", 43);
    return XlatDone();
}
