/*
 * test_solitaire.c -- Solitaire (Appl/Games/Solitaire, solitaire.geo),
 * started as the UI starts an application (as test_pyramid.c Pyramid):
 * booted with the Motif specific UI on the host video driver, "[ui]
 * execOnStartup = solitaire", on the cards library and its default deck.
 * The test driver soltest (Geode/soltest.goc), a process of its own,
 * sends the game's objects what the user would and looks at the decks and
 * the game's data (Port32/ABI.md 13da): up with Klondike dealt (seven
 * columns of 1..7 cards, the top one face up, 24 in the hand) and the quick
 * tips shown; the geometry; the hand clicked (three to the talon), run
 * through and flushed (a time through the hand), the undo of it; an ace
 * double clicked to a foundation (10 points) and the undo; the options of
 * the user level (the drag rules of the decks), the draw number and the
 * sound, the box that asks when a game is in progress (No, Yes); vegas
 * scoring (-52, the cash, the flush limit, the minimum); the countdown
 * (the ticks, out of time); standard timed again; the auto finish and the
 * win with its dialog; a new game with the winner's card back; the
 * options saved to the init file; quit.
 *
 * SOL_SHOT=<file with %d>: the screen (640x480) as a PPM at the steps of
 * SOL_SHOT_AT (several separated by commas, "all": every step).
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
    X(cards) X(solitaire) X(soltest) X(compress)
#define MN_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
MN_EMBEDDED(MN_DECL)
extern const unsigned char geodeck_vm[];
extern const unsigned long geodeck_vm_size;
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as soltest.goc */
typedef struct {
    GeodeHandle	SOTS_process;
    word	SOTS_attached;
    word	SOTS_vals[20];
} SOTState;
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
    const char *f = getenv("SOL_SHOT"), *at = getenv("SOL_SHOT_AT");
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
	"execOnStartup = solitaire\r\n"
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
    SOTState *st;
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
	strcpy(slash + 1, "SOLTOP");
    } else
	strcpy(top, "SOLTOP");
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
    WAIT_FOR(Find("solitair"));
    app = Find("solitair");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("soltest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->SOTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->SOTS_vals[i])

    /* 1. up: Klondike dealt, the quick tips shown */
    POLL(1, V(0) && V(1) && V(2) == 24 && V(4) && V(5) == 21 && V(8) == 1);
    printf("up: primary %u, 52 cards %u, hand %u, tableau %u, dealt %u,"
	   " face down %u, draw %u, scoring %u, time status %u, New Game"
	   " %u, Undo %u, tips %u, score %d\n", V(0), V(1), V(2), V(3), V(4),
	   V(5), V(6), V(7), V(8), V(9), V(10), V(11), (short) V(12));
    CHECK(V(0) && V(1) && V(2) == 24 && V(3) == 28 && V(4) && V(5) == 21 &&
	  V(6) == 3 && V(7) == 0 && V(8) == 1 && V(9) == 1 && V(10) == 0 &&
	  V(11) && V(12) == 0);
    Shot(1);

    /* 2. the geometry */
    step(2);
    printf("geometry: %u %u %u %u %u %u %u\n", V(0), V(1), V(2), V(3),
	   V(4), V(5), V(6));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4) && V(5) && V(6));

    /* 3. the hand clicked: three cards to the talon */
    step(3);
    printf("hand: hand %u, talon %u, face up %u, Undo %u, donor the hand"
	   " %u, score %d\n", V(0), V(1), V(2), V(3), V(4), (short) V(5));
    CHECK(V(0) == 21 && V(1) == 3 && V(2) && V(3) && V(4) && V(5) == 0);
    Shot(3);

    /* 4. the hand through, then flushed */
    step(4);
    printf("flush: hand %u talon %u; after one more: hand %u, talon %u,"
	   " times through %u, score %d, donor the talon %u, hand face down"
	   " %u\n", V(0), V(1), V(2), V(3), V(4), (short) V(5), V(6), V(7));
    CHECK(V(0) == 0 && V(1) == 24 && V(2) == 24 && V(3) == 0 && V(4) == 1 &&
	  V(5) == 0 && V(6) && V(7));

    /* 5. Undo of the flush */
    step(5);
    printf("undo flush: hand %u, talon %u, times through %u, Undo %u,"
	   " 52 cards %u\n", V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) == 0 && V(1) == 24 && V(2) == 0 && V(3) == 0 && V(4));

    /* 6. an ace to a foundation */
    step(6);
    printf("ace: found %u, dealt %u, foundation cards %u, tableau %u,"
	   " 10 points %u, face down unchanged %u, donor the column %u, Undo"
	   " %u\n", V(0), V(1), V(2), V(3), V(4), V(5), V(6), V(7));
    CHECK(V(0) && V(1) && V(2) == 1 && V(3) == 27 && V(4) && V(5) && V(6) &&
	  V(7));
    Shot(6);

    /* 7. Undo of it */
    step(7);
    printf("undo ace: foundation cards %u, tableau %u, score back %u,"
	   " column back %u, ace on top %u, Undo %u; again and a card turned"
	   " up: face down %u, up %u, 5 points %u, one less %u; undone: the ace"
	   " is back %u, score as before %u [%u %u %d %u]\n", V(0), V(1), V(2), V(3), V(4), V(5),
	   V(6), V(7), V(8), V(9), V(10), V(11), V(12), V(13), (short) V(14),
	   V(15));
    CHECK(V(0) == 0 && V(1) == 28 && V(2) && V(3) && V(4) && V(5) == 0);
    CHECK(V(6) == V(7) && V(6) == V(8) && V(6) == V(9));

    /* 8. the options with no game in progress */
    step(8);
    printf("options: advanced %u %u %u; intermediate %u %u; beginner %u"
	   " %u; draw 1: %u, hand %u talon %u; muted %u, not %u\n", V(0),
	   V(1), V(2), V(3), V(4), V(5), V(6), V(7), V(8), V(9), V(10),
	   V(11));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4) && V(5) && V(6) && V(7) == 1 &&
	  V(8) == 23 && V(9) == 1 && V(10) == 1 && V(11));
    Shot(8);

    /* 9-11. a game in progress: the draw number asks; No */
    step(9);
    POLL(10, V(0));
    printf("ask: box up %u\n", V(0));
    CHECK(V(0));
    POLL(11, V(0) == 1 && V(2) == 23 && V(4));
    printf("no: draw number %u, list %u, hand %u, talon %u, box gone %u\n",
	   V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) == 1 && V(1) == 1 && V(2) == 23 && V(3) == 1 && V(4));
    /* 12-13. and Yes: a new game with three cards */
    step(12);			/* (clears the answer of step 10) */
    POLL(12, V(0));
    printf("ask: box up %u\n", V(0));
    CHECK(V(0));
    step(13);
    printf("yes: draw number %u, hand %u, talon %u, dealt %u, no donor"
	   " %u, box gone %u, list %u\n", V(0), V(1), V(2), V(3), V(4), V(5),
	   V(6), V(7));
    CHECK(V(0) == 3 && V(1) == 24 && V(2) == 0 && V(3) && V(4) == 0 && V(5));

    /* 14. vegas */
    step(14);
    printf("vegas: scoring %u, -52 and the cash %u, score display %u, no"
	   " time %u, flush ok %u, not after two times through %u, ok again"
	   " %u\n", V(0), V(1), V(2), V(3), V(4), V(5), V(6));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4) && V(5) && V(6));
    step(15);
    printf("minimum: -25000 %u, -100 %u\n", V(0), V(1));
    CHECK(V(0) && V(1));

    /* 16-17. the countdown, out of time */
    step(16);
    printf("countdown: scoring %u, time %u, countdown %u, time display %u,"
	   " no score %u, after ticks %u, out of time: time %u, expired %u\n",
	   V(0), V(1), V(2), V(3), V(4), V(5), V(6), V(7));
    CHECK(V(0) && V(1) == 420 && V(2) == 420 && V(3) && V(4) &&
	  V(5) <= 417 && V(5) >= 410 && V(6) == 0 && V(7));
    POLL(17, V(0));
    printf("out of time: box up %u\n", V(0));
    CHECK(V(0));

    /* 18-20. standard timed with a game in progress: asks, Yes */
    step(18);
    POLL(19, V(0));
    printf("ask: box up %u\n", V(0));
    CHECK(V(0));
    step(20);
    printf("timed: scoring %u, time %u, tax countdown %u; ticks: time %u,"
	   " countdown %u, both displays %u\n", V(0), V(1), V(2), V(3), V(4),
	   V(5));
    CHECK(V(0) && V(1) <= 1 && V(2) == 11 && V(3) >= 2 && V(3) <= 8 &&
	  V(4) <= 9 && V(4) >= 3 && V(5));

    /* 21-24. the auto finish and the win */
    step(21);
    printf("auto finish: cards %u, in the tableau %u, Auto Finish shown %u,"
	   " New Game gone %u\n", V(0), V(1), V(2), V(3));
    CHECK(V(0) == 52 && V(1) && V(2) && V(3));
    Shot(21);
    step(22);
    POLL(23, V(0));
    printf("win: dialog answered %u\n", V(0));
    CHECK(V(0));
    step(24);
    printf("won: foundations %u, tableau %u, won %u, time stopped %u, Undo"
	   " %u, Auto Finish gone %u, New Game shown %u\n", V(0), V(1), V(2),
	   V(3), V(4), V(5), V(6));
    CHECK(V(0) == 52 && V(1) == 0 && V(2) && V(3) && V(4) == 0 && V(5) &&
	  V(6));
    Shot(24);
    step(25);
    printf("new game: winner's back %u, not won %u, hand %u, dealt %u, 52"
	   " cards %u\n", V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) && V(1) && V(2) == 24 && V(3) && V(4));

    /* 26. the options saved */
    step(26);
    printf("saved: draw %u, scoring %u, level %u, countdown %u, back %u\n",
	   V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4));

    /* 27. quit: the game goes and the UI with it */
    step(27);
    WAIT_FOR(!Find("solitair"));
    printf("quit: game gone %u\n", !Find("solitair"));
    CHECK(!Find("solitair"));

    /* the driver goes; the UI shuts down with the game */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("soltest "));
    CHECK(!Find("soltest "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
