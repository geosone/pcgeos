/*
 * test_geodex.c -- GeoDex ("Contacts", Appl/GeoDex), started as the UI
 * starts an application (as test_scrapbook.c the Scrapbook): booted with
 * the Motif specific UI on the host video driver, "[ui] execOnStartup =
 * geodex".  The test driver dextest (Geode/dextest.goc), a process of its
 * own, sends GeoDex's objects what the user would: two records typed and
 * saved with New, sorted, Previous and Next, View > Both, the records
 * exported and imported into a new document, saved, closed, opened
 * again, quit.
 *
 * GEODEX_SHOT=<file with %d>: the screen (640x480) as a PPM at the steps
 * of GEODEX_SHOT_AT (several separated by commas, "all": every step that
 * has a shot).
 *
 * "doc16" (app.geodex.doc16): the same on an empty document the 16-bit
 * GeoDex wrote (Data/contacts16.000): read, the records added, saved
 * as the 16-bit format (dxref-cmp.sh DXREF_DOC shows them in the
 * original).
 *
 * GEODEX_DOC=<file>: that document (e.g. one the 16-bit GeoDex wrote)
 * opened instead of a new one; the records it has come before the
 * test's two.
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

#define DX_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(impex) X(ansic) X(geodex) X(dextest) X(ssmeta) \
    X(compress) X(convert)
#define DX_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
DX_EMBEDDED(DX_DECL)
extern const unsigned char berkeley_fnt[];
/* an empty "My Contacts" as the 16-bit GeoDex wrote it (Data/) */
extern const unsigned char contacts16_doc[];
extern const unsigned long contacts16_doc_size;
extern const unsigned long berkeley_fnt_size;

/* as dextest.goc */
typedef struct {
    GeodeHandle	DXTS_process;
    word	DXTS_attached;
    word	DXTS_checks, DXTS_fails, DXTS_failLine;
    word	DXTS_failLines[32];
    word	DXTS_vals[16];
    char	DXTS_text[64];
} DXTState;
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

/* the files of an earlier run gone from a directory of the top (the
 * runs share it): the documents, the state files */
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

/* GEODEX_DOC: a document (with its GEOS header, as a 16-bit GEOS
 * wrote it) as DOCUMENT\My Contacts, the default document GeoDex opens */
static void PutDoc(const char *file)
{
    static char buf[65536];
    FILE *f;
    size_t n;

    if (!file || !*file)
	return;
    f = fopen(file, "rb");
    CHECK(f != NULL);
    if (!f)
	return;
    n = fread(buf, 1, sizeof(buf), f);
    fclose(f);
    CHECK(n > 0 && n < sizeof(buf));
    Put("DOCUMENT/My Contacts", buf, n);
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
    const char *f = getenv("GEODEX_SHOT"), *at = getenv("GEODEX_SHOT_AT");
    char name[400];
    FILE *o;
    int x, y, w = 640, h = 480;

    if (!f || (at && !ShotAt(at, step)))
	return;
    TimerSleep(30);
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

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = geodex\r\n"
	"[screen 0]\r\ndriver = hostvid\r\n"
	"device = Host Display: 640x480\r\n"
	"[input]\r\nkeyboardOnly = false\r\n"
	/* the features of the DOS reference (the ensemble target) */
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
    DXTState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    int i;

    setvbuf(stdout, NULL, _IONBF, 0);
#ifdef __linux__
    /* a screen of 640x480 whatever the X server's size (as the DOS
     * reference shots): a window, not the whole screen */
    setenv("GEOS_DISPLAY", "window", 1);
#endif
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "DXTOP");
    } else
	strcpy(top, "DXTOP");
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
    }
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    /* GeoDex's noload library, loaded from SP_SYSTEM: the 1.X
     * document converter; compress (help files) */
    Put("SYSTEM/compress.geo", compress_geode, compress_geode_size);
    Put("SYSTEM/convert.geo", convert_geode, convert_geode_size);
    /* the spooler, loaded by the UI as an application from SP_SYSTEM */
    Put("SYSTEM/spool.geo", spool_geode, spool_geode_size);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/SPOOL", NULL, 0);
    Put("PRIVDATA/STATE", NULL, 0);
    ClearDir("PRIVDATA/STATE");
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    ClearDir("DOCUMENT");
    if (argc > 1 && !strcmp(argv[1], "doc16"))
	Put("DOCUMENT/My Contacts", contacts16_doc, contacts16_doc_size);
    else
	PutDoc(getenv("GEODEX_DOC"));
    Put("geos.ini", ini, sizeof(ini) - 1);
