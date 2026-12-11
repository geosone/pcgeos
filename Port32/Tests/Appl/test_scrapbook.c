/*
 * test_scrapbook.c -- the Scrapbook (Appl/ScrapBk), started as the UI
 * starts an application (as test_geowrite.c GeoWrite): booted with the
 * Motif specific UI on the host video driver, "[ui] execOnStartup =
 * scrapbk".  The test driver sbtest (Geode/sbtest.goc), a process of its
 * own, puts text on the clipboard and sends the Scrapbook's objects what
 * the user would: paste, paste at end, next, a scrap renamed, previous,
 * copy, delete, the document saved, closed and opened again, quit.
 *
 * SCRAPBOOK_SHOT=<file with %d>: the screen (640x480) as a PPM at the
 * steps of SCRAPBOOK_SHOT_AT (several separated by commas, "all": every
 * step that has a shot).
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

#define SB_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(impex) X(ansic) X(scrapbk) X(sbtest) \
    X(compress) X(convert)
#define SB_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
SB_EMBEDDED(SB_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as sbtest.goc */
typedef struct {
    GeodeHandle	SBTS_process;
    word	SBTS_attached;
    word	SBTS_checks, SBTS_fails, SBTS_failLine;
    word	SBTS_failLines[32];
    word	SBTS_vals[16];
    char	SBTS_text[64];
} SBTState;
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
    const char *f = getenv("SCRAPBOOK_SHOT"), *at = getenv("SCRAPBOOK_SHOT_AT");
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
	"execOnStartup = scrapbk\r\n"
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
    SBTState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    int i;

    (void) argc;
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
	strcpy(slash + 1, "SBTOP");
    } else
	strcpy(top, "SBTOP");
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
    }
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    /* the Scrapbook's noload library, loaded from SP_SYSTEM: the 1.X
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
    Put("geos.ini", ini, sizeof(ini) - 1);
#define SB_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    SB_EMBEDDED(SB_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("scrapbk "));
    app = Find("scrapbk ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("sbtest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->SBTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->SBTS_vals[i])

    /* 1. up: the primary, the default document (new, no scraps) */
    POLL(1, V(2) && V(1) == 1 && V(5));
    printf("up: app state %#x, documents %u, primary %u, scraps %u, "
	   "number \"%s\"\n", V(0), V(1), V(2), V(3), st->SBTS_text);
    CHECK(V(2) && V(1) == 1 && V(3) == 0 && V(5));
    Shot(1);
    /* 2. the threads, cut and copy off */
    step(2);
    printf("threads: cut %u, copy %u\n", V(0), V(1));
    /* 3.-4. text on the clipboard: paste on */
    step(3);
    POLL(4, V(0) && V(1));
    printf("clipboard: paste %u, paste at end %u\n", V(0), V(1));
    CHECK(V(0) && V(1));
    /* 5.-6. Paste: the first scrap shown */
    step(5);
    POLL(6, V(0) == 1 && V(2) && V(6));
    printf("paste: scraps %u, text %u, name %u, number %u, copy %u, "
	   "next %u\n", V(0), V(2), V(4), V(6), V(7), V(8));
    CHECK(V(0) == 1 && V(2) && V(4) && V(6) && V(7) && !V(8));
    Shot(6);
    /* 7.-8. Paste at End: two scraps */
    step(7);
    POLL(8, V(0) == 2 && V(2));
    printf("paste at end: scraps %u, \"Page 1 of 2\" %u, next %u, "
	   "previous %u, second named %u\n", V(0), V(2), V(3), V(4), V(5));
    CHECK(V(0) == 2 && V(2) && V(3) && V(4) && V(5));
    /* 9.-10. Next: the second scrap */
    step(9);
    POLL(10, V(1) && V(3));
    printf("next: text %u, \"Page 2 of 2\" %u\n", V(1), V(3));
    CHECK(V(1) && V(3));
    Shot(10);
    /* 11.-12. renamed, Previous: the name kept, the first shown */
    step(11);
    POLL(12, V(0) && V(2));
    printf("rename: name saved %u, first shown %u\n", V(0), V(2));
    CHECK(V(0) && V(2));
    /* 13. Copy: the clipboard's item the first scrap's */
    step(13);
    printf("copy: the Scrapbook's item %u, its text %u\n", V(1), V(2));
    CHECK(V(1) && V(2));
    /* 14.-15. Delete: one scrap left, the second */
    step(14);
    POLL(15, V(0) == 1 && V(2));
    printf("delete: scraps %u, text %u, \"Page 1 of 1\" %u, next %u\n",
	   V(0), V(2), V(4), V(5));
    CHECK(V(0) == 1 && V(2) && V(4) && !V(5));
    /* 16. saved and closed */
    step(16);
    printf("save and close: saved %u, attrs %#x, close %u, documents %u\n",
	   V(0), V(1), V(2), V(3));
    /* 17.-18. opened again */
    step(17);
    POLL(18, V(0) == 1 && V(2));
    printf("reopen: scraps %u, text %u, name %u\n", V(0), V(2), V(3));
    CHECK(V(0) == 1 && V(2) && V(3));
    Shot(18);
    /* 20. quit (File > Exit): the Scrapbook goes */
    step(20);
    WAIT_FOR(!Find("scrapbk "));
    printf("quit: Scrapbook gone %u\n", !Find("scrapbk "));
    CHECK(!Find("scrapbk "));

    printf("geode checks: %u, failed %u (first at sbtest.goc line %u)\n",
	   st->SBTS_checks, st->SBTS_fails, st->SBTS_failLine);
    for (i = 0; i < st->SBTS_fails && i < 32; i++)
	printf("  failed: sbtest.goc line %u\n", st->SBTS_failLines[i]);
    CHECK(!st->SBTS_fails);

    /* the driver goes; the Scrapbook was the last application: the UI
     * shuts down by itself */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("sbtest  "));
    CHECK(!Find("sbtest  "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
