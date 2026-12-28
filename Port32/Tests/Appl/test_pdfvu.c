/*
 * test_pdfvu.c -- the PDF Viewer (Appl/PDFViewer, pdfvu.app) with its
 * test documents (Appl/PDFViewer/testdocs), started as the UI starts an
 * application (as test_geofile.c): booted with the Motif specific UI on
 * the host video driver, "[ui] execOnStartup = pdfvu".  The test driver
 * pdftest (Geode/pdftest.goc), a process of its own, sends the viewer's
 * objects what the user would: each document opened from the DOCUMENT
 * directory (PDFnn.PDF), File > Document Info for the page count the
 * engine found, the document closed; the screen is looked at (the page
 * drawn: the white of the page and the dark of its text on the screen), and the
 * viewer quit.
 *
 * PDFVU_SHOT=<file with %d>: the screen (640x480) as a PPM after each
 * document (several documents: PDFVU_SHOT_AT=1,3 or "all").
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

#define PV_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) X(color) \
    X(spool) X(math) \
    X(ansic) X(compress) X(convert) X(zlib) X(ijgjpeg) X(pdfvu) X(pdftest)
#define PV_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
PV_EMBEDDED(PV_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;
#define PV_DOC(X) X(01) X(02) X(03) X(04) X(05) X(06) X(07) X(08) X(09) X(10)
#define NPLAIN 9		/* (the 10th has a password) */
#define PV_DOCDECL(n) extern const unsigned char pdfdoc##n[]; \
    extern const unsigned long pdfdoc##n##_size;
PV_DOC(PV_DOCDECL)

/* as pdftest.goc */
typedef struct {
    GeodeHandle	PDTS_process;
    word	PDTS_attached;
    word	PDTS_checks, PDTS_fails, PDTS_failLine;
    word	PDTS_failLines[32];
    word	PDTS_vals[16];
    char	PDTS_text[64];
    char	PDTS_name[16];
} PDTState;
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
    ghal_fs_write(f, data, size, &done);
    CHECK(done == size);
    ghal_fs_close(f);
}

/* the files of an earlier run gone from a directory of the top */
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

static GeodeHandle Find(const char *name)
{
    return GeodeFind(name, GEODE_NAME_SIZE, 0, 0);
}

static int ShotAt(const char *at, int step)
{
    if (!strcmp(at, "all"))
	return 1;
    while (*at) {
	if (atoi(at) == step)
	    return 1;
	while (*at && *at != ',')
	    at++;
	if (*at)
	    at++;
    }
    return 0;
}

static void Shot(int step)
{
    const char *f = getenv("PDFVU_SHOT"), *at = getenv("PDFVU_SHOT_AT");
    char name[400];
    FILE *o;
    int x, y, w = 640, h = 480;

    if (!f || (at && !ShotAt(at, step)))
	return;
    snprintf(name, sizeof(name), f, step);
    o = fopen(name, "wb");
    if (!o)
	return;
    fprintf(o, "P6\n%d %d\n255\n", w, h);
    for (y = 0; y < h; y++)
	for (x = 0; x < w; x++) {
	    unsigned long p = ghal_display_read_back(x, y);

	    fputc((int) (p >> 16) & 0xff, o);
	    fputc((int) (p >> 8) & 0xff, o);
	    fputc((int) p & 0xff, o);
	}
    fclose(o);
}

/* the page on the screen: in the strip left of the dialog that stays
 * after a close (Open), x 28..176, y 90..390 of the screen (every fourth
 * pixel; a read back is slow), the white of the page and the dark of
 * its text and lines */
static void Page(unsigned *white, unsigned *dark)
{
    int x, y;

    *white = *dark = 0;
    for (y = 90; y < 390; y += 4)
	for (x = 28; x < 176; x += 4) {
	    unsigned long p = ghal_display_read_back(x, y);
	    unsigned r = (unsigned) (p >> 16) & 0xff,
		     g = (unsigned) (p >> 8) & 0xff, b = (unsigned) p & 0xff;

	    if (r > 240 && g > 240 && b > 240)
		(*white)++;
	    else if (r < 96 && g < 96 && b < 96)
		(*dark)++;
	}
}

static const struct {
    const char *name;		/* in DOCUMENT */
    const unsigned char *data;
    const unsigned long *size;
    unsigned pages;		/* the page count of the file */
} docs[] = {
#define PV_ROW(n) { "PDF" #n ".PDF", pdfdoc##n, &pdfdoc##n##_size, 0 },
    PV_DOC(PV_ROW)
};
static const unsigned pagesOf[] = { 3, 1, 2, 3, 3, 2, 10, 2, 2, 2 };

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = pdfvu\r\n"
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
    GeodeLoadError e;
    char *slash;
    GeodeHandle ui, app, drv;
    PDTState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    int i, d;
    unsigned white = 0, dark = 0;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
