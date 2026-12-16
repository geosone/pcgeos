/*
 * test_hearts.c -- Hearts (Appl/Games/Hearts, hearts.geo), started as the UI
 * starts an application (as test_solitaire.c): booted with the Motif
 * specific UI on the host video driver, "[ui] execOnStartup = hearts", on
 * the cards library and its default deck.  The test driver heartest
 * (Geode/heartest.goc) sends the game's objects what the user would and
 * looks at the decks (Port32/ABI.md 13dd).  No Yes/No dialog steps
 * (HEARTS_DIALOG_STEPS, TODO).
 *
 * HRT_SHOT=<file with %d>: the screen as a PPM at the steps of HRT_SHOT_AT.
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
    X(cards) X(hearts) X(heartest) X(compress)
#define MN_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
MN_EMBEDDED(MN_DECL)
extern const unsigned char geodeck_vm[];
extern const unsigned long geodeck_vm_size;
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as heartest.goc */
typedef struct {
    GeodeHandle	HETS_process;
    word	HETS_attached;
    word	HETS_vals[20];
} HETState;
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
    const char *f = getenv("HRT_SHOT"), *at = getenv("HRT_SHOT_AT");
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
	"execOnStartup = hearts\r\n"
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
    HETState *st;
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
	strcpy(slash + 1, "HRTTOP");
    } else
	strcpy(top, "HRTTOP");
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
    WAIT_FOR(Find("hearts  "));
    app = Find("hearts  ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("heartest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->HETS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->HETS_vals[i])

    /* 1. up: 13 cards in each of the four hands */
    POLL(1, V(1) == 13);
    printf("up: app %u, mine %u, computers %u %u %u, hand %u, discard %u,"
	   " realized %u, pass trigger %u\n", V(0), V(1), V(2), V(3), V(4),
	   V(5), V(6), V(7), V(8));
    CHECK(V(0) && V(1) == 13 && V(2) == 13 && V(3) == 13 && V(4) == 13 &&
	  V(5) == 0 && V(6) == 0);
    Shot(1);

    /* 2. three cards selected to pass */
    step(2);
    printf("select: in the pass array %u, passing %u\n", V(0), V(1));
    CHECK(V(0) == 3 && V(1));

    /* 3. the pass trigger */
    step(3);
    for (i = 0; i < 300; i++) {
	TimerSleep(10); step(4);
	if (i >= 5 && V(1) == 13 && V(2) + V(3) + V(4) + V(0) == 39 &&
	    !(V(5) & 2))
	    break;
    }
    printf("passed: discard %u, mine %u, computers %u %u %u, attrs %u\n",
	   V(0), V(1), V(2), V(3), V(4), V(5));
    CHECK(V(1) == 13 && V(2) + V(3) + V(4) + V(0) == 39 && V(2) >= 12 &&
	  V(3) >= 12 && V(4) >= 12 && !(V(5) & 2));
    Shot(3);

    /* 4-5. the computers play until the human's turn (the discard deck
     * stays), the human plays */
    {
	word last = 99;

	for (i = 0; i < 100; i++) {
	    TimerSleep(90);
	    step(4);
	    if (V(0) == last)
		break;
	    last = V(0);
	}
    }
    printf("his turn: discard %u, mine %u\n", V(0), V(1));
    step(5);
    printf("play: legal card %u (index %u)\n", V(0), V(1));
    CHECK(V(0));
    for (i = 0; i < 100; i++) {
	TimerSleep(120);
	step(4);
	if (V(1) == 12 && (V(0) == 0 || V(0) < 4))
	    break;
    }
    printf("played: discard %u, mine %u, computers %u %u %u\n", V(0), V(1),
	   V(2), V(3), V(4));
    CHECK(V(1) == 12 && V(2) <= 12 && V(2) >= 11 && V(3) <= 12 &&
	  V(3) >= 11 && V(4) <= 12 && V(4) >= 11);

    /* 6. a new game */
    step(6);
    TimerSleep(60);
    step(4);
    printf("new game: mine %u, computers %u %u %u, discard %u\n", V(1), V(2),
	   V(3), V(4), V(0));
    CHECK(V(1) == 13 && V(2) == 13 && V(3) == 13 && V(4) == 13 && V(0) == 0);

    /* 7. quit: the game goes and the UI with it */
    step(7);
    WAIT_FOR(!Find("hearts  "));
    printf("quit: game gone %u\n", !Find("hearts  "));
    CHECK(!Find("hearts  "));

    /* the driver goes; the UI shuts down with the game */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("heartest "));
    CHECK(!Find("heartest "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
