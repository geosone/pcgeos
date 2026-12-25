/*
 * test_bjack.c -- Black Jack (Appl/Games/BJack, bjack.geo), started as the UI
 * starts an application (as test_solitaire.c): booted with the Motif
 * specific UI on the host video driver, "[ui] execOnStartup = bjack", on
 * the cards library and its default deck.  The test driver bjatest
 * (Geode/bjatest.goc) sends the game's objects what the user would and
 * looks at the decks (Port32/ABI.md 13dd).  The computers' play is random
 * (TimerGetCount seeds it): the checks hold for every deal; the boxes of the
 * game are answered through their IC_OK commands.
 *
 * BJK_SHOT=<file with %d>: the screen as a PPM at the steps of BJK_SHOT_AT.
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
#include <unistd.h>

/* every line of the report at once to the file (a hang under dosrun leaves
 * the report as far as it went) */
#define printf(...) (printf(__VA_ARGS__), fflush(stdout), (void) fsync(1))

#define MN_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(game) X(wav) X(sound) X(stream) \
    X(cards) X(bjack) X(bjatest) X(compress)
#define MN_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
MN_EMBEDDED(MN_DECL)
extern const unsigned char geodeck_vm[];
extern const unsigned long geodeck_vm_size;
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as bjatest.goc */
#define NVALS 32
typedef struct {
    GeodeHandle	BJTS_process;
    word	BJTS_attached;
    word	BJTS_w0;
    word	BJTS_yes;
    word	BJTS_ins;
    word	BJTS_vals[NVALS];
    char	BJTS_cash[40];
    char	BJTS_bet[40];
    char	BJTS_line[200];
    char	BJTS_hand[40];
    char	BJTS_deck1[60];
    char	BJTS_deck2[60];
    char	BJTS_deck3[60];
} BJTState;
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
    const char *f = getenv("BJK_SHOT"), *at = getenv("BJK_SHOT_AT");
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
	"execOnStartup = bjack\r\n"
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
    BJTState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    int i, game;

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
	strcpy(slash + 1, "BJKTOP");
    } else
	strcpy(top, "BJKTOP");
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
    WAIT_FOR(Find("bjack   "));
    app = Find("bjack   ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("bjatest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->BJTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 300 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->BJTS_vals[i])
/* the values of the snapshot (step 1) */
#define STATUS	V(18)
#define CASH	V(30)
#define BET	V(31)
#define SNAP()	step(1)
/* (the light snapshot, when a box may be up: the game's thread blocked in
 * a box answers no messages) */
