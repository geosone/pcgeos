/*
 * test_clp.c -- the Clp translation library (Library/Trans/Graphics/
 * Bitmap/Clp, clp.lib) on the Dib library and impex, through the routines
 * impex calls (TR_GET_FORMAT, TR_IMPORT, TR_EXPORT):
 *   - the format of a file: the clipboard file's ID or not;
 *   - Windows 3.x clipboard files with a DIB made here (8, 4 and 1 bits)
 *     imported into huge bitmaps: the size, the colors of the pixels;
 *   - the export of DIB bitmaps of 1, 4 and 8 bits, the file's header, and
 *     the files imported again;
 *   - a file that is no clipboard file.
 */
#define XLAT		clp
#define XLAT_TOP	"GCLPTOP"
#define XLAT_VM		"CLP.VM"
#include "test_xlatbitmap.h"

#define CF_DIB		8

/* the CLPExportBlock: the bits per pixel */
typedef struct {
    byte bits;
} ClpOpts;

/* a Windows 3.x clipboard file with one format, a DIB (the bitmap file
 * of MakeDib without its file header) */
static word MakeClp(byte *out, int bits, int w, int h)
{
    static byte dib[20000];
    word dsize = MakeDib(dib, bits, w, h) - 14;

    memset(out, 0, 93);
    Le16(out, 0xc350);
    Le16(out + 2, 1);
    Le16(out + 4, CF_DIB);
    Le32(out + 6, dsize);
    Le32(out + 10, 93);
    strcpy((char *) out + 14, "DIB");
    memcpy(out + 93, dib + 14, dsize);
    return (word) (93 + dsize);
}

static void Format(void)
{
    static byte buf[2000];
    word n = 99;
    FileHandle f;

    f = MakeFile("F.CLP", buf, MakeClp(buf, 8, 4, 4));
    CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == 0);
    FileClose(f, FALSE);
    f = MakeFile("G.CLP", (const byte *) "GIF89a", 6);
    CHECK(FormatOf(f, &n) == TE_NO_ERROR && n == (word) NO_IDEA_FORMAT);
    FileClose(f, FALSE);
}

static void Sample(const char *name, int bits, int w, int h)
{
    static byte buf[20000];
    word size = MakeClp(buf, bits, w, h);

    ImportSample(name, buf, size, bits, w, h, bits == 1);
}

static void RoundTrip(const char *name, int bits, int w, int h)
{
    ClpOpts o;
    word got;

    o.bits = (byte) bits;
    got = RoundTripFile(name, bits, w, h, &o, sizeof(o), bits == 1);
    /* the file: the ID, one format (a DIB) at the end of its header */
    CHECK(got > 93 && Rd16(outbuf) == 0xc350 && Rd16(outbuf + 2) == 1 &&
	  Rd16(outbuf + 4) == CF_DIB);
    CHECK(Rd32(outbuf + 10) == 93);
}

int main(int argc, char **argv)
{
    (void) argc;
    if (XlatBoot(argv))
	return 1;
    Format();
    Sample("S8.CLP", 8, 37, 21);
    Sample("S4.CLP", 4, 19, 12);
    Sample("S1.CLP", 1, 29, 9);
    RoundTrip("R8.CLP", 8, 41, 17);
    RoundTrip("R4.CLP", 4, 23, 11);
    RoundTrip("R1.CLP", 1, 35, 13);
    NotThisFormat((const byte *) "plain text, no clipboard at all, 200 bytes of it", 48);
    return XlatDone();
}
