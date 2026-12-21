/*
 * test_vcimpex.c -- the V-Convert translation library (Library/Breadbox/
 * Impex/VCImpex, vcimpex.geo) through the routines impex calls: the
 * format table and header, TR_GET_IMPORT_OPTIONS, and TR_IMPORT of a
 * plotter file and a metafile into graphics strings on the meta drawing
 * layer (Port32/ABI.md 13ek); the elements are counted as test_meta.c does.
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
#include <Internal/videoDr.h>
#include <driver.h>
#include <gstring.h>
#include <graphics.h>
#include <heap.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char ui_geode[], ruler_geode[], color_geode[],
			   styles_geode[], text_geode[], spline_geode[],
			   bitmap_geode[], grobj_geode[], math_geode[],
			   ansic_geode[], meta_geode[], impex_geode[], vcimpex_geode[], berkeley_fnt[],
			   vidmem_geode[];
extern const unsigned long ui_geode_size, ruler_geode_size,
			   color_geode_size, styles_geode_size,
			   text_geode_size, spline_geode_size,
			   bitmap_geode_size, grobj_geode_size,
			   math_geode_size, ansic_geode_size,
			   meta_geode_size, impex_geode_size, vcimpex_geode_size, berkeley_fnt_size,
			   vidmem_geode_size;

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

    snprintf(path, sizeof(path), "%s%c%s", top, sep, rel);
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


static GeodeHandle vcimpex;
static VMFileHandle vm;

#define TR(n)	ProcGetLibraryEntry(vcimpex, (n))

static word counts[256], total;
static void Count(VMBlockHandle blk)
{
    byte buf[256];
    word size;
    GStateHandle gs = GrLoadGString(vm, GST_VMEM, blk);
    GStateHandle gstate = GrCreateState(0);
    GStringElement el;

    memset(counts, 0, sizeof(counts));
    total = 0;
    for (;;) {
	el = GrGetGStringElement(gstate, gs, sizeof(buf), buf, &size);
	if (el == GR_END_GSTRING || total > 5000)
	    break;
	total++;
	counts[el]++;
	GrSetGStringPos(gs, GSSPT_SKIP_1, 1);
    }
    GrDestroyState(gstate);
    GrDestroyGString(gs, 0, GSKT_LEAVE_DATA);
}

static void Unalign(byte *p, word v)
{
    p[0] = (byte) (v >> 8);
    p[1] = (byte) v;
}

static unsigned cgmLen;
static byte cgm[512];
static void CgmEl(unsigned cls, unsigned id, const word *w, unsigned n)
{
    unsigned i, len = n * 2;

    Unalign(cgm + cgmLen, (word) ((cls << 12) | (id << 5) | len));
    cgmLen += 2;
    for (i = 0; i < n; i++, cgmLen += 2)
	Unalign(cgm + cgmLen, w[i]);
}

/* TR_IMPORT of `name' as format `fmt' */
static TransError Import(const char *name, word fmt, VMChain *chain,
			 ClipboardItemFormat *cif)
{
    TransImportRoutine *imp = (TransImportRoutine *) TR(TR_IMPORT);
    ImportFrame frame;
    TransImportResult res;
    TransError e;
    FileHandle f;

    FileSetCurrentPath(SP_TOP, "DOCUMENT");
    f = FileOpen(name, FILE_ACCESS_R | FILE_DENY_NONE);
    CHECK(f != 0);
    memset(&frame, 0, sizeof(frame));
    memset(&res, 0, sizeof(res));
    frame.IF_formatNumber = fmt;
    frame.IF_sourceFile = f;
    frame.IF_transferVMFile = vm;
    frame.IF_importOptions = MemAlloc(2, HF_SHARABLE, HAF_ZERO_INIT);
    e = imp(&frame, &res);
    *chain = res.TIR_transferVMChain;
    *cif = res.TIR_clipboardFormat;
    CHECK(res.TIR_manufacturerID == MANUFACTURER_ID_GEOWORKS);
    if (frame.IF_importOptions)
	MemFree(frame.IF_importOptions);
    FileClose(f, FALSE);
    return e;
}

