/*
 * test_vconvert.c -- V-Convert (Appl/Breadbox/VConvert, vconvert.app, the
 * Breadbox vector converter), started as the UI starts an application:
 * booted with the Motif specific UI on the host video driver,
 * "[ui] execOnStartup = vconvert".  The test driver vctest
 * (Geode/vctest.goc) does what a user does: chooses the format (HPGL or
 * CGM) and the options, picks a file of the DOCUMENT directory in the file
 * selector, presses Convert (the application reads the file with the meta
 * layer, meta.lib, into a graphics string, or with "Create Editable
 * Objects" into GrObj objects on a GrObj body and makes both transfer
 * formats of it: the C of asmtools/asmtoolsManager.asm), copies the image
 * to the clipboard and counts it element by element.  The counts are
 * those of the same file converted directly on the meta layer (the 16-bit
 * logic: the same library calls the application makes without its UI).
 * Port32/ABI.md 13ek.
 *
 * APPS_SHOT=<file>: the screen as a PPM once the last image is shown.
 */
#define _GNU_SOURCE		/* (setenv) */
#include "kernelC.h"
#include <initfile.h>
#include <sysstats.h>
#include <system.h>
#include "ghal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define APPS_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(compress) X(spline) X(bitmap) \
    X(grobj) X(meta) X(vctest) X(vconvert)
