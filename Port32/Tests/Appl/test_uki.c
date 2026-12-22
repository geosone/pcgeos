/*
 * test_uki.c -- Uki (Appl/Games/Uki, uki.geo), started as the UI starts
 * an application (as test_pyramid.c): booted with the Motif specific UI
 * on the host video driver, "[ui] execOnStartup = uki".  The test driver
 * ukitest (Geode/ukitest.goc), a process of its own, plays the game as
 * the user does and compares it with a model of Othello of its own
 * (Port32/ABI.md 13es): up with the board of 8 by 8 and the starting
 * position; moves by the mouse (a piece, a cell that turns nothing or
 * the outside of the board change nothing), and the cells turned, the
 * turn, the score fields and the values the computer rates the edges
 * with; the keyboard cursor (Tab, arrows with their wrap around, Escape,
 * Enter); the hint; the computer's replies (Play First); the obstacles
 * (mirror images, the first player has a move) and the board sizes 6 to
 * 18; a player left without a piece; a pass and the end of the game with
 * none able to move; two computers to the end; quit.
 *
 * UKI_SHOT=<file with %d>: the screen (640x480) as a PPM at the steps of
 * UKI_SHOT_AT (several separated by commas, "all": every step).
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
    X(uki) X(ukitest) X(compress)
#define MN_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
MN_EMBEDDED(MN_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as ukitest.goc */
typedef struct {
    GeodeHandle	UKTS_process;
    word	UKTS_attached;
    word	UKTS_checks, UKTS_fails, UKTS_failLine;
    word	UKTS_failLines[32];
    word	UKTS_vals[16];
} UKTState;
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
    const char *f = getenv("UKI_SHOT"), *at = getenv("UKI_SHOT_AT");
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
	"execOnStartup = uki\r\n"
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
    UKTState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    int i, was;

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
	strcpy(slash + 1, "UKITOP");
    } else
	strcpy(top, "UKITOP");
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
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("geos.ini", ini, sizeof(ini) - 1);
#define MN_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    MN_EMBEDDED(MN_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("uki     "));
    app = Find("uki     ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("ukitest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->UKTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->UKTS_vals[i])
#define STEP(s, what) \
    do { was = st->UKTS_fails; step(s); \
	 printf(what ": checks %u, failed %u (first at line %u)\n", \
		st->UKTS_checks, st->UKTS_fails - was, st->UKTS_failLine); \
	 CHECK(st->UKTS_fails == was); Shot(s); } while (0)

    /* 1. up */
    POLL(1, V(0) && V(2) && V(5) && V(6) && V(8));
    printf("up: primary %u, cells %u, start position %u, pieces %u %u,"
	   " player 1 on turn %u, score %u, Play First %u, geometry %u,"
	   " no obstacles %u\n", V(0), V(1), V(2), V(3), V(4), V(5), V(6),
	   V(7), V(8), V(9));
    printf("geometry: cell %u, x %u..%u, max cells %u\n", V(10), V(11), V(12),
	   V(13));
    CHECK(V(0) && V(1) == 8 && V(2) && V(3) == 2 && V(4) == 2 && V(5) &&
	  V(6) && V(7) && V(8) && V(9));
    Shot(1);

    /* 2. moves by the mouse */
    STEP(2, "mouse");
    printf("mouse: %u moves, pieces %u %u, enough moves %u, dialogs %u\n",
	   V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) >= 10 && V(3));
    Shot(2);

    /* 3. the keyboard */
    STEP(3, "keys");
    printf("keys: Tab %u, right/down %u, wrap left %u, wrap up %u, wrap"
	   " right/down %u, row %u, Escape %u, move by Enter %u\n", V(0),
	   V(1), V(2), V(3), V(4), V(5), V(6), V(7));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4) && V(5) && V(6) && V(7));

    /* 4. the hint */
    STEP(4, "hint");
    printf("hint: %u hints, not of the best value %u\n", V(0), V(1));
    CHECK(V(0) >= 8 && V(1) == 0);

    /* 5. the computer */
    STEP(5, "computer");
    printf("computer: %u replies, not of the best value %u, enough %u\n",
	   V(0), V(1), V(2));
    CHECK(V(0) >= 8 && V(1) == 0 && V(2));
    Shot(5);

    /* 6. obstacles and board sizes */
    STEP(6, "obstacles");
    printf("obstacles: %u sizes ok, max %u; moves with them %u; none"
	   " again %u\n", V(0), V(1), V(2), V(3));
    CHECK(V(0) == 7 && V(2) == 6 && V(3));

    /* 7. a player without a piece */
    STEP(7, "no piece");
    printf("no piece: over %u, 3 and 0 %u, dialogs %u, board %u, score %u\n",
	   V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) && V(1) && V(2) >= 1 && V(3) && V(4));
    Shot(7);

    /* 8. a pass, then the end of the game */
    STEP(8, "pass");
    printf("pass: over %u, 3 and 1 %u, dialogs %u, board %u, score %u,"
	   " click after the end %u\n", V(0), V(1), V(2), V(3), V(4), V(5));
    CHECK(V(0) && V(1) && V(2) >= 2 && V(3) && V(4) && V(5));

    /* 9. two computers */
    STEP(9, "computers");
    printf("computers: over %u, dialogs %u, counts %u, mode reset %u,"
	   " nothing left %u, pieces %u %u, score %u\n", V(0), V(1), V(2),
	   V(3), V(4), V(5), V(6), V(7));
    CHECK(V(0) && V(1) >= 1 && V(2) && V(3) && V(4) && V(7));
    Shot(9);

    /* 10. a new game */
    STEP(10, "new game");
    CHECK(V(0));

    /* 20. quit: the game goes and the UI with it */
    printf("quit: sending\n");
    step(20);
    WAIT_FOR(!Find("uki     "));
    printf("quit: game gone %u\n", !Find("uki     "));
    CHECK(!Find("uki     "));

    printf("geode checks: %u, failed %u (first at ukitest.goc line %u)\n",
	   st->UKTS_checks, st->UKTS_fails, st->UKTS_failLine);
    for (i = 0; i < st->UKTS_fails && i < 32; i++)
	printf("  failed: ukitest.goc line %u\n", st->UKTS_failLines[i]);
    CHECK(!st->UKTS_fails);

    /* the driver goes; the UI shuts down with the game */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("ukitest "));
    CHECK(!Find("ukitest "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