#define DX_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    DX_EMBEDDED(DX_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("geodex  "));
    app = Find("geodex  ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("dextest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->DXTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->DXTS_vals[i])

    /* 1. up: the primary, the card, a document with its map */
    POLL(1, V(0) && V(1) == 1 && V(2) && V(4) && V(5));
    printf("up: primary %u, documents %u, map %u, records %u, name field "
	   "%u, letter tabs %u\n", V(0), V(1), V(2), V(3), V(4), V(5));
    CHECK(V(0) && V(1) == 1 && V(2) && V(3) == 0 && V(4) && V(5));
    Shot(1);
    /* 2.-3. a record typed and saved with New */
    step(2);
    /* (step 3 run once first: its condition holds before it ran) */
    step(3);
    POLL(3, !V(2));
    printf("new: field cleared %u\n", !V(2));
    CHECK(!V(2));
    /* 4.-5. a second record: sorted before the first */
    step(4);
    step(5);
    printf("second: name field \"%s\"\n", st->DXTS_text);
    /* 6.-9. Previous, Next: a record on the card */
    step(6);
    POLL(7, V(0) && V(1));
    printf("previous: \"%s\" (the last) %u\n", st->DXTS_text, V(1));
    CHECK(V(0) && V(1));
    Shot(7);
    step(8);
    POLL(9, V(0) && V(1));
    printf("next: \"%s\" (the first) %u\n", st->DXTS_text, V(1));
    CHECK(V(0) && V(1));
    /* 10.-11. View > Both: the name list, two records, the one on
     * the card (Adams, Bob, the first) selected */
    step(10);
    POLL(11, V(0) && V(1) == 2);
    printf("both view: list %u, records %u, selected %u\n", V(0), V(1),
	   V(2));
    CHECK(V(0) && V(1) == 2 && V(2) == 0);
    Shot(11);
    /* 30.-31. exported as the export control asks: an ssmeta item */
    step(30);
    POLL(31, V(0) && V(1));
    printf("export: done %u, item %u\n", V(0), V(1));
    CHECK(V(0) && V(1));
    /* 12. saved and closed */
    step(12);
    printf("save and close: saved %u, attrs %#x, close %u, documents %u\n",
	   V(0), V(1), V(2), V(3));
    printf("release: GeoDex %u.x.x.%u, the document's the same %u\n", V(4),
	   V(5), V(6));
    CHECK(V(4) && V(6));
    /* 32.-34. imported into a new document (the document group, the
     * document, GeoDex's MSG_META_DOC_OUTPUT_IMPORT_FILE): the two
     * records; the name field's selection into a block (the calendar
     * lookup's MSG_VIS_TEXT_GET_SELECTION_BLOCK); saved and closed */
    step(32);
    step(33);
    POLL(33, V(0) == 1 && V(1) == 2 && V(2));
    printf("import: documents %u, records %u, card \"%s\", selection "
	   "length %u, same %u\n", V(0), V(1), st->DXTS_text, V(3), V(4));
    CHECK(V(0) == 1 && V(1) == 2 && V(2) && V(3) == V(2) && V(4));
    Shot(33);
    step(34);
    printf("import closed: saved %u, close %u, documents %u\n", V(0),
	   V(1), V(2));
    CHECK(V(0) && V(1) == 0 && V(2) == 0);	/* (close: DQS_OK) */
    /* 13.-14. opened again: the two records from the file */
    step(13);
    POLL(14, V(0) == 2 && V(1) == 2 && V(2));
    printf("reopen: records %u, list %u, card \"%s\"\n", V(0), V(1),
	   st->DXTS_text);
    CHECK(V(0) == 2 && V(1) == 2 && V(2));
    Shot(14);
    /* 20. quit: GeoDex goes */
    step(20);
    WAIT_FOR(!Find("geodex  "));
    Shot(21);
    printf("quit: GeoDex gone %u\n", !Find("geodex  "));
    CHECK(!Find("geodex  "));

    printf("geode checks: %u, failed %u (first at dextest.goc line %u)\n",
	   st->DXTS_checks, st->DXTS_fails, st->DXTS_failLine);
    for (i = 0; i < st->DXTS_fails && i < 32; i++)
	printf("  failed: dextest.goc line %u\n", st->DXTS_failLines[i]);
    CHECK(!st->DXTS_fails);

    /* the driver goes; GeoDex was the last application: the UI shuts
     * down by itself */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("dextest "));
    CHECK(!Find("dextest "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
