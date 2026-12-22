/*
 * test_gwpoker.c -- Poker (Appl/Games/GWPoker, gwpoker.geo), started as
 * the UI starts an application (as test_pyramid.c): booted with the Motif
 * specific UI on the host video driver, "[ui] execOnStartup = gwpoker",
 * on the cards library and its default deck.  The test driver gwptest
 * (Geode/gwptest.goc), a process of its own, sends the game's objects what
 * the user would and checks the game against a model of poker of its own
 * (Port32/ABI.md 13er): up; the table; the wager and the cash; the rating
 * of hands of every kind and of random hands without wild cards, with
 * jokers wild and with deuces wild; the payoffs; the payoff chart; the
 * flashing; rounds of the game (deal, cards drawn, bets settled); the
 * loan, going broke; cashing out; quit.
 *
 * GWP_SHOT=<file with %d>: the screen (640x480) as a PPM at the steps of
 * GWP_SHOT_AT (several separated by commas, "all": every step).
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
    X(cards) X(gwpoker) X(gwptest) X(compress)
#define MN_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
MN_EMBEDDED(MN_DECL)
extern const unsigned char geodeck_vm[];
extern const unsigned long geodeck_vm_size;
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as gwptest.goc */
typedef struct {
    GeodeHandle	GWTS_process;
    word	GWTS_attached;
    word	GWTS_vals[16];
} GWTState;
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
    const char *f = getenv("GWP_SHOT"), *at = getenv("GWP_SHOT_AT");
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
	"execOnStartup = gwpoker\r\n"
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
    GWTState *st;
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
	strcpy(slash + 1, "GWPTOP");
    } else
	strcpy(top, "GWPTOP");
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
    WAIT_FOR(Find("gwpoker "));
    app = Find("gwpoker ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("gwptest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->GWTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->GWTS_vals[i])

    /* 1. up: the hand with the two jokers, the first wager */
    POLL(1, V(0) && V(1) == 54 && V(2) == 95 && V(3) == 5 && V(6));
    printf("up: primary %u, hand %u, cash %u, wager %u, markers %u,"
	   " status %u, lines %u, decks %u, line %u, no flasher %u\n",
	   V(0), V(1), V(2), V(3), V(4), V(5), V(6), V(7), V(8), V(9));
    CHECK(V(0) && V(1) == 54 && V(2) == 95 && V(3) == 5 && V(4) == 1 &&
	  V(5) == 0 && V(6) && V(7) == 0 && V(8) && V(9));
    Shot(1);

    /* 2. the table */
    step(2);
    printf("table: hand %u, decks %u %u %u, line %u, line2 %u, chart %u,"
	   " display %u, pair shown %u, five hidden %u\n", V(0), V(1), V(2),
	   V(3), V(4), V(5), V(6), V(7), V(8), V(9));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4) && V(5) && V(6) && V(7) &&
	  V(8) && V(9));

    /* 3. the wager and the cash */
    step(3);
    printf("wager: %u of %u steps as the model, last wager %u; free money"
	   " %u; maximum %u, 7000 -> %u, 4000 -> %u; -5000 -> %u; start"
	   " again %u; funds %u\n", V(0), V(1), V(2), V(3), V(4), V(5), V(6),
	   V(7), V(8), V(9));
    CHECK(V(0) == V(1) && V(1) == 8 && V(3) && V(4) == 5000 &&
	  V(5) == 5000 && V(6) == 4000 && V(7) == 1 && V(8) && V(9) == 90);

    /* 4-6. the rating of hands in the three games */
    for (i = 4; i <= 6; i++) {
	static const char *const games[] = { "no wild", "jokers wild",
					     "deuces wild" };

	step(i);
	printf("rating (%s): %u hands of every kind, %u wrong, model wrong"
	       " %u; %u random hands, %u different from the model; kinds"
	       " %#x\n", games[i - 4], V(0), V(1), V(2), V(3), V(4), V(5));
	CHECK(V(0) >= 10 && V(1) == 0 && V(2) == 0 && V(3) == 400 &&
	      V(4) == 0);
    }

    /* 7. the payoffs */
    step(7);
    printf("payoffs: %u rated, %u wrong, flashes wrong %u, no flash when"
	   " broke %u\n", V(0), V(1), V(2), V(3));
    CHECK(V(0) == 32 && V(1) == 0 && V(2) == 0 && V(3));

    /* 8. the chart of each game */
    step(8);
    printf("chart: none: pair %u five %u line %u; jokers: %u %u %u;"
	   " deuces: %u %u %u\n", V(0), V(1), V(2), V(3), V(4), V(5), V(6),
	   V(7), V(8));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4) && V(5) && V(6) && V(7) &&
	  V(8));

    /* 9. the flashing */
    step(9);
    printf("flash: white %u, red %u, registered %u; taken over %u, now %u;"
	   " stopped %u, white %u, quiet %u\n", V(0), V(1), V(2), V(3), V(4),
	   V(5), V(6), V(7));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4) && V(5) && V(6) && V(7));

    /* 10-16. rounds of the game */
    for (i = 10; i <= 16; i++) {
	step(i);
	printf("round %d: dealt %u, no joker %u, draw line %u, played %u,"
	       " cards %u, hand count %u, cash/wager %u, line2 %u, rated %u,"
	       " flash %u, lines %u, deal line %u (rating %u, cash %u,"
	       " wager %u)\n", i - 9, V(0), V(1), V(2), V(3), V(4), V(5),
	       V(6), V(7), V(8), V(9), V(10), V(11), V(12), V(13), V(14));
	CHECK(V(0) && V(1) && V(2) && V(3) && V(4) && V(5) && V(6) && V(7) &&
	      V(8) && V(9) && V(10) && V(11));
    }
    CHECK(V(12) <= 13);
    Shot(16);

    /* 17. the loan */
    step(17);
    printf("loan: box %u, text %u, loan box %u, 100 more %u, lines %u,"
	   " box gone %u, deal line %u, markers %u\n", V(0), V(1), V(2),
	   V(3), V(4), V(5), V(6), V(7));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4) && V(5) && V(6) &&
	  V(7) == 2);

    /* 18-19. cashing out with a loss */
    step(18);
    printf("cash out: markers %u, dialog %u\n", V(0), V(1));
    CHECK(V(0) && V(1));
    step(19);
    printf("after: markers %u, 95 and 5 %u, lines %u, deal line %u,"
	   " line2 empty %u, hand %u\n", V(0), V(1), V(2), V(3), V(4), V(5));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4) && V(5));

    /* 20-21. cashing out at even money */
    step(20);
    printf("even: dialog %u\n", V(0));
    CHECK(V(0));
    POLL(21, V(0) && V(1) && V(2));
    printf("after even: new game %u, lines %u, hand %u\n", V(0), V(1),
	   V(2));
    CHECK(V(0) && V(1) && V(2));
    Shot(21);

    /* 22. quit: the game goes and the UI with it */
    step(22);
    WAIT_FOR(!Find("gwpoker "));
    printf("quit: game gone %u\n", !Find("gwpoker "));
    CHECK(!Find("gwpoker "));

    /* the driver goes; the UI shuts down with the game */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("gwptest "));
    CHECK(!Find("gwptest "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
