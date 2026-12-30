/*
 * test_calc.c -- the Calculator (Appl/Calc, calc.app), started as the UI
 * starts an application (as test_bigcalc.c BigCalc): booted with the
 * Motif specific UI on the host video driver, "[ui] execOnStartup =
 * calc".  The test driver calctest (Geode/calctest.goc), a process of its
 * own, clicks the keys and applies the options as the user would and
 * reads the display back (Port32/ABI.md 13ij): up on an empty display;
 * 12+30= is 42; 1/3 is 0.33, with eight decimal places 0.33333333;
 * 2*(3+4)= is 14; stored, cleared and recalled; 7 +/- is -7; RPN (6
 * Enter 7 x is 42, 9 Enter 3 / is 3); infix again; quit.
 *
 * CALC_SHOT=<file with %d>: the screen (640x480) as a PPM at the
 * steps of CALC_SHOT_AT (several separated by commas, "all": every
 * step that has a shot).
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

#define CC_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(calc) \
    X(calctest) X(compress)
#define CC_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
CC_EMBEDDED(CC_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as calctest.goc */
typedef struct {
    GeodeHandle	CCTS_process;
    word	CCTS_attached;
    word	CCTS_checks, CCTS_fails, CCTS_failLine;
    word	CCTS_vals[16];
    char	CCTS_display[64];
    char	CCTS_text[128];
} CCTState;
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
    const char *f = getenv("CALC_SHOT"), *at = getenv("CALC_SHOT_AT");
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
	"execOnStartup = calc\r\n"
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
    CCTState *st;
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
	strcpy(slash + 1, "CCTOP");
    } else
	strcpy(top, "CCTOP");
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
    Put("geos.ini", ini, sizeof(ini) - 1);
#define CC_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    CC_EMBEDDED(CC_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("calc    "));
    app = Find("calc    ");
    CHECK(app != 0);
    if (!app) {
	/* why not: the load error of the same load again */
	(void) GeodeLoad("calc", GA_PROCESS | GA_APPLICATION, 0, 0, 0,
			 &e);
	printf("calc: GeodeLoad error %d\n", (int) e);
	return 1;
    }
    drv = GeodeLoad("calctest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->CCTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->CCTS_vals[i])
#define D	(st->CCTS_display)

    /* 1. up: the primary and the display, the infix keys there */
    POLL(1, V(0) && V(1));
    printf("up: primary %u, display %u \"%s\", infix %u, RPN %u\n", V(0),
	   V(1), D, V(2), V(3));
    CHECK(V(0) && V(1) && V(2) && !V(3) && !D[0]);
    Shot(1);

    /* 2. 12 + 30 = */
    step(2);
    printf("12+30=: \"%s\"\n", D);
    CHECK(!strcmp(D, "42"));
    Shot(2);

    /* 3. 1 / 3 = */
    step(3);
    printf("1/3=: \"%s\", eight places \"%s\"\n", st->CCTS_text, D);
    CHECK(!strcmp(st->CCTS_text, "0.33") && !strcmp(D, "0.33333333"));

    /* 4. 2 * ( 3 + 4 ) = */
    step(4);
    printf("2*(3+4)=: \"%s\"\n", D);
    CHECK(!strcmp(D, "14"));

    /* 5. STO, CE, RCL */
    step(5);
    printf("STO CE RCL: cleared %u, recalled \"%s\"\n", V(0), D);
    CHECK(V(0) && !strcmp(D, "5"));

    /* 6. 7 +/- */
    step(6);
    printf("7 +/-: \"%s\"\n", D);
    CHECK(!strcmp(D, "-7"));

    /* 7. RPN */
    step(7);
    printf("RPN: up %u, infix %u, Enter %u, display \"%s\"\n", V(0), V(1),
	   V(2), D);
    CHECK(V(0) && !V(1) && V(2) && !D[0]);
    Shot(7);

    /* 8. 6 Enter 7 x */
    step(8);
    printf("6 Enter 7 x: \"%s\"\n", D);
    CHECK(!strcmp(D, "42"));

    /* 9. 9 Enter 3 / */
    step(9);
    printf("9 Enter 3 /: \"%s\"\n", D);
    CHECK(!strcmp(D, "3"));

    /* 10. infix again */
    step(10);
    printf("infix again: infix %u, RPN %u\n", V(0), V(1));
    CHECK(V(0) && !V(1));

    /* 20. quit: the Calculator goes */
    step(20);
    WAIT_FOR(!Find("calc    "));
    printf("quit: calculator gone %u\n", !Find("calc    "));
    CHECK(!Find("calc    "));

    printf("geode checks: %u, failed %u (first at calctest.goc line %u)\n",
	   st->CCTS_checks, st->CCTS_fails, st->CCTS_failLine);
    CHECK(!st->CCTS_fails);

    /* the driver goes; the Calculator was the last application: the UI
     * shuts down by itself */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("calctest"));
    CHECK(!Find("calctest"));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
