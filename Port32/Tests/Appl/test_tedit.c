/*
 * test_tedit.c -- the Text File Editor (Appl/TEdit, tedit.app), started
 * as the UI starts an application (as test_calendar.c Calendar): booted
 * with the Motif specific UI on the host video driver, "[ui]
 * execOnStartup = tedit".  The test driver tetest (Geode/tetest.goc), a
 * process of its own, sends the editor's objects what the user would and
 * reads their state back (Port32/ABI.md 13cd): up; a DOS text file
 * opened (code page 437 to GEOS, CR-LF to CR, the closing Ctrl-Z gone);
 * a line typed, the document dirty; saved (GEOS to code page 437, CR to
 * CR-LF, the file's bytes checked here); closed; quit.
 *
 * TEDIT_SHOT=<file with %d>: the screen (640x480) as a PPM at the steps
 * of TEDIT_SHOT_AT (several separated by commas, "all": every step that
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

#define TE_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(spell) X(tedit) X(tetest) \
    X(compress)
#define TE_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
TE_EMBEDDED(TE_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as tetest.goc */
typedef struct {
    GeodeHandle	TETS_process;
    word	TETS_attached;
    word	TETS_checks, TETS_fails, TETS_failLine;
    word	TETS_failLines[32];
    word	TETS_vals[16];
    char	TETS_text[64];
} TETState;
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
 * runs share it): the documents, the state files */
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
    const char *f = getenv("TEDIT_SHOT"), *at = getenv("TEDIT_SHOT_AT");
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

/* a file of the top read back (at most size bytes): its length */
static long Get(const char *rel, unsigned char *buf, size_t size)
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

/* DOCUMENT\readme.txt: DOS text of code page 437 with CR-LF line ends
 * (u umlaut 0x81, sharp s 0xe1) and a Ctrl-Z at the end, as DOS editors
 * wrote it */
static const char dosFile[] = "Hello\r\nGr\x81\xe1" "e!\r\n\x1a";
/* its text in GEOS: the characters of GEOS (0x9f, 0xa7), CR line ends,
 * no Ctrl-Z */
static const char geosText[] = "Hello\rGr\x9f\xa7" "e!\r";
/* the line typed (a umlaut, GEOS 0x8a) and the file saved: code page
 * 437 (0x84), CR-LF */
static const char savedFile[] =
    "Hello\r\nGr\x81\xe1" "e!\r\nBye\x84\r\n";

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = tedit\r\n"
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
    TETState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    unsigned char saved[256];
    long n;
    int i;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
#ifdef __linux__
    /* a screen of 640x480 whatever the X server's size (as the DOS
     * reference shots): a window, not the whole screen */
    setenv("GEOS_DISPLAY", "window", 1);
#endif
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "TETOP");
    } else
	strcpy(top, "TETOP");
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
    }
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    /* compress (help files); the spooler, loaded by the UI as an
     * application from SP_SYSTEM */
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
    Put("DOCUMENT/readme.txt", dosFile, sizeof(dosFile) - 1);
    Put("geos.ini", ini, sizeof(ini) - 1);
#define TE_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    TE_EMBEDDED(TE_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("tedit   "));
    app = Find("tedit   ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("tetest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->TETS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->TETS_vals[i])

    /* 1. up: the primary */
    POLL(1, V(0));
    printf("up: primary %u, documents %u\n", V(0), V(1));
    CHECK(V(0));
    Shot(1);

    /* 2.-3. File > Open of the DOS file: its text in GEOS, clean */
    step(2);
    POLL(3, V(0) && V(1) == sizeof(geosText) - 1);
    printf("opened: document %u, text size %u, dirty %u\n", V(0), V(1),
	   V(2));
    CHECK(V(0) && V(1) == sizeof(geosText) - 1 &&
	  !strcmp(st->TETS_text, geosText) && !V(2));
    Shot(3);

    /* 4. a line typed: the document dirty */
    step(4);
    printf("typed: text size %u, dirty %u\n", V(0), V(1));
    CHECK(V(0) == sizeof(geosText) - 1 + 5 && V(1));
    Shot(4);

    /* 5. saved: clean, the file DOS text again */
    step(5);
    n = Get("DOCUMENT/readme.txt", saved, sizeof(saved));
    printf("saved: %u, dirty %u, file %ld bytes (%s)\n", V(0), V(1), n,
	   n == (long) sizeof(savedFile) - 1 &&
	   !memcmp(saved, savedFile, (size_t) n) ? "as expected" : "differs");
    CHECK(V(0) && !V(1));
    CHECK(n == (long) sizeof(savedFile) - 1 &&
	  !memcmp(saved, savedFile, sizeof(savedFile) - 1));

    /* 6. closed */
    step(6);
    printf("closed: %u, gone %u\n", V(0), V(1));
    CHECK(V(0) == 0 && V(1));

    /* 20. quit: the editor goes */
    step(20);
    WAIT_FOR(!Find("tedit   "));
    printf("quit: editor gone %u\n", !Find("tedit   "));
    CHECK(!Find("tedit   "));

    printf("geode checks: %u, failed %u (first at tetest.goc line %u)\n",
	   st->TETS_checks, st->TETS_fails, st->TETS_failLine);
    for (i = 0; i < st->TETS_fails && i < 32; i++)
	printf("  failed: tetest.goc line %u\n", st->TETS_failLines[i]);
    CHECK(!st->TETS_fails);

    /* the driver goes; the editor was the last application: the UI
     * shuts down by itself */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("tetest  "));
    CHECK(!Find("tetest  "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