#define LSNAP()	step(26)
#define SSNAP()	do { step(26); if (!BOXES()) step(1); } while (0)
#define BOXES()	(V(12) || V(13) || V(14) || V(15) || V(16) || V(17))

    /* 1. up: the texts, the cards in the hand, the table is empty */
    POLL(1, V(23) && V(1) == 52 && V(30) == 95 && V(31) == 5 && !strncmp(st->BJTS_line, "Welcome", 7));
    printf("up: app %u, hand %u, decks %u %u %u, discard %u, realized %u, "
	   "cash \"%s\", bet \"%s\"\n  line \"%.40s\", hand \"%s\", deck1 \"%s\"\n",
	   V(0), V(1), V(2), V(3), V(4), V(5), V(23), st->BJTS_cash,
	   st->BJTS_bet, st->BJTS_line, st->BJTS_hand, st->BJTS_deck1);
    CHECK(V(0) && V(1) == 52 && V(2) == 0 && V(3) == 0 && V(4) == 0 &&
	  V(5) == 0);
    CHECK(CASH == 95 && BET == 5 && STATUS == 0);
    CHECK(!strncmp(st->BJTS_line, "Welcome to Black Jack!", 22));
    CHECK(!strcmp(st->BJTS_hand, "Deal Me!"));
    CHECK(!strcmp(st->BJTS_deck1, "Dealer"));
    Shot(1);

    /* 2. the wager triggers: +25 and -5 (cash and bet), then 5 again */
    step(2);
    TimerSleep(10);
    SNAP();
    printf("+25: cash %u, bet %u\n", CASH, BET);
    CHECK(CASH == 70 && BET == 30);
    step(3);
    TimerSleep(10);
    SNAP();
    printf("-5: cash %u, bet %u\n", CASH, BET);
    CHECK(CASH == 75 && BET == 25);
    {
	/* back to 5: -20 in a few steps of the triggers (-25 is 1 at least) */
	step(3); step(3); step(3); step(3);
	TimerSleep(10);
	SNAP();
	printf("-20: cash %u, bet %u\n", CASH, BET);
	CHECK(CASH == 95 && BET == 5);
    }

    /* the games (the deal is random and the hand is shuffled at every
     * game, as the game does): a stay, a hit to the bust, a hit and a
     * stay, a double down, a split of a pair made from the first two
     * cards, insurance, stays with the boxes the game asks answered yes
     * and no.  The pay-off of every game is checked against the rules of
     * the game (the oracle of bjatest) */
    {
	static const struct {
	    const char *name;
	    word yes;		/* the boxes answered yes */
	    int play;		/* 0 stay, 1 hit to the bust, 2 hit, stay,
				 * 3 double down, 4 split, 5 insurance */
	} G[] = {
	    { "stay", 0, 0 },
	    { "hit to the bust", 0, 1 },
	    { "hit and stay", 0, 2 },
	    { "double down", 0, 3 },
	    { "split", 0, 4 },
	    { "insurance", 0, 5 },
	    { "stay, boxes yes", 15, 0 },
	    { "stay, boxes no", 0, 0 },
	    { "stay, boxes yes", 15, 0 },
	    { "split", 0, 4 },
	};
	const int NG = (int) (sizeof(G) / sizeof(G[0]));

	for (game = 0; game < NG; game++) {
	    word total0, w0, tries, last, same;

	    if (getenv("BJK_ONLY") && game + 1 != atoi(getenv("BJK_ONLY")))
		continue;
	    int played = 0, special = 0, quiet = 0;
	    sword delta, expect;

	    SNAP();
	    POLL(1, STATUS == 0 && V(23));
	    total0 = CASH + BET;
	    w0 = BET;
	    st->BJTS_w0 = w0;
	    st->BJTS_ins = 0;
	    st->BJTS_yes = G[game].yes;
	    /* a new game: the deal, the questions answered */
	    step(4);
	    for (tries = 0; tries < 900; tries++) {
		TimerSleep(5);
		LSNAP();
		if (V(12) || V(13) || V(14) || V(15)) {
		    quiet = 0;
		    step(5);
		    TimerSleep(10);
		    continue;
		}
		/* (the questions come one after the other, from the game's
		 * thread: the player plays when none came for a while) */
		if (STATUS == 1 && ++quiet >= 12)
		    break;
		if (STATUS == 0 && tries > 60)
		    break;		/* over at once */
	    }
	    SNAP();
	    printf("game %d (%s): status %u, dealer %u cards (sum %u/%u), "
		   "player %u cards (sum %u/%u), special %u, line \"%.50s\"\n",
		   game + 1, G[game].name, STATUS, V(2), V(6), V(7), V(3),
		   V(8), V(9), V(19), st->BJTS_line);
	    /* (two cards for the dealer at the start; when a box answered yes
	     * doubled down the game has already gone on, the dealer plays) */
	    CHECK((V(2) == 2 || (V(19) & 1)) && V(3) >= 2 &&
		  V(6) == V(7) && V(8) == V(9));
	    Shot(2 + game);
	    if (STATUS == 1) {
		played = 1;
		switch (G[game].play) {
		case 1:
		    /* hit until the sum is over 21 (the game stays by
		     * itself) */
		    for (tries = 0; tries < 40 && STATUS == 1; tries++) {
			step(8);
			TimerSleep(20);
			LSNAP();
			if (V(12) || V(13) || V(14) || V(15))
			    step(5);
		    }
		    break;
		case 2:
		    step(8);
		    TimerSleep(40);
		    LSNAP();
		    if (STATUS == 1)
			step(7);
		    break;
		case 3:
		    step(9);
		    break;
		case 5:
		    st->BJTS_ins = 1;
		    step(24);
		    TimerSleep(40);
		    step(7);
		    break;
		case 4:
		    step(22);
		    printf("  pair of rank %u\n", V(0));
		    if (!V(0)) {
			step(7);
			break;
		    }
		    step(10);
		    for (tries = 0; tries < 20; tries++) {
			LSNAP();
			if (V(19) & 2)
			    break;
			TimerSleep(40);
		    }
		    SNAP();
		    printf("  split: special %u, wager %u, deck2 %u cards, "
			   "deck3 %u cards\n", V(19), V(20), V(3), V(4));
		    CHECK((V(19) & 2) && V(4) >= 2);
		    for (tries = 0; tries < 60; tries++) {
			LSNAP();
			if (STATUS == 0)
			    break;
			if (STATUS == 1 || STATUS == 2)
			    step(7);
			TimerSleep(40);
		    }
		    break;
		default:
		    step(7);
		    break;
		}
	    }
	    /* a pair dealt in a game whose boxes are answered yes is split
	     * (the box asks, the answer is yes): the second hand is played
	     * too, or the game waits for it and the dealer never plays */
	    if (played && G[game].play != 4) {
		for (tries = 0; tries < 60; tries++) {
		    LSNAP();
		    if (STATUS == 0 || !(V(19) & 2))
			break;
		    if (STATUS == 1 || STATUS == 2)
			step(7);
		    TimerSleep(40);
		}
	    }
	    /* the end of the game: Deal Me! and the status waiting; the
	     * dealer plays on after the hand shows "Deal Me!": the game is
	     * over when the line is not the dealer's and the money stays */
	    last = 0xffff;
	    same = 0;
	    for (tries = 0; tries < 1500; tries++) {
		TimerSleep(10);
		LSNAP();
		if (V(12) || V(13) || V(14) || V(15)) {
		    step(5);
		    same = 0;
		    continue;
		}
		if (STATUS == 0)
		    SNAP();
		if (STATUS == 0 && !strcmp(st->BJTS_hand, "Deal Me!") &&
		    V(3) >= 2 && strncmp(st->BJTS_line, "Dealer plays", 12)) {
		    same = (CASH == last) ? same + 1 : 0;
		    last = CASH;
		    if (same >= 15)
			break;
		} else {
		    same = 0;
		}
	    }
	    special = V(19);
	    step(11);
	    expect = (sword) V(0);
	    delta = (sword) (CASH + BET) - (sword) total0;
	    printf("  over: status %u, hand \"%s\", special %d, dealer %u (%u cards), "
		   "player %u (%u), second %u (%u); money %d -> %u: change %d, "
		   "expected %d\n  line \"%.60s\", deck2 \"%s\"\n",
		   STATUS, st->BJTS_hand, special, V(24), V(27), V(25), V(28),
		   V(26), V(29), (int) total0, CASH + BET, (int) delta,
		   (int) expect, st->BJTS_line, st->BJTS_deck2);
	    CHECK(STATUS == 0 && !strcmp(st->BJTS_hand, "Deal Me!"));
	    CHECK(delta == expect);
	    CHECK(V(6) == V(7) && V(8) == V(9) && V(10) == V(11));
	    if (played && G[game].play == 3)
		CHECK(special & 1);
	    /* the dealer stands on 17 or more unless the player has busted
	     * or has black jack */
	    if (played && V(25) <= 21 &&
		!(V(25) == 21 && V(28) == 2 && !(special & 2)))
		CHECK(V(24) >= 17);
	    (void) w0;
	    TimerSleep(10);
	}
    }

    /* 3. the loan: signed, 100 more cash, the marker */
    SNAP();
    {
	word cash0 = CASH, markers0 = V(22);

	step(14);
	POLL(26, V(17));
	printf("loan box: realized %u\n", V(17));
	CHECK(V(17));
	step(25);
	TimerSleep(10);
	step(15);
	for (i = 0; i < 100; i++) {
	    TimerSleep(10);
	    SSNAP();
	    if (!V(17) && CASH == cash0 + 100)
		break;
	}
	printf("loan: cash %u -> %u, markers %u -> %u, line \"%.30s\"\n", cash0,
	       CASH, markers0, V(22), st->BJTS_line);
	CHECK(CASH == cash0 + 100 && V(22) == markers0 + 1);
	CHECK(!strncmp(st->BJTS_line, "Welcome to Black Jack!", 22));
    }

    /* 4. cashing out: the notification box, the game starts afresh */
    step(16);
    for (i = 0; i < 300; i++) {
	TimerSleep(5);
	step(12);
	if (V(0))
	    break;
    }
    printf("cash out: notification boxes %u\n", V(0));
    CHECK(V(0) >= 1);
    step(13);
    for (i = 0; i < 100; i++) {
	TimerSleep(10);
	SSNAP();
	if (CASH == 95 && BET == 5 && V(22) == 1)
	    break;
    }
    printf("after: cash %u, bet %u, markers %u, line \"%.30s\", hand \"%s\"\n",
	   CASH, BET, V(22), st->BJTS_line, st->BJTS_hand);
    CHECK(CASH == 95 && BET == 5 && V(22) == 1 && STATUS == 0);
    CHECK(!strcmp(st->BJTS_hand, "Deal Me!"));

    /* 5. broke: the box, the loan from it */
    step(17);
    POLL(26, V(16));
    printf("bust: box realized %u, wager %u\n", V(16), V(20));
    CHECK(V(16));
    step(18);
    for (i = 0; i < 300; i++) {
	TimerSleep(5);
	SSNAP();
	if (V(17)) {
	    step(15);
	    TimerSleep(10);
	    continue;
	}
	if (!V(16) && STATUS == 0 && V(22) == 2)
	    break;
    }
    printf("borrowed from the box: box %u, cash %u, bet %u, markers %u, "
	   "status %u\n", V(16), CASH, BET, V(22), STATUS);
    CHECK(!V(16) && V(22) == 2 && STATUS == 0 && BET == 5);

    /* 6. broke, the cash out from the box */
    step(17);
    POLL(26, V(16));
    CHECK(V(16));
    step(19);
    for (i = 0; i < 300; i++) {
	TimerSleep(5);
	step(12);
	if (V(0))
	    break;
    }
    step(13);
    for (i = 0; i < 100; i++) {
	TimerSleep(10);
	SSNAP();
	if (!V(16) && CASH == 95 && BET == 5 && V(22) == 1 && STATUS == 0)
	    break;
    }
    printf("cashed out from the box: box %u, cash %u, bet %u, markers %u, "
	   "status %u\n", V(16), CASH, BET, V(22), STATUS);
    CHECK(!V(16) && CASH == 95 && BET == 5 && V(22) == 1 && STATUS == 0);
    Shot(20);

    /* 7. quit: the game goes and the UI with it */
    step(20);
    WAIT_FOR(!Find("bjack   "));
    printf("quit: game gone %u\n", !Find("bjack   "));
    CHECK(!Find("bjack   "));

    /* the driver goes; the UI shuts down with the game */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("bjatest "));
    CHECK(!Find("bjatest "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
