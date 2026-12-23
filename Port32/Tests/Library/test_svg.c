/*
 * test_svg.c -- the SVG translation library (Library/Trans/Graphics/Vector/
 * Svg, svg.lib) on the SVG library (Library/SvgLib, svglib.lib) and impex,
 * through the routines impex calls (TR_GET_FORMAT, TR_IMPORT, TR_EXPORT):
 *   - the format of a file: an SVG, or not (text, a file too short);
 *   - an SVG with shapes, a path and a transform imported into a graphics
 *     string (CIF_GRAPHICS_STRING);
 *   - that string exported into an SVG file: the header and the drawing
 *     elements; the file is an SVG by the format check and imports again;
 *   - what is refused: a format number other than 0 (import and export), a
 *     bitmap on export (TE_EXPORT_INVALID_CLIPBOARD_FORMAT), a truncated
 *     file; the library goes on afterwards.
 */
#define XLAT		svg
#define XLAT_EXTRA_LIB	svglib
#define XLAT_TOP	"SVGXTOP"
#define XLAT_VM		"SVGX.VM"
#include "test_xlatbitmap.h"

#define MK(n, d, s) MakeFile(n, (const byte *) (d), s)

static const char shapes[] =
    "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"320\" height=\"220\" "
    "viewBox=\"0 0 320 220\">\n"
    "  <rect x=\"10\" y=\"10\" width=\"70\" height=\"45\" fill=\"#c0ffc0\" "
    "stroke=\"#006400\" stroke-width=\"3\"/>\n"
    "  <circle cx=\"125\" cy=\"32\" r=\"22\" fill=\"#ffff80\"/>\n"
    "  <polygon points=\"145,100 175,65 205,100 190,135 160,135\" "
    "fill=\"#ffb060\"/>\n"
    "  <path d=\"M 10 150 L 60 150 L 35 190 Z\" fill=\"#8080ff\"/>\n"
    "  <g transform=\"translate(200 150) rotate(20)\">"
    "<rect x=\"0\" y=\"0\" width=\"40\" height=\"20\" fill=\"red\"/></g>\n"
    "</svg>\n";

/* an import of format number fmt: the clipboard format of the result */
static TransError Import(FileHandle f, word fmt, VMChain *chain,
			 ClipboardItemFormat *cif)
{
    TransImportRoutine *r = (TransImportRoutine *)
	ProcGetLibraryEntry(xlat, TR_IMPORT);
    ImportFrame frame;
    TransImportResult res;
    TransError e;

    memset(&frame, 0, sizeof(frame));
    memset(&res, 0, sizeof(res));
    frame.IF_sourceFile = f;
    frame.IF_transferVMFile = vm;
    frame.IF_formatNumber = fmt;
    e = r(&frame, &res);
    *chain = res.TIR_transferVMChain;
    *cif = res.TIR_clipboardFormat;
    return e;
}

static TransError Export(FileHandle f, word fmt, VMChain chain,
			 ClipboardItemFormat cif)
{
    TransExportRoutine *r = (TransExportRoutine *)
	ProcGetLibraryEntry(xlat, TR_EXPORT);
    ExportFrame frame;
    MemHandle msg = 0;

    memset(&frame, 0, sizeof(frame));
    frame.EF_outputFile = f;
    frame.EF_transferVMFile = vm;
    frame.EF_transferVMChain = chain;
    frame.EF_clipboardFormat = cif;
    frame.EF_manufacturerID = MANUFACTURER_ID_GEOWORKS;
    frame.EF_formatNumber = fmt;
    return r(&frame, &msg);
}

static int Count(const char *hay, const char *needle)
{
    int n = 0;

    while ((hay = strstr(hay, needle)) != NULL) {
	n++;
	hay += strlen(needle);
    }
    return n;
}

