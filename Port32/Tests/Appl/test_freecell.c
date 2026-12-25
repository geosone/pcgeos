/*
 * test_freecell.c -- FreeCell (Appl/coop/FreeCell, freecell.geo), started
 * as the UI starts an application (as test_pyramid.c): booted with the
 * Motif specific UI on the host video driver, "[ui] execOnStartup =
 * freecell", on the cards library and its default deck.  The test driver
 * fctest (Geode/fctest.goc), a process of its own, sends the game's
 * objects what the user would and looks at the decks against its own
 * model of the game (Port32/ABI.md 13fs): up with the deal of 52
 * different cards (7, 7, 7, 7, 6, 6, 6, 6 on the work spaces), the
 * geometry of the 16 decks, a move to a free cell and its Undo, every top
 * card of a work space dragged to every other deck (it goes where the
 * rules say and nowhere else, each move undone), the sound on and a new
 * deal, the full drag, Redeal (answered No, then Yes: the first deal card
 * for card), New Game (answered No), the winning position and its
 * dialog, a new game after it, quit.
 *
 * FC_SHOT=<file with %d>: the screen (640x480) as a PPM at the steps of
 * FC_SHOT_AT (several separated by commas, "all": every step).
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
    X(cards) X(freecell) X(fctest) X(compress)
#define MN_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
MN_EMBEDDED(MN_DECL)
extern const unsigned char geodeck_vm[];
extern const unsigned long geodeck_vm_size;
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as fctest.goc */
typedef struct {
    GeodeHandle	FCTS_process;
    word	FCTS_attached;
    word	FCTS_vals[16];
} FCTState;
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
    const char *f = getenv("FC_SHOT"), *at = getenv("FC_SHOT_AT");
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
	"execOnStartup = freecell\r\n"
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
    FCTState *st;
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
	strcpy(slash + 1, "FCTOP");
    } else
	strcpy(top, "FCTOP");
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
    WAIT_FOR(Find("freecell"));
    app = Find("freecell");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("fctest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->FCTS_attached);

#define POLL(s, cond) \
    do { st->FCTS_vals[0] = 0; st->FCTS_vals[8] = 0; \
	for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->FCTS_vals[i])

    /* 1. up: the deal */
    POLL(1, V(0) && V(8) == 52);
    printf("up: primary %u, dealt 7777 6666 %u, 52 different %u, face up"
	   " %u, Redeal %u, Undo %u, state saved %u, not won %u, cards %u\n",
	   V(0), V(1), V(2), V(3), V(4), V(5), V(6), V(7), V(8));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4) == 1 && V(5) == 0 && V(6) &&
	  V(7) && V(8) == 52);
    Shot(1);

    /* 2. the geometry */
    step(2);
    printf("geometry: hand %u, free cells and foundations %u, work spaces"
	   " %u, card size %u\n", V(0), V(1), V(2), V(3));
    CHECK(V(0) && V(1) && V(2) && V(3));

    /* 3. a move to a free cell, the Undo */
    step(3);
    printf("free cell: moved %u, source one less %u, Undo %u; occupied"
	   " free cell refuses %u; Undo: back %u, Undo off %u, 52 %u\n",
	   V(0), V(1), V(2), V(3), V(4), V(5), V(6));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4) && V(5) && V(6));
    Shot(3);

    /* 4. every top card to every other deck, by the rules */
    step(4);
    printf("all moves: %u tried, %u legal, all undone %u, wrong %u, 52"
	   " %u\n", V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) >= 8 * 15 - 8 && V(1) >= 8 && V(2) && V(3) == 0 && V(4));

    /* 5. the sound on, a new deal */
    step(5);
    printf("sound: on %u; new deal as said %u, another %u, Undo off and"
	   " Redeal on %u, 52 %u\n", V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4));
    Shot(5);

    /* 6. the full drag */
    step(6);
    printf("full drag: set %u, moved %u, undone %u; outline again %u\n",
	   V(0), V(1), V(2), V(3));
    CHECK(V(0) && V(1) && V(2) && V(3));

    /* 7-11. Redeal: No, then Yes: the first deal again */
    step(7);
    printf("moves: two cards in free cells %u\n", V(0));
    CHECK(V(0));
    POLL(8, V(0));
    printf("redeal asked, No %u\n", V(0));
    CHECK(V(0));
    step(9);
    printf("after No: nothing changed %u\n", V(0));
    CHECK(V(0));
    POLL(10, V(0));
    printf("redeal asked again, Yes %u\n", V(0));
    CHECK(V(0));
    POLL(11, V(0));
    printf("redeal: dealt %u, the first deal card for card %u, Undo off"
	   " %u, 52 face up %u\n", V(0), V(1), V(2), V(3));
    CHECK(V(0) && V(1) && V(2) && V(3));
    Shot(11);

    /* 12-14. New Game asked, No */
    step(12);
    POLL(13, V(0));
    printf("new game asked, No %u\n", V(0));
    CHECK(V(0));
    step(14);
    printf("after No: unchanged %u; the winning position: 13 on each"
	   " foundation %u\n", V(0), V(1));
    CHECK(V(0) && V(1));

    /* 15. the dialog of the win */
    POLL(15, V(0));
    printf("win: dialog answered %u\n", V(0));
    CHECK(V(0));

    /* 16-17. after the win: a new game without asking */
    step(16);
    printf("won: marked %u, Undo and Redeal off %u\n", V(0), V(1));
    CHECK(V(0) && V(1));
    POLL(17, V(0) && V(1));
    printf("new game: dealt %u, not won %u, Redeal on and Undo off %u\n",
	   V(0), V(1), V(2));
    CHECK(V(0) && V(1) && V(2));
    Shot(17);

    /* 18. quit: the game goes and the UI with it */
    step(18);
    WAIT_FOR(!Find("freecell"));
    printf("quit: game gone %u\n", !Find("freecell"));
    CHECK(!Find("freecell"));

    /* the driver goes; the UI shuts down with the game */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("fctest  "));
    CHECK(!Find("fctest  "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
