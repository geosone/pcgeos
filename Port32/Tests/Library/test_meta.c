/*
 * test_meta.c -- the meta drawing layer (Library/Breadbox/Meta, meta.lib,
 * the base of V-Convert) over GrObj: its commands draw into a gstring
 * (a line, a polyline, a rectangle, an ellipse, colors) and the converters
 * ReadHPGL and ReadCGM turn plotter and metafile files into the same
 * calls.  The gstring is read back element by element (Port32/ABI.md
 * 13ej).
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <Internal/videoDr.h>
#include <driver.h>
#include <gstring.h>
#include <graphics.h>
#include <heap.h>
#include <file.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char ui_geode[], ruler_geode[], color_geode[],
			   styles_geode[], text_geode[], spline_geode[],
			   bitmap_geode[], grobj_geode[], math_geode[],
			   ansic_geode[], meta_geode[], berkeley_fnt[],
			   vidmem_geode[];
extern const unsigned long ui_geode_size, ruler_geode_size,
			   color_geode_size, styles_geode_size,
			   text_geode_size, spline_geode_size,
			   bitmap_geode_size, grobj_geode_size,
			   math_geode_size, ansic_geode_size,
			   meta_geode_size, berkeley_fnt_size,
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

static GeodeHandle meta;

/* the library's routines by entry number (meta.gp) */
#define E(n)	ProcGetLibraryEntry(meta, (n))
enum { E_RAD, E_PHI, E_LINECOLOR, E_AREACOLOR, E_FILLRULE, E_LINESTYLE,
       E_LINEWIDTH, E_AREAFILL, E_LINEFILL, E_SETSCALING, E_GETSCALING,
       E_CLIPRECT, E_PATTERNBACK, E_TRANSPARENCY, E_LINE, E_POLYLINE,
       E_POLYGON, E_RECT, E_ELLIPSE, E_ELLIPTICALARC, E_ARC3, E_BEGINPATH,
       E_ENDPATH, E_TEXTAT, E_START, E_END, E_READHPGL, E_READCGM };

typedef word (*StartFn)(word, GStateHandle, optr, VMFileHandle);
typedef int (*EndFn)(void);
typedef void (*LineFn)(sword, sword, sword, sword);
typedef void (*ScaleFn)(sword, sword, sword, sword, word, word);
typedef void (*ColorFn)(ColorFlag, word, word, word);
typedef void (*RectFn)(sword, sword, sword, sword, Boolean, Boolean);
typedef void (*EllipseFn)(sword, sword, sword, sword, sword, Boolean, Boolean);
typedef void (*PolyFn)(Point *, word);
typedef int (*ReadFn)(FileHandle, word, Boolean (*)(word));

static word progress, progressMax;

static Boolean Progress(word pct)
{
    progress++;
    if (pct > progressMax)
	progressMax = pct;
    return FALSE;			/* go on */
}

/* the elements of a gstring, by opcode: how many of each; the total */
static word counts[256], total;
static void Count(GStateHandle gs)
{
    byte buf[256];
    word size;
    GStateHandle gstate = GrCreateState(0);
    GStringElement el;

    memset(counts, 0, sizeof(counts));
    total = 0;
    for (;;) {
	el = GrGetGStringElement(gstate, gs, sizeof(buf), buf, &size);
	if (getenv("META_DEBUG") && total < 6)
	    printf("  el %u size %u\n", (unsigned) el, size);
	if (el == GR_END_GSTRING)
	    break;
	total++;
	if ((unsigned) el < 256u)
	    counts[el]++;
	GrSetGStringPos(gs, GSSPT_SKIP_1, 1);
	if (total > 5000)
	    break;
    }
    GrDestroyState(gstate);
    for (size = 0; size < 256; size++)
	if (counts[size] && getenv("META_DEBUG"))
	    printf("    opcode %u: %u\n", size, counts[size]);
}

