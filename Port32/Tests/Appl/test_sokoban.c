/*
 * test_sokoban.c -- Sokoban (Appl/Games/Sokoban, sokoban.geo), started as
 * the UI starts an application (as test_msweep.c Mine Sweeper): booted with
 * the Motif specific UI on the host video driver, "[ui] execOnStartup =
 * sokoban".  The test driver sokotest (Geode/sokotest.goc), a process of
 * its own, plays the game as the user does and compares it with a model of
 * its own (Port32/ABI.md 13cv): up with level 1 as the text of its screen
 * says; random steps and pushes; the undo of a push; a position saved and
 * restored; the keys h j k l; the long moves; the mouse walking the man to a
 * far square; a level finished and the next one begun; quit.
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
    X(color) X(spool) X(math) X(ansic) X(sound) X(stream) \
    X(game) X(wav) X(sokoban) X(sokotest) X(compress)
#define TP_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
TP_EMBEDDED(TP_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as sokotest.goc */
typedef struct {
    GeodeHandle	SKTS_process;
    word	SKTS_attached;
    word	SKTS_checks, SKTS_fails, SKTS_failLine;
    word	SKTS_failLines[32];
    word	SKTS_vals[16];
} SKTState;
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

/* a file of the top read back (at most size bytes): its length */
static long GetFile(const char *rel, unsigned char *buf, size_t size)
{
    char path[300], *p;
    ghal_file *f;
    size_t done = 0;

    snprintf(path, sizeof(path), "%s%c%s", top, sep, rel);
    for (p = path; *p; p++)
	if (*p == '/')
	    *p = sep;
    if (ghal_fs_open(path, GHAL_FS_READ, &f) != GHAL_OK)
	return -1;
    ghal_fs_read(f, buf, size, &done);
    ghal_fs_close(f);
    return (long) done;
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
    const char *f = getenv("SOKOBAN_SHOT"), *at = getenv("SOKOBAN_SHOT_AT");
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
	"execOnStartup = sokoban\r\n"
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
    SKTState *st;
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
	strcpy(slash + 1, "SOKOTOP");
    } else
	strcpy(top, "SOKOTOP");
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
    ClearDir("DOCUMENT");
    Put("geos.ini", ini, sizeof(ini) - 1);