#define APPS_DECL(n) APPS_DECL_(n)
#define APPS_DECL_(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
APPS_EMBEDDED(APPS_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as vctest.goc */
enum { C_TOTAL, C_POLYLINE, C_LINE, C_RECT, C_ELLIPSE, C_COLOR, C_ARC,
       C_POLYGON, C_N };
typedef struct {
    GeodeHandle	VCS_process;
    word	VCS_attached;
    word	VCS_vals[16];
    char	VCS_name[40];
    word	VCS_format;
    word	VCS_options;
    word	VCS_result[C_N];
    word	VCS_ref[C_N];
    word	VCS_grobjFormat;
    word	VCS_formats;
    short	VCS_bounds[4];
} VCState;

/* the conversion options (meta.h) */
#define SETTINGS_DOTEXT       1
#define SETTINGS_CREATE_GROBJ 2
#define SETTINGS_OPT_SPLINES  4
#define SETTINGS_DOARCS       32768
#define FORMAT_HPGL 1
#define FORMAT_CGM  2

static int fails;

static void Check(int ok, int line, const char *what)
{
    if (!ok) {
	fails++;
	printf("FAIL line %d: %s\n", line, what);
    }
}
#define CHECK(c) Check(!!(c), __LINE__, #c)

#define WAIT_FOR(cond) \
    do { int n_; for (n_ = 0; n_ < 500 && !(cond); n_++) TimerSleep(1); \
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
    while (done < size) {
	size_t n = 0;

	if (ghal_fs_write(f, (const char *) data + done, size - done, &n) !=
	    GHAL_OK || !n)
	    break;
	done += n;
    }
    CHECK(done == size);
    ghal_fs_close(f);
}

static void ClearDir(const char *dirName)
{
    char path[300], name[260], file[600];
    ghal_dir *dir;
    ghal_fs_info info;

    snprintf(path, sizeof(path), "%s%c%s", top, sep, dirName);
    if (ghal_fs_opendir(path, &dir) != GHAL_OK)
	return;
    while (ghal_fs_readdir(dir, name, sizeof(name), &info) == GHAL_OK) {
	if (name[0] == '.')
	    continue;
	snprintf(file, sizeof(file), "%s%c%s", path, sep, name);
	(void) ghal_fs_delete(file);
    }
    ghal_fs_closedir(dir);
}

/* a directory and all in it gone (a run of this test begins on an empty
 * tree) */
static void RemoveTree(const char *path)
{
    char name[260], file[600];
    ghal_dir *dir;
    ghal_fs_info info;

    if (ghal_fs_opendir(path, &dir) == GHAL_OK) {
	while (ghal_fs_readdir(dir, name, sizeof(name), &info) == GHAL_OK) {
	    if (name[0] == '.')
		continue;
	    snprintf(file, sizeof(file), "%s%c%s", path, sep, name);
	    if (info.attrs & GHAL_FS_ATTR_DIR)
		RemoveTree(file);
	    else
		(void) ghal_fs_delete(file);
	}
	ghal_fs_closedir(dir);
    }
    (void) ghal_fs_rmdir(path);
}

static GeodeHandle Find(const char *name)
{
    return GeodeFind(name, GEODE_NAME_SIZE, 0, 0);
}

#define SCR_W 640
#define SCR_H 480
static uint32_t screen[SCR_W * SCR_H];

static void Shot(void)
{
    const char *f = getenv("APPS_SHOT");
    FILE *o;
    int x, y;

    if (!f)
	return;
    TimerSleep(30);
    ghal_display_read_back_rect(0, 0, SCR_W, SCR_H, screen);
    o = fopen(f, "wb");
    if (!o)
	return;
    fprintf(o, "P6\n%d %d\n255\n", SCR_W, SCR_H);
    for (y = 0; y < SCR_H; y++)
	for (x = 0; x < SCR_W; x++) {
	    unsigned long p = screen[y * SCR_W + x];

	    fputc((int) (p >> 16) & 0xff, o);
	    fputc((int) (p >> 8) & 0xff, o);
	    fputc((int) p & 0xff, o);
	}
    fclose(o);
}

/* a CGM element: class, id, the parameter words (big endian) */
static unsigned cgmLen;
static unsigned char cgm[512];
static void CgmEl(unsigned cls, unsigned id, const unsigned short *w,
		  unsigned n)
{
    unsigned i, len = n * 2;
    unsigned h = (cls << 12) | (id << 5) | len;

    cgm[cgmLen++] = (unsigned char) (h >> 8);
    cgm[cgmLen++] = (unsigned char) h;
    for (i = 0; i < n; i++) {
	cgm[cgmLen++] = (unsigned char) (w[i] >> 8);
	cgm[cgmLen++] = (unsigned char) w[i];
    }
}

static void MakeCgm(void)
{
    unsigned short w[16];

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
    CgmEl(5, 22, w, 1);			/* INTERIOR STYLE solid */
    w[0] = 200; w[1] = 200; w[2] = 800; w[3] = 700;
    CgmEl(4, 11, w, 4);			/* RECTANGLE */
    CgmEl(0, 5, w, 0);			/* END PICTURE */
    CgmEl(0, 2, w, 0);			/* END METAFILE */
}

static const char *const kind[C_N] = { "total", "polyline", "line", "rect",
				       "ellipse", "color", "arc", "polygon" };

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = " "vconvert" "\r\n"
	"[screen 0]\r\ndriver = hostvid\r\n"
	"device = Host Display: 640x480\r\n"
	"[input]\r\nkeyboardOnly = false\r\n"
	"[uiFeatures]\r\nexpressOptions = 4041\r\n"
	"docControlOptions = 0\r\nlaunchOptions = 32768\r\n"
	"launchModel = 2\r\nlaunchLevel = 3\r\nwindowOptions = 2048\r\n"
	"helpOptions = 0\r\n"
	"[motif options]\r\ntaskBarEnabled = true\r\n"
	"taskBarPosition = 2\r\ntaskBarAutoHide = false\r\n"
	"taskBarMovable = false\r\nbuttonInvertDelay = 6\r\n"
	"activetitlebarcolor = 8\r\nclickSounds = false\r\n"
	"rightClickHelp = true\r\ngadgetRepeatDelay = 18\r\n"
	"scrollArrowSize = 12\r\nhelpbgColor = 254\r\nselectColor = 135\r\n"
	/* (never the host's printers) */
	"[spool]\r\nhostPrinters = false\r\n";
    static const char hpgl[] =
	"IN;SP1;PU0,0;PD1000,0,1000,1000,0,1000,0,0;PU;"
	"SP2;PU2000,2000;PD3000,3000;PU;";
    static const struct {
	const char *file;
	int format;
	unsigned options;
	const char *what;
    } runs[] = {
	{ "plot.plt", FORMAT_HPGL, SETTINGS_DOTEXT | SETTINGS_DOARCS,
	  "HPGL as a gstring" },
	{ "pic.cgm", FORMAT_CGM, SETTINGS_DOTEXT | SETTINGS_DOARCS,
	  "CGM as a gstring" },
	{ "pic.cgm", FORMAT_CGM,
	  SETTINGS_DOTEXT | SETTINGS_DOARCS | SETTINGS_CREATE_GROBJ,
	  "CGM as GrObj objects" },
	{ "plot.plt", FORMAT_HPGL,
	  SETTINGS_DOTEXT | SETTINGS_DOARCS | SETTINGS_CREATE_GROBJ,
	  "HPGL as GrObj objects" },
    };
    GeodeLoadError e;
    char *slash;
    GeodeHandle app, drv;
    VCState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    char name[GEODE_NAME_SIZE + 1];
    int i, j, k;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
#ifdef __linux__
    setenv("GEOS_DISPLAY", "window", 1);
#endif
    strncpy(top, argv[0], sizeof(top) - 16);
    top[sizeof(top) - 16] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "ATvconv");
    } else
	strcpy(top, "ATvconv");
    RemoveTree(top);
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
    }
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/compress.geo", compress_geode, compress_geode_size);
    Put("SYSTEM/spool.geo", spool_geode, spool_geode_size);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/SPOOL", NULL, 0);
    Put("PRIVDATA/WASTE", NULL, 0);
    Put("PRIVDATA/STATE", NULL, 0);
    ClearDir("PRIVDATA/STATE");
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("DOCUMENT/plot.plt", hpgl, sizeof(hpgl) - 1);
    MakeCgm();
    Put("DOCUMENT/pic.cgm", cgm, cgmLen);
    Put("geos.ini", ini, sizeof(ini) - 1);
