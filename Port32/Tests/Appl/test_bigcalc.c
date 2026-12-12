/*
 * test_bigcalc.c -- the Calculator (Appl/BigCalc, bigcalc.app), started
 * as the UI starts an application (as test_tedit.c the Text File
 * Editor): booted with the Motif specific UI on the host video driver,
 * "[ui] execOnStartup = bigcalc", the paper tape on ("[bigcalc]
 * papertape").  The test driver bctest (Geode/bctest.goc), a process of
 * its own, types into the display, clicks the keys and applies the
 * options as the user would and reads the display back (Port32/ABI.md
 * 13cf): up on 0; 12+30= is 42.00; 1/3 is 0.33, to all decimal places
 * 0.3333333333333 (13 places); 50% is 0.5, stored, cleared and
 * recalled; the paper tape has the sum; the paper tape off; RPN (6
 * Enter 7 x is 42); infix again (2+3== is 8); the Sales Tax worksheet
 * (200 at 8.25% is 16.50, parsed and evaluated by the parse library)
 * and closed; quit.
 *
 * BIGCALC_SHOT=<file with %d>: the screen (640x480) as a PPM at the
 * steps of BIGCALC_SHOT_AT (several separated by commas, "all": every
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

#define BC_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(parse) X(cell) X(ansic) X(bigcalc) \
    X(bctest) X(compress)
#define BC_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
BC_EMBEDDED(BC_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;
extern const unsigned char led_fnt[];
extern const unsigned long led_fnt_size;
extern const unsigned char bison_fnt[];
extern const unsigned long bison_fnt_size;

/* as bctest.goc */
typedef struct {
    GeodeHandle	BCTS_process;
    word	BCTS_attached;
    word	BCTS_checks, BCTS_fails, BCTS_failLine;
    word	BCTS_failLines[32];
    word	BCTS_vals[16];
    char	BCTS_display[64];
    char	BCTS_text[128];
} BCTState;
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
    const char *f = getenv("BIGCALC_SHOT"), *at = getenv("BIGCALC_SHOT_AT");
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
	"execOnStartup = bigcalc\r\n"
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
	/* the paper tape there */
	"[bigcalc]\r\npapertape = true\r\n"
	/* (never the host's printers) */
	"[spool]\r\nhostPrinters = false\r\n";
    GeodeLoadError e;
    char *slash;
    GeodeHandle ui, app, drv;
    BCTState *st;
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
	strcpy(slash + 1, "BCTOP");
    } else
	strcpy(top, "BCTOP");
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
    /* the displays' LED font */
    Put("USERDATA/FONT/LED.fnt", led_fnt, led_fnt_size);
    /* the paper tape's Bison */
    Put("USERDATA/FONT/Bison.fnt", bison_fnt, bison_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("geos.ini", ini, sizeof(ini) - 1);
#define BC_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    BC_EMBEDDED(BC_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("bigcalc "));
    app = Find("bigcalc ");
    CHECK(app != 0);
    if (!app) {
	/* why not: the load error of the same load again */
	(void) GeodeLoad("bigcalc", GA_PROCESS | GA_APPLICATION, 0, 0, 0,
			 &e);
	printf("bigcalc: GeodeLoad error %d\n", (int) e);
	return 1;
    }
    drv = GeodeLoad("bctest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->BCTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->BCTS_vals[i])
#define D	(st->BCTS_display)

    /* 1. up: the primary and the display, 0; the paper tape there */
    POLL(1, V(0) && V(1));
    printf("up: primary %u, display %u \"%s\", paper tape %u\n", V(0),
	   V(1), D, V(2));
    CHECK(V(0) && V(1) && !strcmp(D, "0") && V(2));
    Shot(1);

    /* 2. 12 + 30 = */
    step(2);
    printf("12+30=: \"%s\"\n", D);
    CHECK(!strcmp(D, "42.00"));
    Shot(2);

    /* 3. 1 / 3 = */
    step(3);
    printf("1/3=: \"%s\", all decimal places \"%s\"\n", st->BCTS_text, D);
    CHECK(!strcmp(st->BCTS_text, "0.33"));
    CHECK(!strcmp(D, "0.3333333333333"));	/* (13: DECIMAL_PRECISION - 2) */

    /* 4. 50 % */
    step(4);
    printf("50%%: \"%s\"\n", D);
    CHECK(!strcmp(D, "0.5"));

    /* 5. STO, C, RCL */
    step(5);
    printf("STO C RCL: memory \"%s\", display \"%s\" (cleared to 0 %u)\n",
	   st->BCTS_text, D, V(0));
    CHECK(!strcmp(st->BCTS_text, "0.5") && !strcmp(D, "0.5") && V(0));

    /* 6. the paper tape */
    step(6);
    printf("paper tape: %u characters, the sum %u, its 12 %u\n", V(0),
	   V(1), V(2));
    CHECK(V(0) && V(1) && V(2));
    Shot(6);

    /* 7. the paper tape off */
    step(7);
    printf("paper tape off: usable %u\n", V(0));
    CHECK(!V(0));

    /* 8. RPN */
    step(8);
    printf("RPN: Enter %u, = %u, Swap %u, display \"%s\"\n", V(0), V(1),
	   V(2), D);
    CHECK(V(0) && !V(1) && V(2) && !strcmp(D, "0"));
    Shot(8);

    /* 9. 6 Enter 7 x */
    step(9);
    printf("6 Enter 7 x: \"%s\"\n", D);
    CHECK(!strcmp(D, "42"));

    /* 10. infix again, 2 + 3 = = */
    step(10);
    printf("infix: = %u, Enter %u; 2+3==: \"%s\"\n", V(0), V(1), D);
    CHECK(V(0) && !V(1) && !strcmp(D, "8"));

    /* 11. a worksheet: Sales Tax */
    step(11);
    printf("worksheet: open %u, up %u, children %u\n", V(0), V(1), V(2));
    CHECK(V(0) == 1 && V(1) && V(2) == 5);
    Shot(11);

    /* 12. 200 at 8.25%: calculated, into the calculator, closed */
    step(12);
    printf("sales tax: \"%s\", display \"%s\", usable after Close %u\n",
	   st->BCTS_text, D, V(0));
    CHECK(!strcmp(st->BCTS_text, "16.50") && !strcmp(D, "16.5") && !V(0));

    /* 20. quit: the Calculator goes */
    step(20);
    WAIT_FOR(!Find("bigcalc "));
    printf("quit: calculator gone %u\n", !Find("bigcalc "));
    CHECK(!Find("bigcalc "));

    printf("geode checks: %u, failed %u (first at bctest.goc line %u)\n",
	   st->BCTS_checks, st->BCTS_fails, st->BCTS_failLine);
    for (i = 0; i < st->BCTS_fails && i < 32; i++)
	printf("  failed: bctest.goc line %u\n", st->BCTS_failLines[i]);
    CHECK(!st->BCTS_fails);

    /* the driver goes; the Calculator was the last application: the UI
     * shuts down by itself */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("bctest  "));
    CHECK(!Find("bctest  "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
