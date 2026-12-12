/*
 * test_calendar.c -- Calendar (Appl/Calendar, geoplanner.app), started
 * as the UI starts an application (as test_geodex.c GeoDex): booted with
 * the Motif specific UI on the host video driver, "[ui] execOnStartup =
 * geoplan".  The test driver caltest (Geode/caltest.goc), a process of
 * its own, sends Calendar's objects what the user would and reads their
 * state back (Port32/ABI.md 13cc): up with its document, the year on
 * today and the day plan; a new event typed and written to the
 * database, saved, closed, opened again with the event; quit.
 *
 * CALENDAR_SHOT=<file with %d>: the screen (640x480) as a PPM at the
 * steps of CALENDAR_SHOT_AT (several separated by commas, "all": every
 * step that has a shot).
 *
 * "doc16" (app.calendar.doc16): the same on an empty document the
 * 16-bit Calendar wrote (Data/schedule16.000): read, the event added,
 * saved in the 16-bit format.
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

#define CAL_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(config) X(geoplan) X(caltest) \
    X(compress)
#define CAL_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
CAL_EMBEDDED(CAL_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;
/* University: the month's font (PLANNER_MONTH_FONT) */
extern const unsigned char university_fnt[];
extern const unsigned long university_fnt_size;
/* an empty "My Schedule" as the 16-bit Calendar wrote it (Data/) */
extern const unsigned char schedule16_doc[];
extern const unsigned long schedule16_doc_size;

/* as caltest.goc */
typedef struct {
    GeodeHandle	CLTS_process;
    word	CLTS_attached;
    word	CLTS_checks, CLTS_fails, CLTS_failLine;
    word	CLTS_failLines[32];
    word	CLTS_vals[16];
    char	CLTS_text[64];
} CLTState;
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
    const char *f = getenv("CALENDAR_SHOT"), *at = getenv("CALENDAR_SHOT_AT");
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
	"execOnStartup = geoplan\r\n"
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
    CLTState *st;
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
	strcpy(slash + 1, "CLTOP");
    } else
	strcpy(top, "CLTOP");
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
    }
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    /* compress (help files); the spooler, loaded by the UI as an
     * application from SP_SYSTEM */
    Put("SYSTEM/compress.geo", compress_geode, compress_geode_size);
    Put("SYSTEM/spool.geo", spool_geode, spool_geode_size);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/SPOOL", NULL, 0);
    Put("PRIVDATA/STATE", NULL, 0);
    ClearDir("PRIVDATA/STATE");
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("USERDATA/FONT/Universi.fnt", university_fnt, university_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    ClearDir("DOCUMENT");
    if (argc > 1 && !strcmp(argv[1], "doc16"))
	Put("DOCUMENT/My Schedule", schedule16_doc, schedule16_doc_size);
    Put("geos.ini", ini, sizeof(ini) - 1);
#define CAL_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    CAL_EMBEDDED(CAL_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("geoplann"));
    app = Find("geoplann");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("caltest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->CLTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->CLTS_vals[i])

    /* 1. up: the primary, a document, the year and the day plan */
    /* the day plan is realized after the document opens: wait for it
     * too (under load the first poll can land between the two) */
    POLL(1, V(0) && V(1) == 1 && V(4));
    printf("up: primary %u, documents %u, year %u month %u (today %u-%u), "
	   "day plan %u\n", V(0), V(1), V(2), V(3), V(5), V(6), V(4));
    CHECK(V(0) && V(1) == 1 && V(2) == V(5) && V(3) == V(6) && V(4));
    Shot(1);

    /* 2.-4. Edit > New Event, "Dentist" typed, written to the
     * database: the day's one event */
    step(2);
    POLL(3, V(0));
    printf("new event: selected %u\n", V(0));
    CHECK(V(0));
    step(4);
    printf("written: events %u, the first \"%s\"\n", V(0), st->CLTS_text);
    CHECK(V(0) == 1 && !strcmp(st->CLTS_text, "Dentist"));
    Shot(4);
    /* 5. saved and closed */
    step(5);
    printf("save and close: saved %u, attrs %#x, close %u, documents %u\n",
	   V(0), V(1), V(2), V(3));
    CHECK(V(0) && V(2) == 0 && V(3) == 0);
    /* 6.-7. opened again: the event from the file */
    step(6);
    POLL(7, V(0) == 1 && V(1) == 1);
    printf("reopen: documents %u, events %u, the first \"%s\"\n", V(0),
	   V(1), st->CLTS_text);
    CHECK(V(0) == 1 && V(1) == 1 && !strcmp(st->CLTS_text, "Dentist"));
    Shot(7);

    /* 20. quit: Calendar goes */
    step(20);
    WAIT_FOR(!Find("geoplann"));
    Shot(21);
    printf("quit: Calendar gone %u\n", !Find("geoplann"));
    CHECK(!Find("geoplann"));

    printf("geode checks: %u, failed %u (first at caltest.goc line %u)\n",
	   st->CLTS_checks, st->CLTS_fails, st->CLTS_failLine);
    for (i = 0; i < st->CLTS_fails && i < 32; i++)
	printf("  failed: caltest.goc line %u\n", st->CLTS_failLines[i]);
    CHECK(!st->CLTS_fails);

    /* the driver goes; Calendar was the last application: the UI shuts
     * down by itself */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("caltest "));
    CHECK(!Find("caltest "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
