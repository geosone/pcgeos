/*
 * test_amateur.c -- Amateur Night (Appl/Games/Amateur, amateur.geo),
 * started as the UI starts an application (as test_uki.c): booted with
 * the Motif specific UI on the host video driver, "[ui] execOnStartup =
 * amateur".  The test driver amatest (Geode/amatest.goc), a process of
 * its own, plays the game as the user does and compares it with the
 * rules written out in the driver (Port32/ABI.md 13ep): the places of
 * the clowns and the blasters, the monikers, the jokes of
 * USERDATA/GAME/JOKES.TXT (written here: a comment, three jokes), a
 * game's start, the flight of a pellet, the shots by mouse and keys, the
 * clouds that kill a peanut or a tomato, the tomato that gets away, a
 * peanut that kills a clown, the end of an act (the tally of the clowns,
 * the pellets, a clown for each 20000 points), the game over, the abort
 * and the starting act; quit.
 *
 * AMATEUR_SHOT=<file with %d>: the screen (640x480) as a PPM at the steps
 * of AMATEUR_SHOT_AT (several separated by commas, "all": every step).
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

#define MN_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(wav) X(sound) X(stream) \
    X(game) X(amateur) X(amatest) X(compress)
#define MN_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
MN_EMBEDDED(MN_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as amatest.goc */
typedef struct {
    GeodeHandle	AMTS_process;
    word	AMTS_attached;
    word	AMTS_checks, AMTS_fails, AMTS_failLine;
    word	AMTS_failLines[32];
    word	AMTS_vals[16];
} AMTState;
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

/* the jokes file as DOS writes it: a comment, three jokes apart by blank
 * lines (one with a comment line before), the last without an end of
 * line */
static const char jokes[] =
    "# jokes of the test\r\n"
    "First joke line one\r\nfirst joke line two\r\n"
    "\r\n"
    "Second joke\r\n"
    "\r\n"
    "# a comment between\r\n"
    "Third joke a\r\nThird joke b";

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
 * runs share it): the state files */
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
    const char *f = getenv("AMATEUR_SHOT"), *at = getenv("AMATEUR_SHOT_AT");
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
	"execOnStartup = amateur\r\naskSaveOptions = false\r\n"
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
    AMTState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    int i, was;
    int quitAfter = getenv("AMATEUR_QUIT_AFTER") ?
		    atoi(getenv("AMATEUR_QUIT_AFTER")) : 99;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
#ifdef __linux__
    /* a screen of 640x480 whatever the X server's size: a window */
    setenv("GEOS_DISPLAY", "window", 1);
#endif
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "AMATOP");
    } else
	strcpy(top, "AMATOP");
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
    Put("PRIVDATA/STATE", NULL, 0);
    ClearDir("PRIVDATA/STATE");
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("USERDATA/GAME", NULL, 0);
    Put("USERDATA/GAME/JOKES.TXT", jokes, sizeof(jokes) - 1);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("geos.ini", ini, sizeof(ini) - 1);
#define MN_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    MN_EMBEDDED(MN_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("amateur "));
    app = Find("amateur ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("amatest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->AMTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->AMTS_vals[i])
#define STEP(s, what) \
    if ((s) <= quitAfter) do { was = st->AMTS_fails; step(s); \
	 printf(what ": checks %u, failed %u (first at line %u)\n", \
		st->AMTS_checks, st->AMTS_fails - was, st->AMTS_failLine); \
	 CHECK(st->AMTS_fails == was); Shot(s); } while (0)

    /* 1. up */
    POLL(1, V(0) && V(1) && V(4) && V(5) && V(7) && V(8));
    printf("up: primary %u, geometry %u, blaster %u, clown %u, pictures"
	   " %u, objects %u, triggers %u, state %u, displays %u, view %ux%u,"
	   " gap %u\n", V(0), V(1), V(2), V(3), V(4), V(5), V(6), V(7), V(8),
	   V(9), V(10), V(11));
    printf("up: jokes %u, status %u, act %u, act text %u\n", V(12), V(13),
	   V(14), V(15));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4) && V(5) && V(6) && V(7) &&
	  V(8));
    Shot(1);

    /* 2. a game starts */
    STEP(2, "start");
    printf("start: joke %u, running %u, table %u, triggers %u, displays %u,"
	   " clowns %u, joke box answered %u\n", V(0), V(1), V(2), V(3),
	   V(4), V(5), V(6));
    printf("start: pellet text %u %u, pellets %u\n", V(7), V(8), V(9));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4) && V(5) && V(6));
    Shot(2);

    /* 3. shooting */
    STEP(3, "shoot");
    printf("shoot: flight 1 %u, flight 2 %u, five pellets %u, clouds %u,"
	   " quiet %u, pointer %u, key %u, other keys %u, paused %u, no shot"
	   " paused %u, running again %u\n", V(0), V(1), V(2), V(3), V(4),
	   V(5), V(6), V(7), V(8), V(9), V(10));
    printf("shoot: pellet text ok %u, text %u, pellets %u\n", V(11), V(12), V(13));
    printf("shoot: sentinel %u, act*16+status %u\n", V(14), V(15));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4) && V(5) && V(6) && V(7) &&
	  V(8) && V(9) && V(10));
    Shot(3);

    /* 4. clouds */
    STEP(4, "clouds");
    printf("clouds: gone %u, score %u, counters %u, tomato away %u (y %u),"
	   " clown killed %u\n", V(0), V(1), V(2), V(3), V(4), V(5));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(5));

    /* 5. the end of an act */
    STEP(5, "act end");
    printf("act end: score %u, act 2 %u, table %u, display %u, extra"
	   " clown %u\n", V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4));
    Shot(5);

    /* 6. game over, abort */
    STEP(6, "over");
    printf("over: over %u, triggers %u, aborted %u\n", V(0), V(1), V(2));
    CHECK(V(0) && V(1) && V(2));

    /* 7. the starting act */
    STEP(7, "starting act");
    printf("starting act: set %u, act and score %u, table %u, display %u"
	   " (score %u)\n", V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) && V(1) && V(2) && V(3));

    /* 20. quit: the game goes and the UI with it */
    printf("quit: sending\n");
    step(20);
    WAIT_FOR(!Find("amateur "));
    printf("quit: game gone %u\n", !Find("amateur "));
    CHECK(!Find("amateur "));

    printf("geode checks: %u, failed %u (first at amatest.goc line %u)\n",
	   st->AMTS_checks, st->AMTS_fails, st->AMTS_failLine);
    for (i = 0; i < st->AMTS_fails && i < 32; i++)
	printf("  failed: amatest.goc line %u\n", st->AMTS_failLines[i]);
    CHECK(!st->AMTS_fails);

    /* the driver goes; the UI shuts down with the game */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("amatest "));
    CHECK(!Find("amatest "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
