/*
 * test_pyramid.c -- Pyramid (Appl/Games/Pyramid, pyramid.geo), started as
 * the UI starts an application (as test_msweep.c Mine Sweeper): booted
 * with the Motif specific UI on the host video driver, "[ui]
 * execOnStartup = pyramid", on the cards library and its default deck.
 * The test driver pyrtest (Geode/pyrtest.goc), a process of its own,
 * sends the game's objects what the user would and looks at the decks
 * (Port32/ABI.md 13cp): up with the 28 cards of the pyramid dealt, the
 * rest in the hand, only the last row to choose; the geometry of the
 * decks; the hand clicked and undone; two cards that sum to 13 (the
 * first inverted, then both nuked) and the undo; two that do not go
 * together; Hide Covered Cards (the covered cards face down, the ones
 * uncovered turned up, the undo turning them down), a new game with it;
 * Sum to 14; the hand run through, Cycle Through Deck; all 28 nuked and
 * the dialog of the win, a new game with the winner's card back; quit.
 *
 * PYR_SHOT=<file with %d>: the screen (640x480) as a PPM at the steps of
 * PYR_SHOT_AT (several separated by commas, "all": every step).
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
    X(cards) X(pyramid) X(pyrtest) X(compress)
#define MN_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
MN_EMBEDDED(MN_DECL)
extern const unsigned char geodeck_vm[];
extern const unsigned long geodeck_vm_size;
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as pyrtest.goc */
typedef struct {
    GeodeHandle	PYTS_process;
    word	PYTS_attached;
    word	PYTS_vals[16];
} PYTState;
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
    const char *f = getenv("PYR_SHOT"), *at = getenv("PYR_SHOT_AT");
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
	"execOnStartup = pyramid\r\n"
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
    PYTState *st;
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
	strcpy(slash + 1, "PYRTOP");
    } else
	strcpy(top, "PYRTOP");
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
    /* the default deck of the cards library */
    Put("USERDATA/DECK", NULL, 0);
    Put("USERDATA/DECK/Default Deck", geodeck_vm, geodeck_vm_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("geos.ini", ini, sizeof(ini) - 1);
#define MN_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    MN_EMBEDDED(MN_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("pyramid "));
    app = Find("pyramid ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("pyrtest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->PYTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->PYTS_vals[i])

    /* 1. up: the pyramid dealt, the hand with the rest */
    POLL(1, V(0) && V(1) == 24 && V(2) == 28);
    printf("up: primary %u, hand %u, pyramid %u (face up %u), others %u,"
	   " sum %u, nukes %u, Re-Deal %u, as the model %u, Undo %u, all %u,"
	   " last row %u, wrong deck %u\n", V(0), V(1), V(2), V(3), V(4), V(5), V(6), V(7),
	   V(8), V(9), V(10), V(11), V(12));
    CHECK(V(0) && V(1) == 24 && V(2) == 28 && V(3) == 28 && V(4) == 0 &&
	  V(5) == 13 && V(6) == 0 && V(7) == 1 && V(8) == 1 && V(9) == 0 &&
	  V(10) == 52 && V(11) == 1);
    Shot(1);

    /* 2. the geometry */
    step(2);
    printf("geometry: %u %u %u %u %u %u %u %u\n", V(0), V(1), V(2), V(3),
	   V(4), V(5), V(6), V(7));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4) && V(5) && V(6) && V(7));

    /* 3. the hand clicked twice */
    step(3);
    printf("hand: 1st: hand %u top %u talon %u, face up %u, Undo %u, move"
	   " %u; 2nd: hand %u top %u talon %u, face up %u\n", V(0), V(1),
	   V(2), V(3), V(4), V(5), V(6), V(7), V(8), V(9));
    CHECK(V(0) == 23 && V(1) == 1 && V(2) == 0 && V(3) == 1 && V(4) == 1 &&
	  V(5) == 1 && V(6) == 22 && V(7) == 1 && V(8) == 1 && V(9) == 1);
    Shot(3);

    /* 4. Undo of the second click */
    step(4);
    printf("undo: hand %u top %u talon %u, Undo %u, top face up %u,"
	   " pyramid %u\n", V(0), V(1), V(2), V(3), V(4), V(5));
    CHECK(V(0) == 23 && V(1) == 1 && V(2) == 0 && V(3) == 0 && V(4) == 1 &&
	  V(5) == 28);

    /* 5. a pair that sums to 13 */
    step(5);
    printf("pair: found %u after %u clicks of the hand; chosen %u inverted"
	   " %u rank %u; both nuked: discard %u, none chosen %u, empty %u,"
	   " nukes %u, Undo %u, move %u, pyramid as the model %u, sum 13 %u\n",
	   V(0), V(1), V(2), V(3), V(4), V(5), V(6), V(7), V(8), V(9), V(10),
	   V(11), V(12));
    CHECK(V(0) && V(2) && V(3) && V(4) && V(5) == 2 && V(6) && V(7) &&
	  V(8) && V(9) && V(10) && V(11) && V(12));
    Shot(5);

    /* 6. Undo of the nuke */
    step(6);
    printf("undo: discard %u, cards back %u, nukes %u, as the model %u,"
	   " Undo %u, none chosen %u, sum %u\n", V(0), V(1), V(2), V(3),
	   V(4), V(5), V(6));
    CHECK(V(0) == 0 && V(1) && V(2) && V(3) && V(4) == 0 && V(5) && V(6));

    /* 7. two that do not go together */
    step(7);
    printf("mismatch: found %u, 1st chosen %u, 2nd instead %u, let go %u,"
	   " nothing nuked %u, cards kept %u\n", V(0), V(1), V(2), V(3),
	   V(4), V(5));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4) && V(5));

    /* 8. Hide Covered Cards */
    step(8);
    printf("hide: covered face down %u (face up %u); shown again %u (face"
	   " up %u)\n", V(0), V(1), V(2), V(3));
    CHECK(V(0) && V(1) == 7 && V(2) && V(3) == 28);
    Shot(8);

    /* 9. a new game with them hidden */
    step(9);
    printf("hidden redeal: hand %u, pyramid %u (face up %u), as the Options"
	   " say %u, as the model %u, new game %u\n", V(0), V(1), V(2), V(3),
	   V(4), V(5));
    CHECK(V(0) == 24 && V(1) == 28 && V(2) == 7 && V(3) && V(4) && V(5));

    /* 10. a pair with them hidden, the undo */
    step(10);
    printf("hidden pair: found %u, discard %u, faces %u, as the model %u;"
	   " undo: discard 0 %u, faces %u, model %u, face up %u; shown"
	   " again: face up %u of %u\n", V(0), V(1), V(2), V(3), V(4), V(5),
	   V(6), V(7), V(8), V(9));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4) && V(5) && V(6) &&
	  V(7) == 7 && V(8) == 28 && V(9) == 28);

    /* 11. sum to 14 */
    step(11);
    printf("sum 14: list %u, found %u, discard %u, empty %u, undone %u;"
	   " 13 again %u\n", V(0), V(1), V(2), V(3), V(4), V(5));
    CHECK(V(0) == 14 && V(1) && V(2) == 2 && V(3) && V(4) && V(5) == 13);

    /* 12. the hand through, Cycle Through Deck */
    step(12);
    printf("cycle: after 24 clicks hand %u top %u talon %u; one more:"
	   " unchanged %u; cycling: hand %u, top and talon empty %u, Undo %u,"
	   " pyramid %u\n", V(0), V(1), V(2), V(3), V(4), V(5), V(6), V(7));
    CHECK(V(0) == 0 && V(1) == 1 && V(2) == 23 && V(3) && V(4) == 24 &&
	  V(5) && V(6) == 0 && V(7) == 28);

    /* 13. all 28 nuked, the last one wins */
    step(13);
    printf("win: nukes before the last %u, discard %u\n", V(0), V(1));
    CHECK(V(0) == 27 && V(1) == 27);
    Shot(13);
    step(14);
    POLL(15, V(0));
    printf("win: dialog answered %u\n", V(0));
    CHECK(V(0));

    /* 16. the new game after the win */
    POLL(16, V(0) == 0 && V(2) == 24 && V(3) == 28);
    printf("new game: nukes %u, winner's back %u, hand %u, pyramid %u, all"
	   " %u, as the model %u, Undo %u\n", V(0), V(1), V(2), V(3), V(4),
	   V(5), V(6));
    CHECK(V(0) == 0 && V(1) == 1 && V(2) == 24 && V(3) == 28 && V(4) == 52 &&
	  V(5) && V(6) == 0);
    Shot(15);

    /* 17. quit: the game goes and the UI with it */
    step(17);
    WAIT_FOR(!Find("pyramid "));
    printf("quit: game gone %u\n", !Find("pyramid "));
    CHECK(!Find("pyramid "));

    /* the driver goes; the UI shuts down with the game */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("pyrtest "));
    CHECK(!Find("pyrtest "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