#define APPS_REG(n) APPS_REG_(n)
#define APPS_REG_(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    APPS_EMBEDDED(APPS_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    CHECK(SysGetInfo(SGIT_UI_PROCESS) != 0);
    snprintf(name, sizeof(name), "%-8s", "vconvert");
    WAIT_FOR(Find(name));
    app = Find(name);
    printf("%s: %s\n", name, app ? "loaded" : "NOT LOADED");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("vctest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->VCS_attached);

#define V(i)	(st->VCS_vals[i])
#define POLL(n, cond, tries) \
    for (k = 0; k < (tries); k++) { TimerSleep(5); step(n); if (cond) break; }

    /* the window up */
    POLL(1, V(0), 600);
    printf("window up: %u\n", V(0));
    CHECK(V(0));

    for (i = 0; i < (int) (sizeof(runs) / sizeof(runs[0])); i++) {
	int grobj = (runs[i].options & SETTINGS_CREATE_GROBJ) != 0;

	memset(st->VCS_name, 0, sizeof(st->VCS_name));
	strcpy(st->VCS_name, runs[i].file);
	st->VCS_format = (word) runs[i].format;
	st->VCS_options = (word) runs[i].options;
	/* the format and the options chosen */
	step(2);
	CHECK(V(0));
	/* the file picked (the file selector reads the directory) */
	POLL(3, V(0), 600);
	printf("%s: %s selected %u\n", runs[i].what, runs[i].file, V(0));
	CHECK(V(0));
	/* Convert */
	step(4);
	CHECK(V(0));
	/* the image shown */
	POLL(5, V(0), 1200);
	printf("%s: image shown %u\n", runs[i].what, V(0));
	CHECK(V(0));
	/* the application's Copy, counted */
	TimerSleep(20);
	step(7);
	printf("%s: clipboard read %u, formats %u, grobj format %u\n",
	       runs[i].what, V(0), st->VCS_formats, st->VCS_grobjFormat);
	CHECK(V(0));
	CHECK(st->VCS_formats == (grobj ? 2u : 1u));
	CHECK(st->VCS_grobjFormat == (grobj ? 1u : 0u));
	/* the same file converted directly */
	step(8);
	printf("%s: direct conversion %u\n", runs[i].what, V(0));
	CHECK(V(0));
	for (j = 0; j < C_N; j++)
	    printf("  %-8s application %u, direct %u\n", kind[j],
		   st->VCS_result[j], st->VCS_ref[j]);
	CHECK(st->VCS_ref[C_TOTAL] > 0);
	CHECK(st->VCS_result[C_TOTAL] > 0);
	if (!grobj) {
	    /* the gstring of the application is the one of the layer */
	    for (j = 0; j < C_N; j++)
		CHECK(st->VCS_result[j] == st->VCS_ref[j]);
	} else {
	    /* the objects make the shapes of the file again */
	    CHECK(st->VCS_result[C_POLYLINE] + st->VCS_result[C_LINE] +
		  st->VCS_result[C_RECT] >= 1);
	}
	if (i == (int) (sizeof(runs) / sizeof(runs[0])) - 1)
	    Shot();
    }

    /* quit */
    step(20);
    WAIT_FOR(!Find(name));
    printf("quit: gone %u\n", !Find(name));
    CHECK(!Find(name));

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("vctest  "));
    CHECK(!Find("vctest  "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
