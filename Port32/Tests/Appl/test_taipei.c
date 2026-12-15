/*
 * test_taipei.c -- Taipei Mahjongg (Appl/Games/Taipei, taipei.geo), started
 * as the UI starts an application (as test_msweep.c Mine Sweeper): booted
 * with the Motif specific UI on the host video driver, "[ui]
 * execOnStartup = taipei".  The test driver taitest (Geode/taitest.goc), a
 * process of its own, plays the game as the user does and compares it
 * with a model of its own (Port32/ABI.md 13ct): up with 144 tiles of the
 * right types at the places of the board, all free ones as the model says;
 * a click selecting a free tile and a second click undoing it, no tile
 * that is not free, none beside the tiles; two tiles that are no pair
 * (the second is selected); a pair gone, the count, undo enabled; undo
 * with a tile selected; the hint's flash and its revert; the clock; no
 * cheating, a cheat removing two tiles; the same game and a new one; a
 * game won by cheating, its box, New Game from it; quit.
 *
 * TAIPEI_SHOT=<file with %d>: the screen (640x480) as a PPM at the steps
 * of TAIPEI_SHOT_AT (several separated by commas, "all": every step that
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
#ifdef __DJGPP__
/* dosrun reads OUT.TXT after a hang too: commit each line so the progress
 * up to the hang is in the file (DOS writes the size at close/commit) */
#include <unistd.h>
#define printf(...) (printf(__VA_ARGS__), fsync(1))
#endif

#define TP_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(game) X(wav) X(sound) X(stream) \
    X(taipei) X(taitest) X(compress)
