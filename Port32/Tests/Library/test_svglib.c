/*
 * test_svglib.c -- the SVG library (Library/SvgLib, svglib.geo) through
 * its entries (the order of svglib32.gp: SvgImport, SvgExport,
 * SvgCheckHeader):
 *   - SvgCheckHeader: an SVG file, a text that is none, a short file;
 *   - SvgImport of an SVG with shapes, a path and a transform into a
 *     graphics string in a VM file: the chain, the viewport bounds and
 *     the progress callback;
 *   - SvgExport of that graphics string into an SVG file: the header
 *     and the drawing elements;
 *   - the exported file checked and imported again;
 *   - a truncated file; the cancel flag stops the import.
 */
#define _GNU_SOURCE
#include <geos.h>
#include <geode.h>
#include <file.h>
#include <vm.h>
#include <graphics.h>
#include <gstring.h>
#include <geoworks.h>
#include <xlatLib.h>
#include <heap.h>
#include "kernelC.h"
#include "ghal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    sdword left, top, right, bottom;
} RectDWordT;

extern const unsigned char svglib_geode[], ansic_geode[], math_geode[],
    ui_geode[];
extern const unsigned long svglib_geode_size, ansic_geode_size,
    math_geode_size, ui_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';

static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300], *p;
    ghal_file *f;
    size_t done = 0;

    sprintf(path, "%s%c%s", top, sep, rel);
    for (p = path; *p; p++)
	if (*p == '/')
	    *p = sep;
    if (!size) {
	ghal_fs_mkdir(path);
	return;
    }
    CHECK(ghal_fs_open(path, GHAL_FS_WRITE | GHAL_FS_CREATE |
				 GHAL_FS_TRUNCATE, &f) == GHAL_OK);
    ghal_fs_write(f, data, size, &done);
    CHECK(done == size);
    ghal_fs_close(f);
}

typedef TransError ImportFn(FileHandle, VMFileHandle, VMChain *, RectDWordT *,
			    Boolean (*)(word), const volatile Boolean *);
typedef TransError ExportFn(FileHandle, VMFileHandle, VMChain);
typedef Boolean CheckFn(FileHandle);

static GeodeHandle lib;
static ImportFn *svgImport;
static ExportFn *svgExport;
static CheckFn *svgCheck;
static int progressCalls;

static Boolean Progress(word pct)
{
    (void) pct;
    progressCalls++;
    return FALSE;
}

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

static FileHandle MakeFile(const char *name, const void *data, word n)
{
    FileHandle f = FileCreate(name, FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
			      FILE_DENY_NONE, 0);

    CHECK(f != 0);
    if (n)
	FileWrite(f, data, n, FALSE);
    FilePos(f, 0, FILE_POS_START);
    return f;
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

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    FileHandle f, o;
    VMFileHandle vm;
    VMChain chain = 0, chain2 = 0, c3 = 0, c4 = 0;
    RectDWordT b;
    TransError te;
    volatile Boolean cancel = TRUE;
    static char out[20000];
    word got;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	slash[1] = 0;
    } else
	top[0] = 0;
    strcat(top, "SVGTOP");
    ghal_fs_mkdir(top);
    Put("USERDATA", NULL, 0);
    Put("PRIVDATA", NULL, 0);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/svglib.geo", svglib_geode, svglib_geode_size);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    HandleModifyOwner(KernelThisThread(), GeodeUseLibrary("ansic.geo", 0, 0, &e));
    lib = GeodeUseLibrary("svglib.geo", 0, 0, &e);
    if (!lib) {
	printf("svglib.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    svgImport = ProcGetLibraryEntry(lib, 0);
    svgExport = ProcGetLibraryEntry(lib, 1);
    svgCheck = ProcGetLibraryEntry(lib, 2);
    CHECK(svgImport && svgExport && svgCheck);
    FileSetStandardPath(SP_TOP);

    f = MakeFile("A.SVG", shapes, sizeof(shapes) - 1);
    CHECK(svgCheck(f) != 0);
    FileClose(f, FALSE);
    f = MakeFile("B.SVG", "this is just some text, not a vector graphic\n", 45);
    CHECK(svgCheck(f) == 0);
    FileClose(f, FALSE);
    f = MakeFile("C.SVG", "<s", 2);
    CHECK(svgCheck(f) == 0);
    FileClose(f, FALSE);

    vm = VMOpen("SVG.VM", 0, VMO_CREATE_TRUNCATE, 0);
    CHECK(vm != 0);
    f = MakeFile("A.SVG", shapes, sizeof(shapes) - 1);
    memset(&b, 0, sizeof(b));
    te = svgImport(f, vm, &chain, &b, Progress, NULL);
    FileClose(f, FALSE);
    printf("import: %d, chain %lx, bounds %ld %ld %ld %ld, progress %d\n",
	   (int) te, (unsigned long) chain, (long) b.left, (long) b.top,
	   (long) b.right, (long) b.bottom, progressCalls);
    CHECK(te == TE_NO_ERROR);
    CHECK(VMCHAIN_GET_VM_BLOCK(chain) != 0);
    CHECK(b.right - b.left > 0 && b.bottom - b.top > 0);
    CHECK(progressCalls > 0);

    o = FileCreate("OUT.SVG", FILE_CREATE_TRUNCATE | FILE_ACCESS_RW |
		   FILE_DENY_NONE, 0);
    te = svgExport(o, vm, chain);
    CHECK(te == TE_NO_ERROR);
    FilePos(o, 0, FILE_POS_START);
    got = FileRead(o, out, sizeof(out) - 1, FALSE);
    out[got] = 0;
    FileClose(o, FALSE);
    printf("export: %d, %u bytes\n", (int) te, got);
    CHECK(got > 100);
    CHECK(strstr(out, "<svg") != NULL && strstr(out, "</svg>") != NULL);
    CHECK(Count(out, "<path") + Count(out, "<rect") + Count(out, "<polygon") +
	  Count(out, "<polyline") + Count(out, "<circle") +
	  Count(out, "<ellipse") >= 4);

    f = FileOpen("OUT.SVG", FILE_ACCESS_R | FILE_DENY_NONE);
    CHECK(svgCheck(f) != 0);
    FilePos(f, 0, FILE_POS_START);
    te = svgImport(f, vm, &chain2, NULL, NULL, NULL);
    FileClose(f, FALSE);
    CHECK(te == TE_NO_ERROR && VMCHAIN_GET_VM_BLOCK(chain2) != 0);

    f = MakeFile("G.SVG", "<svg ><rect x=\"1\" ", 19);
    te = svgImport(f, vm, &c3, NULL, NULL, NULL);
    printf("truncated svg: %d\n", (int) te);
    FileClose(f, FALSE);

    f = MakeFile("A.SVG", shapes, sizeof(shapes) - 1);
    te = svgImport(f, vm, &c4, NULL, NULL, &cancel);
    CHECK(te != TE_NO_ERROR);
    CHECK(VMCHAIN_GET_VM_BLOCK(c4) == 0);
    FileClose(f, FALSE);

    VMClose(vm, FALSE);
    GeodeFreeLibrary(lib);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
