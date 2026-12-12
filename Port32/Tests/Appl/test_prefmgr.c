/*
 * test_prefmgr.c -- the Preferences manager (Appl/Preferences/PrefMgr,
 * prefmgr.app) with the modules Keyboard, Geos, Sound, Date & Time and
 * Task Switcher (Library/Pref/Prefkbd, Prefos, Prefsnd, Preftd, Prefts)
 * in SYSTEM/PREF of the test's tree, started as the UI starts an
 * application (as test_tedit.c the Text File Editor): booted with the
 * Motif specific UI on the host video driver, "[ui] execOnStartup =
 * prefmgr", a geos.ini of its own ("[prefmgr] features" all of them, as
 * the reference's).  The test driver pmtest (Geode/pmtest.goc) sends
 * the manager's objects what the user would and reads their state back
 * (Port32/ABI.md 13ck): up, a trigger for each module among the
 * built-in ones; each module loaded from SYSTEM/PREF, its dialog up,
 * closed and the module freed; the keyboard's delay changed and
 * applied, the question whether to restart (every keyboard setting
 * needs one) answered No, [keyboard] keyboardTypematic checked in the
 * kernel's .ini (the keyboard's own apply writes it all the same, as
 * the asm) and, after the quit, in the file; a change reset; the Text
 * dialog up and closed; quit.  No sound (GEOS_AUDIO=null), no printer, modem or
 * serial port is touched.
 *
 * PREFMGR_SHOT=<file with %d>: the screen (640x480) as a PPM at the
 * steps of PREFMGR_SHOT_AT (several separated by commas, "all").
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

#define PM_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(spell) X(config) X(prefmgr) \
    X(pmtest) X(compress)
#define PM_MODULES(X) \
    X(prefkbd) X(prefos) X(prefsnd) X(preftd) X(prefts)
#define PM_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
PM_EMBEDDED(PM_DECL)
PM_MODULES(PM_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as pmtest.goc */
typedef struct {
    GeodeHandle	PMTS_process;
    word	PMTS_attached;
    word	PMTS_checks, PMTS_fails, PMTS_failLine;
    word	PMTS_failLines[32];
    word	PMTS_vals[16];
    char	PMTS_text[64];
} PMTState;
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
    const char *f = getenv("PREFMGR_SHOT"), *at = getenv("PREFMGR_SHOT_AT");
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

/* (Internal/kbdDr.h) */
#define KBD_DELAY_SHORT		0
#define KBD_DELAY_LONG		0x40
#define KBD_DELAY_MASK		0x60

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = prefmgr\r\n"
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
	/* all the features, as the reference's geos.ini */
	"[prefmgr]\r\nfeatures = 65280\r\n"
	/* (never the host's printers) */
	"[spool]\r\nhostPrinters = false\r\n";
    GeodeLoadError e;
    char *slash;
    GeodeHandle ui, app, drv;
    PMTState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    static unsigned char file[8192];
    long n;
    int i;
    const char *p;
    word orig;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    /* (no sound: the Sound module's test sound, the UI's) */
    setenv("GEOS_AUDIO", "null", 1);
#ifdef __linux__
    setenv("GEOS_DISPLAY", "window", 1);
#endif
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "PMTOP");
    } else
	strcpy(top, "PMTOP");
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
    /* the modules: files of SYSTEM/PREF, found by the manager's scan */
    Put("SYSTEM/PREF", NULL, 0);
    ClearDir("SYSTEM/PREF");
#define PM_PUT(n) Put("SYSTEM/PREF/" #n ".geo", n##_geode, n##_geode_size);
    PM_MODULES(PM_PUT)
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/SPOOL", NULL, 0);
    Put("PRIVDATA/STATE", NULL, 0);
    ClearDir("PRIVDATA/STATE");
    /* (the TOC file and the token database of an earlier run gone) */
    ClearDir("PRIVDATA");
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("geos.ini", ini, sizeof(ini) - 1);
#define PM_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    PM_EMBEDDED(PM_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("prefmgr "));
    app = Find("prefmgr ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("pmtest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->PMTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->PMTS_vals[i])

    /* 1. up: the primary; 3 built-in triggers and the 5 modules' */
    POLL(1, V(0) && V(1) >= 8);
    printf("up: primary %u, triggers %u, usable %u\n", V(0), V(1),
	   V(2));
    CHECK(V(0) && V(1) == 8 && V(2) == 8);
    Shot(1);

    /* 2. each module loaded, its dialog up, closed, freed */
    step(2);
    printf("modules (1 loaded, 2 up, 4 freed, 8 UI gone): %u %u %u %u %u\n", V(0),
	   V(1), V(2), V(3), V(4));
    for (i = 0; i < 5; i++)
	CHECK(V(i) == 15);

    /* 3. the keyboard module again */
    step(3);
    orig = V(2);
    printf("keyboard: loaded %u, up %u, delay 0x%x\n", V(0), V(1), orig);
    CHECK(V(0) && V(1));
    Shot(3);

    /* 4. a long delay, applied; 7. the restart question answered No;
     * 8. the delay written all the same (the keyboard's own apply) */
    step(4);
    POLL(7, V(0));
    printf("restart question answered: %u\n", V(0));
    CHECK(V(0));
    step(8);
    printf("applied: selection 0x%x, keyboardTypematic 0x%x\n", V(0),
	   V(1));
    CHECK(V(0) == KBD_DELAY_LONG && V(1) != 0xffff &&
	  (V(1) & KBD_DELAY_MASK) == KBD_DELAY_LONG);

    /* 5. a short delay, reset: the original back; closed, freed */
    step(5);
    printf("reset: selection 0x%x, keyboardTypematic 0x%x, freed %u\n",
	   V(0), V(1), V(2));
    CHECK(V(0) == orig &&
	  (V(1) & KBD_DELAY_MASK) == KBD_DELAY_LONG && V(2));

    /* 6. the Text dialog */
    step(6);
    printf("text dialog: up %u, closed %u\n", V(0), V(1));
    CHECK(V(0) && V(1));

    /* 20. quit: the manager goes (the .ini committed) */
    step(20);
    WAIT_FOR(!Find("prefmgr "));
    printf("quit: manager gone %u\n", !Find("prefmgr "));
    CHECK(!Find("prefmgr "));

    printf("geode checks: %u, failed %u (first at pmtest.goc line %u)\n",
	   st->PMTS_checks, st->PMTS_fails, st->PMTS_failLine);
    for (i = 0; i < st->PMTS_fails && i < 32; i++)
	printf("  failed: pmtest.goc line %u\n", st->PMTS_failLines[i]);
    CHECK(!st->PMTS_fails);

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("pmtest  "));
    CHECK(!Find("pmtest  "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("ui      "));

    /* the .ini file on the host: the delay written */
    n = Get("geos.ini", file, sizeof(file) - 1);
    file[n > 0 ? n : 0] = 0;
    p = n > 0 ? strstr((char *) file, "keyboardTypematic") : NULL;
    printf("geos.ini: %s\n", p ? "keyboardTypematic written" :
	   "no keyboardTypematic");
    if (p) {
	p = strchr(p, '=');
	CHECK(p && ((unsigned) strtoul(p + 1, NULL, 0) & KBD_DELAY_MASK) ==
	      KBD_DELAY_LONG);
    } else
	CHECK(p);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
