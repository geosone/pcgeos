/*
 * test_ladder.c -- GeoLadder (Appl/Games/GeoLadder, ladder.app), started
 * as the UI starts an application (as test_clock.c the Clock): booted
 * with the Motif specific UI on the host video driver, "[ui]
 * execOnStartup = ladder".  The test driver ladtest
 * (Geode/ladtest.goc), a process of its own, presses the game's keys
 * and reads its state back: up with the menu; the difficulty changed
 * (d); the instructions (i) and Escape; a game (p): the level loads,
 * five lads, Lad run east with the arrow key, the game paused (p) and
 * on with Enter, stopped with Escape; the ranking list saved and loaded
 * again from its file; quit.
 *
 * LADDER_SHOT=<file with %d>: the screen (640x480) as a PPM at the steps
 * of LADDER_SHOT_AT (several separated by commas, "all": every step).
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

#define LD_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(sound) X(stream) X(ladder) X(ladtest) \
    X(compress)
#define LD_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
LD_EMBEDDED(LD_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;
extern const unsigned char bison_fnt[];
extern const unsigned long bison_fnt_size;

/* as ladtest.goc */
typedef struct {
    GeodeHandle	LDTS_process;
    word	LDTS_attached;
    word	LDTS_checks, LDTS_fails, LDTS_failLine;
    word	LDTS_failLines[32];
    word	LDTS_vals[16];
} LDTState;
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
 * runs share it) */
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
    const char *f = getenv("LADDER_SHOT"), *at = getenv("LADDER_SHOT_AT");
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
	"execOnStartup = ladder\r\n"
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
    LDTState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    int i;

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
	strcpy(slash + 1, "LDTOP");
    } else
	strcpy(top, "LDTOP");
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
    /* the game's font */
    Put("USERDATA/FONT/Bison.fnt", bison_fnt, bison_fnt_size);
    /* the ranking list's directory, an empty list as a new game has */
    Put("USERDATA/Game", NULL, 0);
    ClearDir("USERDATA/Game");
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("geos.ini", ini, sizeof(ini) - 1);
#define LD_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    LD_EMBEDDED(LD_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("ladder  "));
    app = Find("ladder  ");
    CHECK(app != 0);
    if (!app) {
	GeodeHandle t = GeodeLoad("ladder", GA_PROCESS, GA_LIBRARY, 0, 0, &e);

	printf("GeodeLoad ladder: %p error %d\n", (void *) (size_t) t, (int) e);
	return 1;
    }
    drv = GeodeLoad("ladtest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->LDTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->LDTS_vals[i])

    /* 1. up: the menu waits for a key */
    POLL(1, V(0) && V(6) && V(1) == 1 && V(2) == 1 && V(3) >= 1);
    printf("up: primary %u, execution %u, input %u, difficulty %u, sound %u,"
	   " font height %u, menu %u\n", V(0), V(1), V(2), V(3), V(4), V(5),
	   V(6));
    CHECK(V(0) && V(6) && V(1) == 1 && V(2) == 1 && V(3) >= 1 && V(3) <= 5 &&
	  V(5) > 0);
    Shot(1);

    /* 2. d: the next difficulty */
    step(2);
    printf("difficulty: %u -> %u, input %u\n", V(0), V(1), V(2));
    CHECK(V(1) != V(0) && V(1) >= 1 && V(1) <= 5 && V(2) == 1);

    /* 3. i: the instructions, Escape: the menu */
    step(3);
    printf("help: input %u, execution %u; escape: input %u, execution %u\n",
	   V(0), V(1), V(2), V(3));
    CHECK(V(0) == 2 && V(1) == 2 && V(2) == 1 && V(3) == 1);
    Shot(3);

    /* 4. p: a game: the level loads, then it runs */
    step(4);
    POLL(5, V(0) == 5);
    printf("game: input %u, lads %u, round %u, level %u, score %u, Lad at"
	   " the start %u, the screen shows the game %u, on screen %u,"
	   " time %u\n", V(0), V(1), V(2), V(3), V(4), V(5), V(6), V(7),
	   V(8));
    CHECK(V(0) == 5 && V(1) == 5 && V(2) == 1 && V(3) == 1 && V(4) == 0 &&
	  V(6) && V(7) && V(8) > 0);
    Shot(4);

    /* 5. the right arrow: Lad runs east */
    step(6);
    CHECK(V(0));
    step(7);
    POLL(7, V(0));
    printf("run: Lad east of his start %u, bonus time %u, cpos %u spos %u input %u\n", V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) && V(1) > 0);
    Shot(5);

    /* 6. p: paused, Enter: the game goes on */
    step(8);
    POLL(9, V(0) == 6);
    printf("pause: input %u, execution %u\n", V(0), V(1));
    CHECK(V(0) == 6 && V(1) == 4);
    step(10);
    POLL(11, V(0) == 5);
    printf("on: input %u, lads %u\n", V(0), V(1));
    CHECK(V(0) == 5 && V(1) == 5);

    /* 7. Escape: the game is stopped, the menu is back */
    step(12);
    POLL(13, V(0) == 1);
    printf("stopped: input %u, execution %u, menu on screen %u\n", V(0),
	   V(1), V(2));
    CHECK(V(0) == 1 && V(1) == 1 && V(2));
    Shot(7);

    /* 8. the ranking list: a score is a new rank, saved with a name and
     * loaded again from the file of 114 bytes */
    step(14);
    printf("ranks: new rank %u, file id 0x%x, first score %u, name kept"
	   " %u, record size %u\n", V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) && V(1) == 0xAB8C && V(2) == 1000 && V(3) && V(4) == 114);

    /* 9. quit */
    step(20);
    WAIT_FOR(!Find("ladder  "));
    printf("quit: game gone %u\n", !Find("ladder  "));
    CHECK(!Find("ladder  "));

    printf("geode checks: %u, failed %u (first at ladtest.goc line %u)\n",
	   st->LDTS_checks, st->LDTS_fails, st->LDTS_failLine);
    for (i = 0; i < st->LDTS_fails && i < 32; i++)
	printf("  failed: ladtest.goc line %u\n", st->LDTS_failLines[i]);
    CHECK(!st->LDTS_fails);

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("ladtest "));
    CHECK(!Find("ladtest "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
