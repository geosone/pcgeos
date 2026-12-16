/*
 * test_msweep.c -- Mine Sweeper (Appl/Games/Mine, msweep.geo), started as
 * the UI starts an application (as test_clock.c the Clock): booted with
 * the Motif specific UI on the host video driver, "[ui] execOnStartup =
 * msweep".  The test driver mntest (Geode/mntest.goc), a process of its
 * own, sends the game's objects what the user would and reads the mine
 * array back (Port32/ABI.md 13cs): up with the beginner's field and ten
 * mines at random; a flag on and off, the count of the mines left; the
 * first click uncovering what its own model of the game says (the
 * number of mines around a tile, the flood from a tile with none), the
 * clock running; flags kept by a click and refused on an uncovered
 * tile; a mine ending the game, the clock stopped, the mines shown; a
 * new game; every safe tile uncovered winning it, the mines flagged;
 * the levels (sizes, mines, bounds of the field); the expert's field.
 *
 * MINE_SHOT=<file with %d>: the screen (640x480) as a PPM at the steps
 * of MINE_SHOT_AT (several separated by commas, "all": every step that
 * has a shot).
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
    X(color) X(spool) X(math) X(ansic) X(game) X(wav) X(sound) X(stream) \
    X(msweep) X(mntest) X(compress)
#define MN_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
MN_EMBEDDED(MN_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as mntest.goc */
typedef struct {
    GeodeHandle	MNTS_process;
    word	MNTS_attached;
    word	MNTS_checks, MNTS_fails, MNTS_failLine;
    word	MNTS_failLines[32];
    word	MNTS_vals[16];
} MNTState;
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
    const char *f = getenv("MINE_SHOT"), *at = getenv("MINE_SHOT_AT");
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
	"execOnStartup = msweep\r\n"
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
	"[spool]\r\nhostPrinters = false\r\n"
	/* the game's own level, a sound of the system's */
	"[MineSweeper]\r\nLevel = 0\r\n";
    GeodeLoadError e;
    char *slash;
    GeodeHandle ui, app, drv;
    MNTState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    int i;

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
	strcpy(slash + 1, "MNTOP");
    } else
	strcpy(top, "MNTOP");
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
    /* the best times of the runs before */
    ClearDir("USERDATA/HIGHSC~1");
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
    WAIT_FOR(Find("mine    "));
    app = Find("mine    ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("mntest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->MNTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->MNTS_vals[i])

    /* 1. up: the beginner's field, 10 mines in 100 tiles */
    POLL(1, V(0) && V(8) && V(4) == 100 && V(1) == 10 && V(6) == 1);
    printf("up: primary %u, field on screen %u, %ux%u, %u mines, array %u"
	   " with %u mines, state %u, left %u\n", V(0), V(8), V(1), V(2),
	   V(3), V(4), V(5), V(6), V(7));
    CHECK(V(0) && V(8) && V(1) == 10 && V(2) == 10 && V(3) == 10 &&
	  V(4) == 100 && V(5) == 10 && V(6) == 1 && V(7) == 10);
    Shot(1);

    /* 2. a flag on and off */
    step(2);
    printf("flag: set %u, left %u (shown %u); off: set %u, left %u (shown"
	   " %u), state %u\n", V(0), V(1), V(2), V(3), V(4), V(5), V(6));
    CHECK(V(0) == 1 && V(1) == 9 && V(2) == 9 && V(3) == 0 && V(4) == 10 &&
	  V(5) == 10 && V(6) == 1);

    /* 3. the first click: the model's tiles, the game on, the clock */
    step(3);
    printf("click: state %u, array as the model %u, tiles left less %u"
	   " (model %u), timer %u, clock %u in 1.3 s, text %u\n", V(0),
	   V(1), V(2), V(3), V(4), V(5), V(6));
    CHECK(V(0) == 2 && V(1) == 1 && V(2) == V(3) && V(2) >= 1 && V(4) &&
	  V(5) >= 1 && V(5) <= 2 && V(6) >= 1);
    Shot(3);

    /* 4. a flag kept by a click, none on an uncovered tile */
    step(4);
    printf("flags: kept by a click %u, refused on an uncovered tile %u\n",
	   V(0), V(1));
    CHECK(V(0) == 1 && V(1) == 1);

    /* 5. a mine: the game over, all the mines shown, the clock stopped */
    step(5);
    printf("mine: state %u, timer gone %u, mines hidden %u, clock stopped"
	   " %u, a later click ignored %u\n", V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) == 4 && V(1) == 1 && V(2) == 0 && V(3) == 1 && V(4) == 1);
    Shot(5);

    /* 6. a new game */
    step(6);
    printf("new game: state %u, left %u, mines %u, clock %u, tiles"
	   " uncovered or flagged %u, tiles left %u\n", V(0), V(1), V(2),
	   V(3), V(4), V(5));
    CHECK(V(0) == 1 && V(1) == 10 && V(2) == 10 && V(3) == 0 && V(4) == 0 &&
	  V(5) == 90);

    /* 7. every safe tile: the game won */
    step(7);
    printf("won: state %u, tiles left %u, timer gone %u, mines not"
	   " flagged %u, flags %u\n", V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) == 4 && V(1) == 0 && V(2) == 1 && V(3) == 0 && V(4) == 10);
    Shot(7);

    /* 8. the levels */
    step(8);
    printf("levels: intermediate %u, expert %u, beginner %u, selected %u,"
	   " tiles left %u\n", V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) && V(1) && V(2) && V(3) == 0 && V(4) == 90);

    /* 9. the expert's field: a flood */
    step(9);
    printf("expert: array as the model %u, tiles uncovered %u (model %u)\n",
	   V(0), V(1), V(2));
    CHECK(V(0) == 1 && V(1) == V(2) && V(1) >= 1);
    Shot(9);

    /* 10. quit: the game goes and the UI with it */
    step(10);
    WAIT_FOR(!Find("mine    "));
    printf("quit: game gone %u\n", !Find("mine    "));
    CHECK(!Find("mine    "));

    printf("geode checks: %u, failed %u (first at mntest.goc line %u)\n",
	   st->MNTS_checks, st->MNTS_fails, st->MNTS_failLine);
    for (i = 0; i < st->MNTS_fails && i < 32; i++)
	printf("  failed: mntest.goc line %u\n", st->MNTS_failLines[i]);
    CHECK(!st->MNTS_fails);

    /* the driver goes; the UI shuts down with the game */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("mntest  "));
    CHECK(!Find("mntest  "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