#ifdef __linux__
    setenv("GEOS_DISPLAY", "window", 1);
#endif
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "PVTOP");
    } else
	strcpy(top, "PVTOP");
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
    Put("SYSTEM/convert.geo", convert_geode, convert_geode_size);
    Put("SYSTEM/spool.geo", spool_geode, spool_geode_size);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/SPOOL", NULL, 0);
    Put("PRIVDATA/STATE", NULL, 0);
    Put("PRIVDATA/WASTE", NULL, 0);	/* the temporary files of the engine */
    ClearDir("PRIVDATA/STATE");
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    ClearDir("DOCUMENT");
    for (d = 0; d < (int) (sizeof(docs) / sizeof(docs[0])); d++) {
	char rel[40];

	snprintf(rel, sizeof(rel), "DOCUMENT/%s", docs[d].name);
	Put(rel, docs[d].data, *docs[d].size);
    }
    Put("geos.ini", ini, sizeof(ini) - 1);
#define PV_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    PV_EMBEDDED(PV_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("pdfvu   "));
    app = Find("pdfvu   ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("pdftest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->PDTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(30); step(s); } } while (0)
#define V(i)	(st->PDTS_vals[i])

    /* 1. up: the primary */
    POLL(1, V(2));
    printf("up: app state %#x, documents %u, primary %u\n", V(0), V(1), V(2));
    CHECK(V(2));
    TimerSleep(30);
    Page(&white, &dark);
    Shot(0);
    printf("empty viewer: %u white, %u dark samples\n", white, dark);

    /* 2.-5. each document: opened, its page count, drawn, closed */
    for (d = 0; d < NPLAIN; d++) {

	strcpy(st->PDTS_name, docs[d].name);
	step(2);
	POLL(3, V(0) == 1 && V(1));
	printf("%s: documents %u, open %u, attrs %#x\n", docs[d].name, V(0),
	       V(1), V(2));
	CHECK(V(0) == 1 && V(1));
	white = dark = 0;
	for (i = 0; i < 20 && (white < 400 || dark < 8); i++) {
	    TimerSleep(30);
	    Page(&white, &dark);
	}
	Shot(d + 1);
	step(4);
	printf("  pages \"%s\" (%u), expected %u; page %u white, %u dark "
	       "samples\n", st->PDTS_text, V(1), pagesOf[d], white, dark);
	CHECK(V(1) == pagesOf[d]);
	CHECK(white >= 400 && dark >= 8);
	step(5);
	CHECK(V(0) == 0);
    }
    /* 7.-10. the document with a password: the box asks, a wrong password
     * is asked again, the right one ("user") opens it (2 pages) */
    strcpy(st->PDTS_name, docs[9].name);
    step(7);
    POLL(8, V(0));
    printf("%s: password box up %u\n", docs[9].name, V(0));
    CHECK(V(0));
    strcpy(st->PDTS_name, "xx");
    step(9);
    step(10);
    TimerSleep(30);
    step(8);
    printf("  wrong password: box still up %u\n", V(0));
    CHECK(V(0));
    strcpy(st->PDTS_name, "user");
    step(9);
    step(10);
    POLL(3, V(0) == 1 && V(1));
    printf("  right password: documents %u, open %u\n", V(0), V(1));
    CHECK(V(0) == 1 && V(1));
    step(4);
    printf("  pages \"%s\" (%u), expected %u\n", st->PDTS_text, V(1),
	   pagesOf[9]);
    CHECK(V(1) == pagesOf[9]);
    step(5);
    CHECK(V(0) == 0);
    /* 6. quit */
    step(6);
    WAIT_FOR(!Find("pdfvu   "));
    printf("quit: PDF Viewer gone %u\n", !Find("pdfvu   "));
    CHECK(!Find("pdfvu   "));

    printf("geode checks: %u, failed %u (first at pdftest.goc line %u)\n",
	   st->PDTS_checks, st->PDTS_fails, st->PDTS_failLine);
    for (i = 0; i < st->PDTS_fails && i < 32; i++)
	printf("  failed: pdftest.goc line %u\n", st->PDTS_failLines[i]);
    CHECK(!st->PDTS_fails);

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("pdftest "));
    CHECK(!Find("pdftest "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
