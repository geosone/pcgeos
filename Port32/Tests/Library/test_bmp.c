/*
 * test_bmp.c -- the Bmp translation library (Library/Trans/Graphics/
 * Bitmap/Bmp, bmp.lib) on the Dib library and impex, through the
 * routines impex calls (TR_GET_FORMAT, TR_IMPORT, TR_EXPORT):
 *   - the format of a file: "BM" or not;
 *   - files of Windows 3.x (1, 4, 8 bits) imported into huge bitmaps: the
 *     size, the colors of the pixels;
 *   - the export of a bitmap in Windows 3.x (all bit counts), OS/2, RLE
 *     and Windows 2.x, and the files imported again;
 *   - a file that is no bitmap.
 */
#define XLAT		bmp
#define XLAT_TOP	"GBMPTOP"
#define XLAT_VM		"BMP.VM"
#include "test_xlatbitmap.h"

/* the format identifiers of the export options (Bmp/bmpGeode.h) */
#define BMP_WIN20	5
#define BMP_WIN30	6
#define BMP_PM10	7
#define BMP_RLE30	9

typedef struct {
    byte bits;
    byte pad;
    word format;
} BmpOpts;

static BmpOpts Opts(int bits, word format)
{
    BmpOpts o;

    memset(&o, 0, sizeof(o));
    o.bits = (byte) bits;
    o.format = format;
    return o;
}

static void Format(void)
{
    word n = 99;
    FileHandle f;

    f = MakeFile("F.BMP", inbuf, MakeDib(inbuf, 8, 4, 4));
    CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == 0);
    FileClose(f, FALSE);
    f = MakeFile("G.BMP", (const byte *) "GIF89a", 6);
    CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == (word) NO_IDEA_FORMAT);
    FileClose(f, FALSE);
}

static void ImportCheck(const char *name, int bits, int w, int h)
{
    word size = MakeDib(inbuf, bits, w, h);

    ImportSample(name, inbuf, size, bits, w, h, bits == 1);
}

/* a bitmap exported in a format and imported again */
static void RoundTrip(const char *name, int bits, int w, int h, word format,
		      dword compression)
{
    BmpOpts o = Opts(bits, format);
    word got = RoundTripFile(name, bits, w, h, &o, sizeof(o), bits == 1);

    if (format == BMP_WIN20) {
	/* a Windows 2.x DDB: bmType 0 (no "BM") and no import */
	CHECK(got > 16 && Rd16(outbuf + 2) == 0);
	return;
    }
    CHECK(got > 14 && outbuf[0] == 'B' && outbuf[1] == 'M');
    if (format == BMP_PM10)
	CHECK(Rd32(outbuf + 14) == 12);
    else {
	CHECK(Rd32(outbuf + 14) == 40 && Rd32(outbuf + 18) == (dword) w &&
	      Rd32(outbuf + 22) == (dword) h);
	CHECK(Rd16(outbuf + 28) == bits);
	CHECK(Rd32(outbuf + 30) == compression);
    }
}

int main(int argc, char **argv)
{
    static const byte junk[] = "BM this is not a bitmap at all, only text";

    (void) argc;
    if (XlatBoot(argv))
	return 1;
    Format();
    ImportCheck("I8.BMP", 8, 37, 21);
    ImportCheck("I4.BMP", 4, 19, 12);
    ImportCheck("I1.BMP", 1, 29, 9);
    RoundTrip("R8.BMP", 8, 41, 17, BMP_WIN30, 0);
    RoundTrip("R4.BMP", 4, 23, 11, BMP_WIN30, 0);
    RoundTrip("R1.BMP", 1, 35, 13, BMP_WIN30, 0);
    RoundTrip("P8.BMP", 8, 30, 14, BMP_PM10, 0);
    RoundTrip("P4.BMP", 4, 21, 9, BMP_PM10, 0);
    /* the UI's RLE item (9) is no value of the conversion code (its BMP_RLE30
     * is 8): as in the 16-bit library the file is a plain DIB; 8 gives RLE */
    RoundTrip("C9.BMP", 8, 45, 12, BMP_RLE30, 0);
    RoundTrip("C8.BMP", 8, 45, 12, 8, 1);
    RoundTrip("C4.BMP", 4, 33, 10, 8, 2);
    RoundTrip("W1.BMP", 1, 25, 8, BMP_WIN20, 0);
    NotThisFormat((const byte *) "plain text, no bitmap at all", 28);
    /* a header that is "BM", but no bitmap: the import fails */
    {
	FileHandle f = MakeFile("J.BMP", junk, sizeof(junk));
	VMChain chain = 0;

	CHECK(ImportFile(f, &chain) != TE_NO_ERROR);
	FileClose(f, FALSE);
    }
    return XlatDone();
}
