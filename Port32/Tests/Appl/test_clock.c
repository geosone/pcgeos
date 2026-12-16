/*
 * test_clock.c -- the Clock (Appl/Clock, clock.app), started as the UI
 * starts an application (as test_tedit.c the Text File Editor): booted
 * with the Motif specific UI on the host video driver, "[ui]
 * execOnStartup = clock".  The test driver clktest
 * (Geode/clktest.goc), a process of its own, sends the Clock's objects
 * what the user would and reads their state back (Port32/ABI.md 13ce):
 * up, the digital clock in a window of its own beside the options; the
 * faces switched (Herman, analog, skeleton: each in its window, the one
 * before gone; analog and skeleton shaped by a region); digital with
 * seconds (the format with seconds); the options banished: the Clock
 * not focusable any more, with no launcher the UI shuts down and the
 * Clock with it.
 *
 * CLOCK_SHOT=<file with %d>: the screen (640x480) as a PPM at the steps
 * of CLOCK_SHOT_AT (several separated by commas, "all": every step that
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

#define CK_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(clock) X(clktest) X(compress) \
    X(truetype)
#define CK_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
CK_EMBEDDED(CK_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;
/* URW Sans of the digital faces: the Nimbus TrueType fonts */
#define CK_FONTS(X) X(nsansre) X(nsansbo)
#define CK_FONT_DECL(n) extern const unsigned char n##_ttf[]; \
    extern const unsigned long n##_ttf_size;
CK_FONTS(CK_FONT_DECL)

/* as clktest.goc */
typedef struct {
    GeodeHandle	CKTS_process;
    word	CKTS_attached;
    word	CKTS_checks, CKTS_fails, CKTS_failLine;
    word	CKTS_failLines[32];
    word	CKTS_vals[16];
} CKTState;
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
    const char *f = getenv("CLOCK_SHOT"), *at = getenv("CLOCK_SHOT_AT");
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
	"execOnStartup = clock\r\n"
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
	/* the Nimbus TrueType fonts as the URW faces (as the product's
	 * geos.ini) */
	"[FontMapping]\r\nNimbusSans = 20992\r\n"
	"[spool]\r\nhostPrinters = false\r\n";
    GeodeLoadError e;
    char *slash;
    GeodeHandle ui, app, drv;
    CKTState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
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
	strcpy(slash + 1, "CKTOP");
    } else
	strcpy(top, "CKTOP");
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
    /* the digital faces' font (URW Sans) and its driver */
    Put("USERDATA/FONT/TTF", NULL, 0);
#define CK_FONT_PUT(n) \
    Put("USERDATA/FONT/TTF/" #n ".ttf", n##_ttf, n##_ttf_size);
    CK_FONTS(CK_FONT_PUT)
    Put("SYSTEM/FONT", NULL, 0);
    Put("SYSTEM/FONT/truetype.geo", truetype_geode, truetype_geode_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("geos.ini", ini, sizeof(ini) - 1);
#define CK_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    CK_EMBEDDED(CK_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("clock   "));
    app = Find("clock   ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("clktest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->CKTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->CKTS_vals[i])

    /* 1. up: the options and the digital clock, a minute interval */
    POLL(1, V(0) && V(1) && V(2) && V(3) && V(4) > 0 && V(5) > 0 && V(6) == 3600);
    printf("up: primary %u, digital current %u, on screen %u, window %u,"
	   " %ux%u, interval %u\n", V(0), V(1), V(2), V(3), V(4), V(5),
	   V(6));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4) > 0 && V(5) > 0 &&
	  V(6) == 3600);
    Shot(1);

    /* 2. Herman: 72x68, the digital clock gone */
    step(2);
    printf("herman: current %u, on screen %u, window %u, %ux%u,"
	   " digital on screen %u, color parts named %u\n", V(0), V(1),
	   V(2), V(3), V(4), V(7), V(8));
    CHECK(V(0) && V(1) && V(2) && V(3) == 72 && V(4) == 68 && !V(7) &&
	  V(8));
    Shot(2);

    /* 3. analog: 36 across, a region */
    step(3);
    printf("analog: current %u, on screen %u, window %u, %ux%u,"
	   " region %u, herman on screen %u\n", V(0), V(1), V(2), V(3),
	   V(4), V(6), V(7));
    CHECK(V(0) && V(1) && V(2) && V(3) == 36 && V(4) > 0 && V(6) &&
	  !V(7));
    Shot(3);

    /* 4. skeleton: a region of its text */
    step(4);
    printf("skeleton: current %u, on screen %u, window %u, %ux%u,"
	   " region %u, analog on screen %u\n", V(0), V(1), V(2), V(3),
	   V(4), V(6), V(7));
    CHECK(V(0) && V(1) && V(2) && V(3) > 0 && V(4) > 0 && V(6) && !V(7));
    Shot(4);

    /* 5. digital with seconds: a second's interval, the format with
     * seconds the one before the chosen */
    step(5);
    printf("seconds: current %u, on screen %u, interval %u, format %u,"
	   " displayed %u\n", V(0), V(1), V(5), V(7), V(8));
    CHECK(V(0) && V(1) && V(5) == 60 && V(8) == V(7) - 1);
    Shot(5);

    /* 6. the options banished: the Clock is not focusable any more;
     * with no launcher the field has no focus and the UI shuts down,
     * the Clock with it (as GEOS without a launcher) */
    step(6);
    WAIT_FOR(!Find("clock   "));
    printf("banished: clock gone with the field %u\n", !Find("clock   "));
    CHECK(!Find("clock   "));

    printf("geode checks: %u, failed %u (first at clktest.goc line %u)\n",
	   st->CKTS_checks, st->CKTS_fails, st->CKTS_failLine);
    for (i = 0; i < st->CKTS_fails && i < 32; i++)
	printf("  failed: clktest.goc line %u\n", st->CKTS_failLines[i]);
    CHECK(!st->CKTS_fails);

    /* the driver goes; the UI is going already */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("clktest "));
    CHECK(!Find("clktest "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