/* a gstring drawn by `draw', loaded back and counted */
static MemHandle blk;
static ChunkHandle ch;
static GStateHandle Begin(void)
{
    blk = MemAllocLMem(LMEM_TYPE_GENERAL, 0);
    return GrCreateGString(blk, GST_CHUNK, &ch);
}
static GStateHandle Reload(GStateHandle gs)
{
    CHECK(GrEndGString(gs) == GSET_NO_ERROR);
    GrDestroyGString(gs, 0, GSKT_LEAVE_DATA);
    return GrLoadGString(blk, GST_CHUNK, ch);
}

static void Unalign(byte *p, word v)
{
    p[0] = (byte) (v >> 8);		/* CGM words are big endian */
    p[1] = (byte) v;
}

/* a CGM element: class, id, the parameter words */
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

int main(int argc, char **argv)
{
    static const char ini[] =
	"[system]\r\nvmdirtylimit = 0\r\n";
    static const char hpgl[] =
	"IN;SP1;PU0,0;PD1000,0,1000,1000,0,1000,0,0;PU;"
	"SP2;PU2000,2000;PD3000,3000;PU;";
    GeodeLoadError e;
    GStateHandle gs;
    char *slash;
    Point pts[4] = { {10, 10}, {100, 10}, {100, 80}, {10, 80} };
    GeodeHandle mdrv;
    FileHandle f;
    word w[16];

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "METATOP");
    } else
	strcpy(top, "METATOP");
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
    REG(bitmap); REG(grobj); REG(math); REG(ansic); REG(meta);
    FileSetStandardPath(SP_VIDEO_DRIVERS);
    mdrv = GeodeUseDriver("vidmem.geo", VIDEO_PROTO_MAJOR,
			  VIDEO_PROTO_MINOR, &e);
    CHECK(mdrv != 0);
    GeodeSetDefaultDriver(GDDT_MEMORY_VIDEO, mdrv);
    FileSetStandardPath(SP_TOP);
    meta = GeodeUseLibrary("meta", 0, 0, &e);
    CHECK(meta != 0);
    if (!meta) {
	printf("meta: GeodeLoadError %d\n", (int) e);
	return 1;
    }

    if (getenv("META_DEBUG"))
	printf("opcodes: LINE %u LINE_TO %u MOVE_TO %u POLYLINE %u RECT %u ELLIPSE %u FILL_RECT %u POLYGON %u SET_LINE_COLOR %u\n", GR_DRAW_LINE, GR_DRAW_LINE_TO, GR_MOVE_TO, GR_DRAW_POLYLINE, GR_DRAW_RECT, GR_DRAW_ELLIPSE, GR_FILL_RECT, GR_FILL_POLYGON, GR_SET_LINE_COLOR);
    /* 1. the commands: a colored line, a polyline, a rectangle, an ellipse */
    gs = Begin();
    ((StartFn) E(E_START))(0, gs, 0, 0);
    /* the world of the drawing and its size on the page (what the
     * converters set first) */
    ((ScaleFn) E(E_SETSCALING))(0, 0, 1000, 1000, 500, 500);
    ((ColorFn) E(E_LINECOLOR))(CF_RGB, 255, 0, 0);
    ((LineFn) E(E_LINE))(0, 0, 100, 0);
    ((PolyFn) E(E_POLYLINE))(pts, 4);
    ((RectFn) E(E_RECT))(20, 20, 200, 120, TRUE, TRUE);
    ((EllipseFn) E(E_ELLIPSE))(150, 150, 40, 20, 0, TRUE, TRUE);
    ((EndFn) E(E_END))();
    gs = Reload(gs);
    Count(gs);
    GrDestroyGString(gs, 0, GSKT_LEAVE_DATA);
    printf("commands: %u elements: line %u, polyline %u, rect %u, fill rect %u, "
	   "ellipse %u, fill ellipse %u, line color %u\n", total,
	   counts[GR_DRAW_LINE], counts[GR_DRAW_POLYLINE],
	   counts[GR_DRAW_RECT], counts[GR_FILL_RECT], counts[GR_DRAW_ELLIPSE],
	   counts[GR_FILL_ELLIPSE], counts[GR_SET_LINE_COLOR] +
	   counts[GR_SET_LINE_COLOR_MAP]);
    /* (the line and the polyline after it come out as one polyline: the
     * layer joins lines that follow each other) */
    CHECK(counts[GR_DRAW_POLYLINE] >= 1);
    CHECK(counts[GR_DRAW_RECT] + counts[GR_FILL_RECT] >= 1);
    CHECK(counts[GR_DRAW_ELLIPSE] + counts[GR_FILL_ELLIPSE] >= 1);
    MemFree(blk);

    /* 2. a plotter file */
    gs = Begin();
    ((StartFn) E(E_START))(0, gs, 0, 0);
    FileSetCurrentPath(SP_TOP, "DOCUMENT");
    f = FileOpen("plot.plt", FILE_ACCESS_R | FILE_DENY_NONE);
    CHECK(f != 0);
    progress = progressMax = 0;
    CHECK(((ReadFn) E(E_READHPGL))(f, 0, Progress) == 0);
    FileClose(f, FALSE);
    ((EndFn) E(E_END))();
    gs = Reload(gs);
    Count(gs);
    GrDestroyGString(gs, 0, GSKT_LEAVE_DATA);
    printf("hpgl: %u elements: line %u, polyline %u, line color %u\n", total,
	   counts[GR_DRAW_LINE], counts[GR_DRAW_POLYLINE],
	   counts[GR_SET_LINE_COLOR] + counts[GR_SET_LINE_COLOR_MAP]);
    CHECK(counts[GR_DRAW_POLYLINE] >= 1);
    CHECK(counts[GR_DRAW_LINE] + counts[GR_DRAW_LINE_TO] >= 1);
    MemFree(blk);

    /* 3. a metafile: begin metafile/picture, a polyline, a rectangle */
    cgmLen = 0;
    memcpy(w, "\1t", 2);
    CgmEl(0, 1, w, 1);			/* BEGIN METAFILE "t" */
    w[0] = 1;
    CgmEl(1, 1, w, 1);			/* METAFILE VERSION 1 */
    memcpy(w, "\1p", 2);
    CgmEl(0, 3, w, 1);			/* BEGIN PICTURE "p" */
    w[0] = 0; w[1] = 0; w[2] = 1000; w[3] = 1000;
    CgmEl(2, 6, w, 4);			/* VDC EXTENT */
    CgmEl(0, 4, w, 0);			/* BEGIN PICTURE BODY */
    w[0] = 100; w[1] = 100; w[2] = 600; w[3] = 100; w[4] = 600; w[5] = 500;
    CgmEl(4, 1, w, 6);			/* POLYLINE */
    w[0] = 1;
    CgmEl(5, 22, w, 1);			/* INTERIOR STYLE solid (else the rectangle has neither fill nor edge) */
    w[0] = 200; w[1] = 200; w[2] = 800; w[3] = 700;
    CgmEl(4, 11, w, 4);			/* RECTANGLE */
    CgmEl(0, 5, w, 0);			/* END PICTURE */
    CgmEl(0, 2, w, 0);			/* END METAFILE */
    Put("DOCUMENT/pic.cgm", cgm, cgmLen);
    gs = Begin();
    ((StartFn) E(E_START))(0, gs, 0, 0);
    FileSetCurrentPath(SP_TOP, "DOCUMENT");
    f = FileOpen("pic.cgm", FILE_ACCESS_R | FILE_DENY_NONE);
    CHECK(f != 0);
    CHECK(((ReadFn) E(E_READCGM))(f, 0, Progress) == 0);
    FileClose(f, FALSE);
    ((EndFn) E(E_END))();
    gs = Reload(gs);
    Count(gs);
    GrDestroyGString(gs, 0, GSKT_LEAVE_DATA);
    printf("cgm: %u elements: polyline %u, rect %u, fill rect %u\n", total,
	   counts[GR_DRAW_POLYLINE], counts[GR_DRAW_RECT],
	   counts[GR_FILL_RECT]);
    CHECK(counts[GR_DRAW_POLYLINE] >= 1);
    CHECK(counts[GR_DRAW_RECT] + counts[GR_FILL_RECT] >= 1);
    MemFree(blk);

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