#define TP_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
TP_EMBEDDED(TP_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as taitest.goc */
typedef struct {
    GeodeHandle	TATS_process;
    word	TATS_attached;
    word	TATS_checks, TATS_fails, TATS_failLine;
    word	TATS_failLines[32];
    word	TATS_vals[16];
} TATState;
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
    const char *f = getenv("TAIPEI_SHOT"), *at = getenv("TAIPEI_SHOT_AT");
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
	"execOnStartup = taipei\r\n"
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
    TATState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    int i;

    int stop = argc > 1 ? atoi(argv[1]) : 99;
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
	strcpy(slash + 1, "TAIPTOP");
    } else
	strcpy(top, "TAIPTOP");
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
#define TP_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    TP_EMBEDDED(TP_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("taipei  "));
    app = Find("taipei  ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("taitest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->TATS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->TATS_vals[i])

    /* 1. up: 144 tiles at the board's places, of the right types */
    POLL(1, V(0) && V(1) == 144 && V(5) == 144);
    printf("up: primary %u, tiles %u, bad types %u, bad places %u, bad free"
	   " %u, left %u, bad in %u, count %u, undo %u, free tiles %u\n",
	   V(0), V(1), V(2), V(3), V(4), V(5), V(6), V(7), V(8), V(9));
    CHECK(V(0) && V(1) == 144 && V(2) == 0 && V(3) == 0 && V(4) == 0 &&
	  V(5) == 144 && V(6) == 0 && V(7) == 144 && V(8) == 0 && V(9) >= 2);
    Shot(1);
    if (stop == 1) goto quit;

    /* 2. a click: a free tile selected, unselected by a click, not a tile
     * that is not free, none beside the tiles */
    step(2);
    printf("click: handled %u, selected %u, look %u, type %u; again: none %u;"
	   " not free: handled %u, not selected %u; beside: no tile %u\n",
	   V(0), V(1), V(2), V(3), V(4), V(5), V(6), V(7));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4) && V(5) && V(6) && V(7));
    Shot(2);

    /* 3. two tiles that are no pair */
    step(3);
    printf("no pair: the second selected %u, the first not %u, nothing gone"
	   " %u, unselected by a click %u\n", V(0), V(1), V(2), V(3));
    CHECK(V(0) && V(1) && V(2) && V(3));

    /* 4. a pair */
    step(4);
    printf("pair: left 142 %u, both gone %u, tiles as in %u, count %u, undo"
	   " %u, none selected %u, last removed %u, free as the model %u,"
	   " not hit %u\n", V(0), V(1), V(2), V(3), V(4), V(5), V(6), V(7),
	   V(8));
    CHECK(V(0) && V(1) && V(2) == 0 && V(3) && V(4) && V(5) && V(6) &&
	  V(7) == 0 && V(8));
    Shot(4);

    /* 5. undo with a tile selected */
    step(5);
    printf("undo: left 144 %u, bad in %u, count %u, undo off %u, none"
	   " selected %u, bad free %u, bad types %u\n", V(0), V(1), V(2),
	   V(3), V(4), V(5), V(6));
    CHECK(V(0) && V(1) == 0 && V(2) && V(3) && V(4) && V(5) == 0 &&
	  V(6) == 0);

    /* 6. hint: the flash */
    step(6);
    printf("hint: pair found %u, timer %u, tiles with a partner %u, flashing"
	   " %u, as the model %u\n", V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) && V(1) >= 1 && V(2) >= 2 && V(3) == V(2) && V(4));
    Shot(6);
    if (stop == 6) goto quit;

    /* 7. after the flash time: back; the clock */
    TimerSleep(60 * 4);
    step(7);
    printf("later: flashing %u, hint timer %u, clock %u, timer %u, text of"
	   " %u chars with a colon %u\n", V(0), V(1), V(2), V(3), V(4), V(5));
    CHECK(V(0) == 0 && V(1) == 0 && V(2) >= 3 && V(3) && V(5));

    /* 8. no cheating, a cheat */
    step(8);
    printf("cheat: tried %u, not cheated yet %u, cheating %u, two gone %u,"
	   " cheating over %u, bad in %u, undo %u\n", V(0), V(1), V(2), V(3),
	   V(4), V(5), V(6));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4) && V(5) == 0 && V(6));
    Shot(8);

    /* 9. the same game again */
    step(9);
    printf("same game: two gone before %u, the same types %u, left 144 %u,"
	   " bad in %u, count %u, no undo %u, clock <= 1: %u, no flags %u,"
	   " bad free %u\n", V(0), V(1), V(2), V(3), V(4), V(5), V(6), V(7),
	   V(8));
    CHECK(V(0) && V(1) && V(2) && V(3) == 0 && V(4) && V(5) && V(6) &&
	  V(7) && V(8) == 0);

    /* 10. a new game */
    step(10);
    printf("new game: other types %u, bad types %u, left 144 %u, bad in %u,"
	   " count %u, bad places %u, bad free %u\n", V(0), V(1), V(2), V(3),
	   V(4), V(5), V(6));
    CHECK(V(0) && V(1) == 0 && V(2) && V(3) == 0 && V(4) && V(5) == 0 &&
	  V(6) == 0);
    Shot(10);

    /* 11. a game won by cheating */
    step(11);
    printf("won: %u pairs, none left %u, timer gone %u, count 0 %u, no undo"
	   " %u, bad in %u, box of the cheater %u, box of the winner %u\n",
	   V(0), V(1), V(2), V(3), V(4), V(5), V(6), V(7));
    CHECK(V(0) == 72 && V(1) && V(2) && V(3) && V(4) && V(5) == 0 && V(6) &&
	  !V(7));
    Shot(11);

    /* 12. New Game of the box */
    step(12);
    printf("again: left 144 %u, timer %u, bad in %u, bad types %u, count %u,"
	   " box gone %u\n", V(0), V(1), V(2), V(3), V(4), V(5));
    CHECK(V(0) && V(1) && V(2) == 0 && V(3) == 0 && V(4) && V(5));

quit:
    /* 20. quit: the game goes and the UI with it */
    printf("quit: sending\n");
    step(20);
    printf("quit: sent\n");
    WAIT_FOR(!Find("taipei  "));
    printf("quit: game gone %u\n", !Find("taipei  "));
    CHECK(!Find("taipei  "));

    printf("geode checks: %u, failed %u (first at taitest.goc line %u)\n",
	   st->TATS_checks, st->TATS_fails, st->TATS_failLine);
    for (i = 0; i < st->TATS_fails && i < 32; i++)
	printf("  failed: taitest.goc line %u\n", st->TATS_failLines[i]);
    CHECK(!st->TATS_fails);

    /* the driver goes; the UI shuts down with the game */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("taitest "));
    CHECK(!Find("taitest "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