int main(int argc, char **argv)
{
    static const char ini[] = "[system]\r\nvmdirtylimit = 0\r\n";
    static const char hpgl[] =
	"IN;SP1;PU0,0;PD1000,0,1000,1000,0,1000,0,0;PU;"
	"SP2;PU2000,2000;PD3000,3000;PU;";
    GeodeLoadError e;
    char *slash;
    GeodeHandle mdrv;
    VMChain chain;
    ClipboardItemFormat cif;
    word w[16], fmt = 99;
    const TranslationLibraryHeader *hdr;
    TransError te;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "VCIMPTOP");
    } else
	strcpy(top, "VCIMPTOP");
    ghal_fs_mkdir(top);
    Put("PRIVDATA", NULL, 0);
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("DOCUMENT", NULL, 0);
    Put("DOCUMENT/plot.plt", hpgl, sizeof(hpgl) - 1);
    Put("geos.ini", ini, sizeof(ini) - 1);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
#define REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size)
    REG(ui); REG(ruler); REG(color); REG(styles); REG(text); REG(spline);
    REG(bitmap); REG(grobj); REG(math); REG(ansic); REG(meta); REG(impex);
    REG(vcimpex);
    FileSetStandardPath(SP_VIDEO_DRIVERS);
    mdrv = GeodeUseDriver("vidmem.geo", VIDEO_PROTO_MAJOR,
			  VIDEO_PROTO_MINOR, &e);
    CHECK(mdrv != 0);
    GeodeSetDefaultDriver(GDDT_MEMORY_VIDEO, mdrv);
    FileSetStandardPath(SP_TOP);
    vm = VMOpen("VCIMP.VM", 0, VMO_CREATE_TRUNCATE, 0);
    CHECK(vm != 0);
    vcimpex = GeodeUseLibrary("vcimpex", 0, 0, &e);
    CHECK(vcimpex != 0);
    if (!vcimpex) {
	printf("vcimpex: GeodeLoadError %d\n", (int) e);
	return 1;
    }

    /* the header: graphics, two formats */
    hdr = ProcGetLibraryEntry(vcimpex, 9);
    CHECK(hdr != 0);
    if (hdr) {
	CHECK(hdr->TLH_numberOfFormats == 2);
    }
    /* the file's format is not told, export is not supported */
    te = ((TransGetFormatRoutine *) TR(TR_GET_FORMAT))(0, &fmt);
    CHECK(te == TE_NO_ERROR && fmt == (word) NO_IDEA_FORMAT);
    CHECK(((TransExportRoutine *) TR(TR_EXPORT)) != 0);

    /* a plotter file (format 1) */
    te = Import("plot.plt", 1, &chain, &cif);
    CHECK(te == TE_NO_ERROR);
    CHECK(cif == CIF_GRAPHICS_STRING);
    Count(VMCHAIN_GET_VM_BLOCK(chain));
    printf("hpgl: %u elements: polyline %u, line %u\n", total,
	   counts[GR_DRAW_POLYLINE], counts[GR_DRAW_LINE]);
    CHECK(counts[GR_DRAW_POLYLINE] >= 1);
    CHECK(counts[GR_DRAW_LINE] + counts[GR_DRAW_LINE_TO] >= 1);

    /* a metafile (format 0) */
    cgmLen = 0;
    memcpy(w, "\1t", 2);
    CgmEl(0, 1, w, 1);
    w[0] = 1;
    CgmEl(1, 1, w, 1);
    memcpy(w, "\1p", 2);
    CgmEl(0, 3, w, 1);
    w[0] = 0; w[1] = 0; w[2] = 1000; w[3] = 1000;
    CgmEl(2, 6, w, 4);
    CgmEl(0, 4, w, 0);
    w[0] = 100; w[1] = 100; w[2] = 600; w[3] = 100; w[4] = 600; w[5] = 500;
    CgmEl(4, 1, w, 6);
    w[0] = 1;
    CgmEl(5, 22, w, 1);
    w[0] = 200; w[1] = 200; w[2] = 800; w[3] = 700;
    CgmEl(4, 11, w, 4);
    CgmEl(0, 5, w, 0);
    CgmEl(0, 2, w, 0);
    Put("DOCUMENT/pic.cgm", cgm, cgmLen);
    te = Import("pic.cgm", 0, &chain, &cif);
    CHECK(te == TE_NO_ERROR);
    CHECK(cif == CIF_GRAPHICS_STRING);
    Count(VMCHAIN_GET_VM_BLOCK(chain));
    printf("cgm: %u elements: polyline %u, rect %u\n", total,
	   counts[GR_DRAW_POLYLINE],
	   counts[GR_DRAW_RECT] + counts[GR_FILL_RECT]);
    CHECK(counts[GR_DRAW_POLYLINE] >= 1);
    CHECK(counts[GR_DRAW_RECT] + counts[GR_FILL_RECT] >= 1);

    /* a format that does not exist */
    te = Import("pic.cgm", 7, &chain, &cif);
    CHECK(te == TE_INVALID_FORMAT);

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
