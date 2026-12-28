/*
 * test_icreat.c -- the Install Creator (Appl/Install/Instc, ICreat.app)
 * started as the UI starts an application (as test_instf.c): an install
 * document of the DOS16 layout (made by the driver ictest, Geode/ictest.goc)
 * opened in it, its two entries in the file list, closed, quit.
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

#define IC_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) X(color) \
    X(spool) X(math) X(ansic) X(icreat) X(ictest)
#define IC_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
IC_EMBEDDED(IC_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as ictest.goc */
typedef struct {
    GeodeHandle	ICTS_process;
    word	ICTS_attached;
    word	ICTS_checks, ICTS_fails, ICTS_failLine;
    word	ICTS_failLines[32];
    word	ICTS_vals[16];
} ICTState;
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

/* the files of an earlier run gone from a directory of the top */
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

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = ICreat\r\n"
	"[screen 0]\r\ndriver = hostvid\r\n"
	"device = Host Display: 640x480\r\n"
	"[input]\r\nkeyboardOnly = false\r\n"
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
	"[spool]\r\nhostPrinters = false\r\n";
    GeodeLoadError e;
    char *slash;
    GeodeHandle app, drv;
    ICTState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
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
	strcpy(slash + 1, "ICTOP");
    } else
	strcpy(top, "ICTOP");
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
    }
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/spool.geo", spool_geode, spool_geode_size);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/SPOOL", NULL, 0);
    Put("PRIVDATA/STATE", NULL, 0);
    Put("PRIVDATA/WASTE", NULL, 0);
    ClearDir("PRIVDATA/STATE");
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    ClearDir("DOCUMENT");
    ClearDir("DOCUMENT/INSTTEST");
    Put("geos.ini", ini, sizeof(ini) - 1);
#define IC_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    IC_EMBEDDED(IC_REG)
    GeodeRegisterImage("ICreat", icreat_geode, icreat_geode_size);

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    CHECK((GeodeHandle) SysGetInfo(SGIT_UI_PROCESS) != 0);
    WAIT_FOR(Find("ICreat  "));
    app = Find("ICreat  ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("ictest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->ICTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(30); step(s); } } while (0)
#define V(i)	(st->ICTS_vals[i])

    /* 1. up */
    POLL(1, V(0));
    printf("up: app state %#x, documents %u\n", V(0), V(1));
    CHECK(V(0));
    /* 2. the install document made, 3. opened, 4. its two entries listed */
    step(2);
    CHECK(V(0));
    step(3);
    POLL(4, V(0) && V(1) == 2);
    printf("document: open %u, entries in the list %u\n", V(0), V(1));
    CHECK(V(0) && V(1) == 2);
    /* 5. closed, 6. quit */
    step(5);
    CHECK(V(0) == 0);
    step(6);
    WAIT_FOR(!Find("ICreat  "));
    printf("quit: Install Creator gone %u\n", !Find("ICreat  "));
    CHECK(!Find("ICreat  "));

    printf("geode checks: %u, failed %u (first at ictest.goc line %u)\n",
	   st->ICTS_checks, st->ICTS_fails, st->ICTS_failLine);
    for (i = 0; i < st->ICTS_fails && i < 32; i++)
	printf("  failed: ictest.goc line %u\n", st->ICTS_failLines[i]);
    CHECK(!st->ICTS_fails);

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("ictest  "));
    CHECK(!Find("ictest  "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
