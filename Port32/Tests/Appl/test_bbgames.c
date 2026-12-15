/*
 * test_bbgames.c -- the games of Appl/Games and Appl/Breadbox, each
 * started as the UI starts an application (as test_clock.c the Clock):
 * booted with the Motif specific UI on the host video driver, "[ui]
 * execOnStartup = <game>".  One program for all the games: its first
 * argument is the game (the file name of its geode), the second what
 * it is (its permanent name); the others are keys to press (decimal
 * characters).  The test driver bbgtest (Geode/bbgtest.goc), a process
 * of its own, looks at the application object and the primary it shows
 * on the screen, sends the keys and has the application quit.
 *
 * BBG_SHOT=<file with %d>: the screen (640x480) as a PPM after the
 * keys.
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

/* the geodes every game may use, and the games built (bbgames.h) */
#define BBG_LIBS(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(sound) X(stream) X(wav) X(game) X(compress) \
    X(bbgtest)
#include "bbgames.h"
#define BBG_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
#define BBG_GDECL(t, f) BBG_DECL(t)
BBG_LIBS(BBG_DECL)
BBG_GAMES(BBG_GDECL)
#ifdef BBG_HAVE_CARDS
BBG_DECL(cards)
extern const unsigned char geodeck_vm[];
extern const unsigned long geodeck_vm_size;
#endif
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;
extern const unsigned char bison_fnt[];
extern const unsigned long bison_fnt_size;
extern const unsigned char munchlevel_dat[];
extern const unsigned long munchlevel_dat_size;

/* as bbgtest.goc */
typedef struct {
    GeodeHandle	BBGS_process;
    word	BBGS_attached;
    word	BBGS_checks, BBGS_fails, BBGS_failLine;
    word	BBGS_failLines[32];
    word	BBGS_vals[16];
    char	BBGS_geode[GEODE_NAME_SIZE + 1];
    word	BBGS_keys[16];
} BBGState;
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
static int shotW = 640, shotH = 480;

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

static void Shot(void)
{
    const char *f = getenv("BBG_SHOT");
    FILE *o;
    int x, y, w = shotW, h = shotH;

    if (!f)
	return;
    TimerSleep(30);
    o = fopen(f, "wb");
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
    static const char ini1[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n";
    static const char ini2[] =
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
    char ini[1600], display[20] = "640x480", gname[GEODE_NAME_SIZE + 1], game[40];
    GeodeLoadError e;
    char *slash;
    GeodeHandle ui, app, drv;
    BBGState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    int i, n;

    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc < 3) {
	printf("usage: test_bbgames <game> <permanent name> [key...]\n");
	return 2;
    }
    snprintf(game, sizeof(game), "%s", argv[1]);
    memset(gname, ' ', GEODE_NAME_SIZE);
    gname[GEODE_NAME_SIZE] = 0;
    memcpy(gname, argv[2], strlen(argv[2]) < GEODE_NAME_SIZE ?
			   strlen(argv[2]) : GEODE_NAME_SIZE);
#ifdef __linux__
    setenv("GEOS_DISPLAY", "window", 1);
#endif
    strncpy(top, argv[0], sizeof(top) - 12);
    top[sizeof(top) - 12] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "BBGTOP");
    } else
	strcpy(top, "BBGTOP");
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
    }
    for (i = 3; i < argc; i++)
	if (!strncmp(argv[i], "display=", 8) && strlen(argv[i]) < 20) {
	    strcpy(display, argv[i] + 8);
	    sscanf(display, "%dx%d", &shotW, &shotH);
	}
    n = snprintf(ini, sizeof(ini), "%sexecOnStartup = %s\r\n"
		 "[screen 0]\r\ndriver = hostvid\r\n"
		 "device = Host Display: %s\r\n%s", ini1, game, display, ini2);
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
    Put("USERDATA/FONT/Bison.fnt", bison_fnt, bison_fnt_size);
    /* the directory of the ranking lists (GeoLadder) */
#ifdef BBG_HAVE_CARDS
    /* the default deck of the cards library */
    Put("USERDATA/DECK", NULL, 0);
    Put("USERDATA/DECK/Default Deck", geodeck_vm, geodeck_vm_size);
#endif
    /* the levels of Munch */
    Put("USERDATA/MunchData", NULL, 0);
    Put("USERDATA/MunchData/Level.dat", munchlevel_dat, munchlevel_dat_size);
    Put("USERDATA/Game", NULL, 0);
    ClearDir("USERDATA/Game");
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("geos.ini", ini, n);
#define BBG_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
#define BBG_GREG(t, f) GeodeRegisterImage(#f, t##_geode, t##_geode_size);
    BBG_LIBS(BBG_REG)
    BBG_GAMES(BBG_GREG)
#ifdef BBG_HAVE_CARDS
    BBG_REG(cards)
#endif

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find(gname));
    app = Find(gname);
    CHECK(app != 0);
    if (!app) {
	GeodeHandle t = GeodeLoad(game, GA_PROCESS, GA_LIBRARY, 0, 0, &e);

	printf("GeodeLoad %s: %p error %d\n", game, (void *) (size_t) t,
	       (int) e);
	return 1;
    }
    drv = GeodeLoad("bbgtest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->BBGS_attached);
    memcpy(st->BBGS_geode, gname, GEODE_NAME_SIZE + 1);
    for (i = 3, n = 0; i < argc && n < 15; i++)
	if (strncmp(argv[i], "display=", 8))
	    st->BBGS_keys[n++] = (word) atoi(argv[i]);

#define V(i)	(st->BBGS_vals[i])
    /* 1. up: the application, its primary on the screen */
    for (i = 0; i < 200; i++) {
	TimerSleep(5);
	step(1);
	if (V(0) && V(2))
	    break;
    }
    printf("%s up: application %u, windows %u, primary on screen %u\n", game,
	   V(0), V(1), V(2));
    CHECK(V(0) && V(1) >= 1 && V(2));
    Shot();

    /* 2. the keys, if any, and the application still has its primary */
    if (st->BBGS_keys[0]) {
	step(3);
	printf("%s keys: primary on screen %u\n", game, V(0));
	CHECK(V(0));
    }

    /* 3. quit */
    step(20);
    WAIT_FOR(!Find(gname));
    printf("%s quit: gone %u\n", game, !Find(gname));
    CHECK(!Find(gname));

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("bbgtest "));
    CHECK(!Find("bbgtest "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