static void Format(const char *name, const void *data, word size, int is)
{
    word n = 99;
    FileHandle f = MK(name, data, size);

    CHECK(FormatOf(f, &n) == TE_NO_ERROR);
    CHECK(is ? n == 0 : n == (word) NO_IDEA_FORMAT);
    FileClose(f, FALSE);
}

int main(int argc, char **argv)
{
    FileHandle f, o;
    VMChain chain = 0, again = 0, junk = 0;
    ClipboardItemFormat cif = 0;
    TransError e;
    static char out[20000];
    word got;

    (void) argc;
    if (XlatBoot(argv))
	return 1;

    /* the format */
    Format("A.SVG", shapes, sizeof(shapes) - 1, 1);
    Format("B.SVG", "this is just some text, not a vector graphic\n", 45, 0);
    Format("C.SVG", "<s", 2, 0);
    Format("D.SVG", "", 0, 0);

    /* the import */
    f = MK("A.SVG", shapes, sizeof(shapes) - 1);
    e = Import(f, 0, &chain, &cif);
    printf("import: %d, chain %lx, format %d\n", (int) e,
	   (unsigned long) chain, (int) cif);
    CHECK(e == TE_NO_ERROR);
    CHECK(VMCHAIN_GET_VM_BLOCK(chain) != 0);
    CHECK(cif == CIF_GRAPHICS_STRING);
    FileClose(f, FALSE);

    /* the export of it */
    o = FileCreate("OUT.SVG", FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
		   FILE_DENY_NONE, 0);
    e = Export(o, 0, chain, CIF_GRAPHICS_STRING);
    CHECK(e == TE_NO_ERROR);
    FilePos(o, 0, FILE_POS_START);
    got = ReadAll(o, (byte *) out, sizeof(out) - 1);
    out[got] = 0;
    printf("export: %d, %u bytes\n", (int) e, got);
    CHECK(got > 100);
    CHECK(strstr(out, "<svg") != NULL && strstr(out, "</svg>") != NULL);
    CHECK(Count(out, "<path") + Count(out, "<rect") + Count(out, "<polygon") +
	  Count(out, "<polyline") + Count(out, "<circle") +
	  Count(out, "<ellipse") >= 4);

    /* the exported file is an SVG and imports again */
    {
	word n = 99;

	FilePos(o, 0, FILE_POS_START);
	CHECK(FormatOf(o, &n) == TE_NO_ERROR && n == 0);
	FilePos(o, 0, FILE_POS_START);
	e = Import(o, 0, &again, &cif);
	CHECK(e == TE_NO_ERROR && VMCHAIN_GET_VM_BLOCK(again) != 0);
	CHECK(cif == CIF_GRAPHICS_STRING);
    }
    FileClose(o, FALSE);

    /* what is refused */
    f = MK("A.SVG", shapes, sizeof(shapes) - 1);
    e = Import(f, 1, &junk, &cif);
    CHECK(e == TE_INVALID_FORMAT && VMCHAIN_GET_VM_BLOCK(junk) == 0);
    FileClose(f, FALSE);
    o = FileCreate("OUT2.SVG", FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
		   FILE_DENY_NONE, 0);
    CHECK(Export(o, 1, chain, CIF_GRAPHICS_STRING) ==
	  TE_EXPORT_NOT_SUPPORTED);
    CHECK(Export(o, 0, chain, CIF_BITMAP) ==
	  TE_EXPORT_INVALID_CLIPBOARD_FORMAT);
    FileClose(o, FALSE);
    f = MK("G.SVG", "<svg ><rect x=\"1\" ", 19);
    junk = 0;
    e = Import(f, 0, &junk, &cif);
    printf("truncated svg: %d\n", (int) e);
    FileClose(f, FALSE);

    /* and the library goes on */
    f = MK("A.SVG", shapes, sizeof(shapes) - 1);
    again = 0;
    e = Import(f, 0, &again, &cif);
    CHECK(e == TE_NO_ERROR && VMCHAIN_GET_VM_BLOCK(again) != 0);
    FileClose(f, FALSE);

    return XlatDone();
}