#define TP_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    TP_EMBEDDED(TP_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("sokoban "));
    app = Find("sokoban ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("sokotest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->SKTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->SKTS_vals[i])

    /* 0. the New/Open dialog is up: a new game; the name box asks for the
     * name of the player (the high score list), then the document is made */
    Shot(0);
    step(10);
    POLL(40, V(0));
    printf("new game: name box %u\n", V(0));
    CHECK(V(0));
    step(41);
    POLL(42, V(0));
    printf("new game: document %u\n", V(0));
    CHECK(V(0));

    /* 1. up: level 1, nothing moved, the map as the text says */
    POLL(1, V(0) && V(3) == 19 && V(4) == 11 && V(5) == 6);
    printf("up: level 1 %u, bad squares %u, bad counts %u, columns %u, rows"
	   " %u, bags %u, man at %u,%u\n", V(0), V(1), V(2), V(3), V(4), V(5),
	   V(6), V(7));
    CHECK(V(0) && V(1) == 0 && V(2) == 0 && V(3) == 19 && V(4) == 11 &&
	  V(5) == 6);
    Shot(1);
    if (stop == 1) goto quit;

    /* 2. 300 random steps */
    step(2);
    printf("random steps: bad squares %u, bad counts %u, moves %u, pushes"
	   " %u, still level 1 %u\n", V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) == 0 && V(1) == 0 && V(4));
    Shot(2);

    /* 3. a push and its undo */
    step(3);
    printf("undo: a push found %u, as the model before %u; after the undo:"
	   " squares %u, counts %u\n", V(0), V(1) == 0, V(2), V(3));
    CHECK(V(0) && V(1) == 0 && V(2) == 0 && V(3) == 0);

    /* 4. a position saved and restored */
    step(4);
    printf("position: before the restore: bad %u; after: squares %u,"
	   " counts %u\n", V(0), V(1), V(2));
    CHECK(V(0) == 0 && V(1) == 0 && V(2) == 0);

    /* 5. the keys */
    step(5);
    printf("keys: bad squares %u, bad counts %u\n", V(0), V(1));
    CHECK(V(0) == 0 && V(1) == 0);

    /* 6. the long moves */
    step(6);
    printf("long moves: %u of 24 as the model, bad squares %u, bad counts"
	   " %u\n", V(0), V(1), V(2));
    CHECK(V(0) == 24 && V(1) == 0 && V(2) == 0);
    Shot(6);

    /* 7. the mouse */
    step(7);
    printf("mouse: a far square %u, the man there %u, as many moves as"
	   " steps %u\n", V(0), V(1), V(2));
    CHECK(V(0) && V(1) && V(2));
    Shot(7);

    /* 7b. the game saved as DOCUMENT/SOKOSAVE, closed, opened again */
    step(11);
    printf("saved: file written %u, clean %u\n", V(0), V(1));
    CHECK(V(0) && V(1));
    step(12);
    printf("closed: closed %u, no document %u\n", V(0), V(1));
    CHECK(V(0) && V(1));
    step(13);
    POLL(14, V(0) && V(1) && V(2) && V(3) && V(4));
    printf("reopened: document %u, level and counts %u, map %u, saved position %u, state %u\n", V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4));

    /* 8. a level finished: the next one begins */
    step(8);
    printf("level done: level 2 %u, the level's text %u, bad squares %u,"
	   " bad counts %u\n", V(0), V(1), V(2), V(3));
    CHECK(V(0) && V(1) && V(2) == 0 && V(3) == 0);
    POLL(15, V(0) && V(1));
    printf("game saved at the advance: document %u, clean %u\n", V(0), V(1));
    CHECK(V(0) && V(1));
    Shot(8);

    /* 9. the sound option: the selector, off and on reach the game */
    step(9);
    printf("sound: selector as the game %u, default %u, off applied %u, on"
	   " applied %u\n", V(0), V(1), V(2), V(3));
    CHECK(V(0) && V(1) && V(2) && V(3));

    /* 10. the game closed: it is on the high score list */
    step(16);
    POLL(17, V(0));
    printf("closed: the congratulations box %u\n", V(0));
    CHECK(V(0));
    step(18);
    POLL(19, V(0) && V(1));
    printf("congratulated: box gone %u, document gone %u\n", V(0), V(1));
    CHECK(V(0) && V(1));
    step(21);
    printf("score: formula %u %u %u %u\n", V(0), V(1), V(2), V(3));
    CHECK(V(0) && V(1) && V(2) && V(3));

    /* an external level: the file of the player (rows end with CR LF) */
    ClearDir("DOCUMENT/Sokoban Levels");
    Put("DOCUMENT/Sokoban Levels", NULL, 0);
    Put("DOCUMENT/Sokoban Levels/level003.sok", "#####\r\n#@$.#\r\n#####\r\n", 21);
    step(22);
    POLL(23, V(0) && V(1) && V(2) && V(3) && V(4) && V(5));
    printf("external level: flag %u, level %u, size %u, bag %u, man %u, squares %u\n", V(0), V(1), V(2), V(3), V(4), V(5));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4) && V(5));
    step(24);
    POLL(25, V(0) && V(1) && V(2));
    printf("internal level again: flag cleared %u, level %u, map %u\n", V(0), V(1), V(2));
    CHECK(V(0) && V(1) && V(2));

    /* the level editor: a level made with the mouse, saved, loaded, resized */
    step(50);
    POLL(51, V(0) && V(1) && V(2) && V(3) && V(4));
    printf("editor: new level: size %u, no man %u, dirty %u, number %u, all floor %u\n", V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4));
    step(52);
    POLL(53, V(0) && V(1) && V(2) && V(3) && V(4) && V(5));
    printf("editor: clicks: corner %u, edge %u, man bag goal %u, man at 1,1 %u, far corner %u, floor and side %u\n", V(0), V(1), V(2), V(3), V(4), V(5));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4) && V(5));
    step(54);
    POLL(55, V(0) && V(1) && V(2));
    printf("editor: saved: clean %u, counts %u, outside grass %u\n", V(0), V(1), V(2));
    Shot(9);
    CHECK(V(0) && V(1) && V(2));
    {
	static const char want[] = "#######\r\n#@$.  #\r\n#     #\r\n#     #\r\n#######\r\n";
	unsigned char got[100];
	long n = GetFile("DOCUMENT/Sokoban Levels/level001.sok", got, sizeof(got));

	printf("editor: the file: %ld bytes, as the level %d\n", n, n == (long) sizeof(want) - 1 && !memcmp(got, want, sizeof(want) - 1));
	CHECK(n == (long) sizeof(want) - 1 && !memcmp(got, want, sizeof(want) - 1));
    }
    step(56);
    POLL(57, V(0) && V(1) && V(2) && V(3) && V(4));
    printf("editor: loaded again: size %u, counts %u, squares %u, walls and grass %u, clean %u\n", V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4));
    step(58);
    POLL(59, V(0) && V(1) && V(2) && V(3));
    printf("editor: resized: size %u, new floor %u, dirty %u, man kept %u\n", V(0), V(1), V(2), V(3));
    CHECK(V(0) && V(1) && V(2) && V(3));
    step(60);

quit:
    /* 20. quit: the game goes and the UI with it */
    printf("quit: sending\n");
    step(20);
    printf("quit: sent\n");
    WAIT_FOR(!Find("sokoban "));
    printf("quit: game gone %u\n", !Find("sokoban "));
    CHECK(!Find("sokoban "));

    printf("geode checks: %u, failed %u (first at sokotest.goc line %u)\n",
	   st->SKTS_checks, st->SKTS_fails, st->SKTS_failLine);
    for (i = 0; i < st->SKTS_fails && i < 32; i++)
	printf("  failed: sokotest.goc line %u\n", st->SKTS_failLines[i]);
    CHECK(!st->SKTS_fails);

    /* the driver goes; the UI shuts down with the game */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("sokotest "));
    CHECK(!Find("sokotest "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
