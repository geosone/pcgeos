/*
 * test_perf.c -- the Performance Meter (Appl/Perf, perf.app), started
 * as the UI starts an application (as test_charm.c the Character Map):
 * booted with the Motif specific UI on the host video driver, "[ui]
 * execOnStartup = perf".  The test driver pftest (Geode/pftest.goc), a
 * process of its own, sends the meter's objects what the user would and
 * reads the values the meters keep (Port32/ABI.md 13ch): up with eleven
 * meters; the meters updated by the timer (CPU usage, interrupts,
 * context switches); three meters chosen, the view sized to them;
 * captions and values off; the meters off; quit.
 *
 * PERF_SHOT=<file with %d>: the screen (640x480) as a PPM at the steps
 * of PERF_SHOT_AT (several separated by commas, "all": every step that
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

#define PF_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(perf) X(pftest) X(compress) \
    X(truetype)
#define PF_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
PF_EMBEDDED(PF_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;
/* URW Roman, the captions' and values' font: the Nimbus TrueType font,
 * as the product has it */
#define PF_FONTS(X) X(nromre)
#define PF_FONT_DECL(n) extern const unsigned char n##_ttf[]; \
    extern const unsigned long n##_ttf_size;
PF_FONTS(PF_FONT_DECL)

#define NUM_STAT_TYPES	14
#define ST_CPU_USAGE		0
#define ST_LOAD_AVERAGE		1
#define ST_INTERRUPTS		2
#define ST_CONTEXT_SWITCHES	3
#define ST_HANDLES_FREE		13

/* as pftest.goc */
typedef struct {
    GeodeHandle	PFTS_process;
    word	PFTS_attached;
    word	PFTS_checks, PFTS_fails, PFTS_failLine;
    word	PFTS_failLines[32];
    word	PFTS_vals[16];
    word	PFTS_numeric[NUM_STAT_TYPES];
    word	PFTS_graph[NUM_STAT_TYPES];
    word	PFTS_modes[NUM_STAT_TYPES];
} PFTState;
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
    const char *f = getenv("PERF_SHOT"), *at = getenv("PERF_SHOT_AT");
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
	"execOnStartup = perf\r\n"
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
	/* the Nimbus TrueType font as URW Roman (as the product's geos.ini) */
	"[FontMapping]\r\nNimbusRoman = 20480\r\n"
	/* (never the host's printers) */
	"[spool]\r\nhostPrinters = false\r\n";
    GeodeLoadError e;
    char *slash;
    GeodeHandle ui, app, drv;
    PFTState *st;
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
	strcpy(slash + 1, "PFTOP");
    } else
	strcpy(top, "PFTOP");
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
    /* the captions' font and its driver */
    Put("USERDATA/FONT/TTF", NULL, 0);
#define PF_FONT_PUT(n) \
    Put("USERDATA/FONT/TTF/" #n ".ttf", n##_ttf, n##_ttf_size);
    PF_FONTS(PF_FONT_PUT)
    Put("SYSTEM/FONT", NULL, 0);
    Put("SYSTEM/FONT/truetype.geo", truetype_geode, truetype_geode_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("geos.ini", ini, sizeof(ini) - 1);
#define PF_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    PF_EMBEDDED(PF_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("perf    "));
    app = Find("perf    ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("pftest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->PFTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->PFTS_vals[i])
#define N(t)	(st->PFTS_numeric[t])
#define G(t)	(st->PFTS_graph[t])

    /* 1. up: the primary, the view, eleven meters (the defaults: all
     * but PPP and the free handles) on a timer; the view as wide as
     * them (11 * 52 - 3), captions and values (25 + 10 + 12 - 1) */
    POLL(1, V(4) && V(5));
    printf("up: primary %u, view %u, meters %u, timer %u, document "
	   "%u x %u\n", V(4), V(5), V(0), V(1), V(2), V(3));
    CHECK(V(4) && V(5) && V(0) == 11 && V(1));
    CHECK(V(2) == 11 * 52 - 3 && V(3) == 46);

    /* 2. the meters updated: CPU usage 0 .. 100.0 %, the timer's 60
     * interrupts a second (* 10), context switches, their graphs
     * within the 25 pixels */
    POLL(2, N(ST_CPU_USAGE) != 0xffff && N(ST_INTERRUPTS) != 0xffff &&
	 N(ST_INTERRUPTS) != 0);
    TimerSleep(150);
    step(2);
    printf("updated: CPU %u.%u%% (graph %u), load %u, interrupts %u/s "
	   "(graph %u), context switches %u/s\n",
	   N(ST_CPU_USAGE) / 10, N(ST_CPU_USAGE) % 10, G(ST_CPU_USAGE),
	   N(ST_LOAD_AVERAGE), N(ST_INTERRUPTS) / 10, G(ST_INTERRUPTS),
	   N(ST_CONTEXT_SWITCHES) / 10);
    CHECK(N(ST_CPU_USAGE) <= 1000 && G(ST_CPU_USAGE) < 25);
    CHECK(N(ST_INTERRUPTS) >= 300 && N(ST_INTERRUPTS) <= 900 &&
	  G(ST_INTERRUPTS) == (N(ST_INTERRUPTS) / 10 + 16) / 32);
    CHECK(N(ST_CONTEXT_SWITCHES) > 0 && N(ST_CONTEXT_SWITCHES) % 10 == 0);
    Shot(2);

    /* 3. three meters chosen: the view sized to them (3 * 52 - 3); the
     * free handles counted */
    step(3);
    TimerSleep(90);
    step(2);
    printf("three meters: modes %u%u%u..%u, meters %u, free handles %u\n",
	   st->PFTS_modes[ST_CPU_USAGE], st->PFTS_modes[ST_LOAD_AVERAGE],
	   st->PFTS_modes[ST_INTERRUPTS], st->PFTS_modes[ST_HANDLES_FREE],
	   V(0), N(ST_HANDLES_FREE) / 10);
    CHECK(V(0) == 3 && st->PFTS_modes[ST_CPU_USAGE] &&
	  !st->PFTS_modes[ST_LOAD_AVERAGE] && st->PFTS_modes[ST_INTERRUPTS] &&
	  st->PFTS_modes[ST_HANDLES_FREE]);
    CHECK(N(ST_HANDLES_FREE) != 0xffff && N(ST_HANDLES_FREE) > 0);
    step(3);
    printf("three meters: document %u x %u\n", V(2), V(3));
    CHECK(V(2) == 3 * 52 - 3 && V(3) == 46);
    Shot(3);

    /* 4. no captions, no values: only the graphs (25 - 1) */
    step(4);
    printf("graphs only: document %u x %u\n", V(2), V(3));
    CHECK(V(2) == 3 * 52 - 3 && V(3) == 24);
    Shot(4);

    /* 5. the meters off: no timer */
    step(5);
    printf("off: timer %u\n", V(1));
    CHECK(!V(1));

    /* 20. quit: the meter goes */
    step(20);
    WAIT_FOR(!Find("perf    "));
    printf("quit: meter gone %u\n", !Find("perf    "));
    CHECK(!Find("perf    "));

    printf("geode checks: %u, failed %u (first at pftest.goc line %u)\n",
	   st->PFTS_checks, st->PFTS_fails, st->PFTS_failLine);
    for (i = 0; i < st->PFTS_fails && i < 32; i++)
	printf("  failed: pftest.goc line %u\n", st->PFTS_failLines[i]);
    CHECK(!st->PFTS_fails);

    /* the driver goes; the meter was the last application: the UI
     * shuts down by itself */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("pftest  "));
    CHECK(!Find("pftest  "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
