/*
 * test_pref_configui.c -- the preference module Configure UI
 * (Library/Pref/ConfigUI; Port32/ABI.md 13cn).  Booted with the Motif
 * specific UI on the host video driver, "[ui] execOnStartup =
 * cfuitest" (Geode/cfuitest.goc), which loads configui.geo from
 * SYSTEM/PREF as PrefMgr does and works its dialog: the ini file's
 * settings loaded; the launch model, the autosave time (minutes in the
 * dialog, seconds in the ini file), the programs run on startup and
 * the file associations changed; applied (the restart question
 * answered Yes: the C kernel does not restart) and the ini file read
 * back; changed again and cancelled (reset).  The ini file is the test
 * tree's own (CFUTOP).
 */
#define _GNU_SOURCE		/* (setenv) */
#include "kernelC.h"
#include <initfile.h>
#include "ghal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CU_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(config) X(cfuitest) X(ansic) X(math)
#define CU_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
CU_EMBEDDED(CU_DECL)
CU_DECL(configui)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as cfuitest.goc */
typedef struct {
    GeodeHandle	CFUS_process;
    word	CFUS_attached;
    word	CFUS_checks, CFUS_fails, CFUS_failLine;
    word	CFUS_failLines[32];
    word	CFUS_vals[16];
    char	CFUS_text[4][64];
} CFUState;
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

/* the screen as a PPM file (CONFIGUI_SHOT: a printf pattern of the
 * step), for Port32/tools/cfuiref-cmp.sh */
static void Shot(int step)
{
    const char *f = getenv("CONFIGUI_SHOT");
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
	"execOnStartup = cfuitest\r\n"
	"autosave = true\r\nautosaveTime = 300\r\n"
	"[screen 0]\r\ndriver = hostvid\r\n"
	"device = Host Display: 640x480\r\n"
	"[input]\r\nkeyboardOnly = false\r\n"
	"[uiFeatures]\r\nexpressOptions = 4041\r\n"
	"launchModel = 2\r\nlaunchLevel = 3\r\nwindowOptions = 2048\r\n"
	"helpOptions = 0\r\n"
	"[motif options]\r\ntaskBarEnabled = false\r\n"
	"[fileManager]\r\nfilenameTokens = {\r\n"
	"*.TXT = \"FILE\",0,\"TEDT\",0\r\n"
	"README = \"FILE\",0\r\n}\r\n"
	"[spool]\r\nhostPrinters = false\r\n";
    GeodeLoadError e;
    char *slash, path[300];
    GeodeHandle app;
    CFUState *st;
    void (*step)(word);
    Boolean (*answer)(word);
    int i;

    (void) argc;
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
	strcpy(slash + 1, "CFUTOP");
    } else
	strcpy(top, "CFUTOP");
    ghal_fs_mkdir(top);
    snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
    remove(path);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/PREF", NULL, 0);
    Put("SYSTEM/PREF/configui.geo", configui_geode, configui_geode_size);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/STATE", NULL, 0);
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    /* a fresh ini file each run */
    Put("geos.ini", ini, strlen(ini));
#define CU_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    CU_EMBEDDED(CU_REG)
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    WAIT_FOR(Find("cfuitest"));
    app = Find("cfuitest");
    CHECK(app != 0);
    if (!app) {
	GeodeLoad("cfuitest", GA_PROCESS, 0, 0, 0, &e);
	printf("cfuitest not up: GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(app, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(app, 1);
    answer = (Boolean (*)(word)) ProcGetLibraryEntry(app, 2);
    WAIT_FOR(st->CFUS_attached);
#define V(i)	(st->CFUS_vals[i])
#define T(i)	(st->CFUS_text[i])

    /* 1. up, the ini file's settings */
    step(1);
    printf("up %u: launch model %u, autosave %u min, startup %u (\"%s\"), "
	   "associations %u (\"%s\", \"%s\"), changed %u, section %u, "
	   "appearance usable %u\n", V(0), V(1), V(2), V(3), T(0), V(4),
	   T(1), T(2), V(5), V(6), V(7));
    if (!V(0)) {
	printf("configui.geo not loaded\n");
	return 1;
    }
    Shot(1);
    /* 2. Advanced: launch model, autosave, a startup program removed */
    step(2);
    printf("advanced: usable %u (appearance %u), remove enabled %u -> "
	   "%u, startup left %u, remove %u, changed %u\n", V(0), V(1),
	   V(2), V(3), V(4), V(5), V(6));
    Shot(2);
    /* 3. File managers: an association added, one selected */
    step(3);
    printf("file managers: usable %u, associations %u (\"%s\", \"%s\", "
	   "\"%s\"), remove enabled %u, program \"%s\"\n", V(0), V(1),
	   T(0), T(1), T(2), V(2), T(3));
    Shot(3);
    /* 4. applied: the restart question answered Yes */
    step(4);
    for (i = 0; i < 500 && !answer(1); i++)
	TimerSleep(2);
    printf("restart question %s\n", i < 500 ? "answered" : "not seen");
    CHECK(i < 500);
    TimerSleep(30);
    /* 5. the ini file */
    step(5);
    printf("applied: launchModel %u, autosaveTime %u, execOnStartup "
	   "\"%s\", filenameTokens \"%s\", specific \"%s\"\n", V(0), V(1),
	   T(0), T(1), T(2));
    /* 6. changed again, cancelled */
    step(6);
    printf("cancel: changed %u, launch model %u, autosave %u min, "
	   "startup %u, associations %u; ini %u, %u\n", V(0), V(1), V(2),
	   V(3), V(4), V(5), V(6));

    printf("geode checks: %u, failed %u (first at cfuitest.goc line %u)\n",
	   st->CFUS_checks, st->CFUS_fails, st->CFUS_failLine);
    for (i = 0; i < st->CFUS_fails && i < 32; i++)
	printf("  failed: cfuitest.goc line %u\n", st->CFUS_failLines[i]);
    CHECK(!st->CFUS_fails);

    /* 20. down and quit */
    step(20);
    WAIT_FOR(!Find("cfuitest"));
    CHECK(!Find("cfuitest"));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
