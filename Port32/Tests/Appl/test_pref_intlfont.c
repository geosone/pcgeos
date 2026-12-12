/*
 * test_pref_intlfont.c -- the preference modules International and
 * Fonts (Library/Pref/Prefintl, Preffont; Port32/ABI.md 13cm).  Booted
 * with the Motif specific UI on the host video driver, "[ui]
 * execOnStartup = pmctest" (Geode/pmctest.goc), which loads the module
 * from SYSTEM/PREF as PrefMgr does and works its dialog: formats
 * edited and applied (the localization and the ini file), a format
 * edit cancelled; a font put on the font menu, applied, deleted and
 * reset.  The ini file is the test tree's own (PMCTOP).
 *
 *	test_pref_intlfont intl|font
 *
 * PMC_SHOT=<file with %d>: the screen (640x480) as a PPM after the
 * first step (the dialog up), %d the step.
 */
#define _GNU_SOURCE		/* (setenv) */
#include "kernelC.h"
#include <initfile.h>
#include "ghal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PM_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(config) X(pmctest) X(ansic) X(math)
#define PM_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
PM_EMBEDDED(PM_DECL)
PM_DECL(prefintl)
PM_DECL(preffont)
PM_DECL(truetype)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;
extern const unsigned char cooper_ttf[];
extern const unsigned long cooper_ttf_size;

/* as pmctest.goc */
typedef struct {
    GeodeHandle	PMTS_process;
    word	PMTS_attached;
    word	PMTS_checks, PMTS_fails, PMTS_failLine;
    word	PMTS_failLines[32];
    word	PMTS_vals[16];
    char	PMTS_text[3][64];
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

static GeodeHandle Find(const char *name)
{
    return GeodeFind(name, GEODE_NAME_SIZE, 0, 0);
}

static void Shot(int step)
{
    const char *f = getenv("PMC_SHOT");
    char name[400];
    FILE *o;
    int x, y, w = 640, h = 480;

    if (!f)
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
	"execOnStartup = pmctest\r\n"
	"[screen 0]\r\ndriver = hostvid\r\n"
	"device = Host Display: 640x480\r\n"
	"[input]\r\nkeyboardOnly = false\r\n"
	"[uiFeatures]\r\nexpressOptions = 4041\r\n"
	"launchModel = 2\r\nlaunchLevel = 3\r\nwindowOptions = 2048\r\n"
	"helpOptions = 0\r\n"
	"[motif options]\r\ntaskBarEnabled = false\r\n"
	"[spool]\r\nhostPrinters = false\r\n";
    GeodeLoadError e;
    char *slash, path[300];
    GeodeHandle app;
    PMTState *st;
    void (*step)(word);
    int i, s, first, last;
    const char *m = argc > 1 ? argv[1] : "intl";

    setvbuf(stdout, NULL, _IONBF, 0);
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
	strcpy(slash + 1, "PMCTOP");
    } else
	strcpy(top, "PMCTOP");
    ghal_fs_mkdir(top);
    snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
    remove(path);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/PREF", NULL, 0);
    Put("SYSTEM/PREF/prefintl.geo", prefintl_geode, prefintl_geode_size);
    Put("SYSTEM/PREF/preffont.geo", preffont_geode, preffont_geode_size);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/FONT", NULL, 0);
    Put("SYSTEM/FONT/truetype.geo", truetype_geode, truetype_geode_size);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/STATE", NULL, 0);
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    /* an outline font for the list of the font module */
    Put("USERDATA/FONT/TTF", NULL, 0);
    Put("USERDATA/FONT/TTF/cooper.ttf", cooper_ttf, cooper_ttf_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    /* a fresh ini file each run: the localization's defaults */
    Put("geos.ini", ini, strlen(ini));
#define PM_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    PM_EMBEDDED(PM_REG)
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    WAIT_FOR(Find("pmctest "));
    app = Find("pmctest ");
    CHECK(app != 0);
    if (!app) {
	GeodeLoad("pmctest", GA_PROCESS, 0, 0, 0, &e);
	printf("pmctest not up: GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(app, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(app, 1);
    WAIT_FOR(st->PMTS_attached);

    if (!strcmp(m, "font")) {
	first = 101;
	last = 104;
    } else {
	first = 1;
	last = 6;
    }
    for (s = first; s <= last; s++) {
	word before = st->PMTS_fails;

	step((word) s);
	printf("step %d: vals", s);
	for (i = 0; i < 6; i++)
	    printf(" %u", st->PMTS_vals[i]);
	printf(" texts \"%s\" \"%s\" \"%s\"%s\n", st->PMTS_text[0],
	       st->PMTS_text[1], st->PMTS_text[2],
	       st->PMTS_fails != before ? "  <- failed" : "");
	if (s == first && !st->PMTS_vals[0]) {
	    printf("module not loaded\n");
	    CHECK(0);
	    break;
	}
	if (s == first)
	    Shot(s);
    }

    printf("geode checks: %u, failed %u\n", st->PMTS_checks,
	   st->PMTS_fails);
    for (i = 0; i < st->PMTS_fails && i < 32; i++)
	printf("  failed: pmctest.goc line %u\n", st->PMTS_failLines[i]);
    CHECK(!st->PMTS_fails);
    CHECK(st->PMTS_checks > 0);

    step(90);			/* quit (by a timer) */
    WAIT_FOR(!Find("pmctest "));
    CHECK(!Find("pmctest "));
    WAIT_FOR(!Find("ui      "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
