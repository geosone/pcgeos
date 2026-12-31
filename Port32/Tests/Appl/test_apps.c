/*
 * test_apps.c -- the smoke test of the small applications (the EduApps,
 * TicTac, FFinder, ...), one program per application (the macros
 * APP_NAME, the geode's name, and APP_EXTRA, the geodes it needs beyond
 * the UI's, are set per application by Appl/CMakeLists.txt): booted with
 * the Motif specific UI on the host video driver, "[ui] execOnStartup =
 * <app>".  The test driver apptest (Geode/apptest.goc) looks at the
 * application object the way the user does: attached, its primary built
 * by the specific UI and on the screen, with a window.  Then
 * MSG_META_QUIT ends the application and the UI shuts down.
 *
 * APPS_SHOT=<file>: the screen (640x480) as a PPM after the application
 * is up.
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

#ifdef APP_E1
#define APP_EXTRA1(X) X(APP_E1)
#else
#define APP_EXTRA1(X)
#endif
#ifdef APP_E2
#define APP_EXTRA2(X) X(APP_E2)
#else
#define APP_EXTRA2(X)
#endif
#ifdef APP_E3
#define APP_EXTRA3(X) X(APP_E3)
#else
#define APP_EXTRA3(X)
#endif
#ifdef APP_E4
#define APP_EXTRA4(X) X(APP_E4)
#else
#define APP_EXTRA4(X)
#endif
#ifdef APP_E5
#define APP_EXTRA5(X) X(APP_E5)
#else
#define APP_EXTRA5(X)
#endif
#ifdef APP_E6
#define APP_EXTRA6(X) X(APP_E6)
#else
#define APP_EXTRA6(X)
#endif
#ifdef APP_E7
#define APP_EXTRA7(X) X(APP_E7)
#else
#define APP_EXTRA7(X)
#endif
#ifdef APP_E8
#define APP_EXTRA8(X) X(APP_E8)
#else
#define APP_EXTRA8(X)
#endif
#ifdef APP_E9
#define APP_EXTRA9(X) X(APP_E9)
#else
#define APP_EXTRA9(X)
#endif
#ifdef APP_E10
#define APP_EXTRA10(X) X(APP_E10)
#else
#define APP_EXTRA10(X)
#endif
#ifdef APP_E11
#define APP_EXTRA11(X) X(APP_E11)
#else
#define APP_EXTRA11(X)
#endif
#ifdef APP_E12
#define APP_EXTRA12(X) APP_EXTRA13(X) X(APP_E12)
#else
#define APP_EXTRA12(X)
#endif
#ifdef APP_E13
#define APP_EXTRA13(X) X(APP_E13)
#else
#define APP_EXTRA13(X)
#endif
#define APPS_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(compress) X(apptest) \
    X(APP_NAME) APP_EXTRA1(X) APP_EXTRA2(X) APP_EXTRA3(X) APP_EXTRA4(X) APP_EXTRA5(X) \
    APP_EXTRA6(X) APP_EXTRA7(X) APP_EXTRA8(X) APP_EXTRA9(X) \
    APP_EXTRA10(X) APP_EXTRA11(X) APP_EXTRA12(X)
#define APPS_DECL(n) APPS_DECL_(n)
#define APPS_DECL_(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
APPS_EMBEDDED(APPS_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

#define STR_(x) #x
#define STR(x) STR_(x)

/* as apptest.goc */
typedef struct {
    GeodeHandle	ATS_process;
    word	ATS_attached;
    word	ATS_checks, ATS_fails, ATS_failLine;
    word	ATS_failLines[32];
    word	ATS_vals[16];
    char	ATS_name[16];
} ATState;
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

/* a directory and all in it gone (a run of this test begins on an empty
 * tree: what an application left half-written is no state of the next) */
static void RemoveTree(const char *path)
{
    char name[260], file[600];
    ghal_dir *dir;
    ghal_fs_info info;

    if (ghal_fs_opendir(path, &dir) == GHAL_OK) {
	while (ghal_fs_readdir(dir, name, sizeof(name), &info) == GHAL_OK) {
	    if (name[0] == '.')
		continue;
	    snprintf(file, sizeof(file), "%s%c%s", path, sep, name);
	    if (info.attrs & GHAL_FS_ATTR_DIR)
		RemoveTree(file);
	    else
		(void) ghal_fs_delete(file);
	}
	ghal_fs_closedir(dir);
    }
    (void) ghal_fs_rmdir(path);
}

static GeodeHandle Find(const char *name)
{
    return GeodeFind(name, GEODE_NAME_SIZE, 0, 0);
}

static void Shot(void)
{
    const char *f = getenv("APPS_SHOT");
    FILE *o;
    int x, y, w = 640, h = 480;

    if (!f)
	return;
    TimerSleep(30);
    o = fopen(f, "wb");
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

/* the installers of Ensemble 4.01 products look at [system] version */
#ifdef APP_SYSVER
#define APP_INI_EXTRA "[system]\r\nversion = 4.010\r\n"
#elif defined(APP_PPPINI)
/* the TCP/IP domain, over the PPP driver */
#define APP_INI_EXTRA "[socket]\r\ndomains = tcpip\r\ndriverCloseDelay = 1\r\n" \
    "[tcpip]\r\ndriver = tcpip\r\ndriverType = 0\r\nlink = ppp\r\n"
#elif defined(APP_IRLAPINI)
/* the IRLAP domain: a link driver, which the socket library loads */
#define APP_INI_EXTRA "[socket]\r\ndomains = irlap\r\ndriverCloseDelay = 1\r\n" \
    "[irlap]\r\ndriver = irlap\r\n"
#elif defined(APP_IDIALINI)
/* the TCP/IP domain over the PPP driver, and the access points the dial-up
 * application lists (accessPoint0001 is the one it protects) */
#define APP_INI_EXTRA "[socket]\r\ndomains = tcpip\r\ndriverCloseDelay = 1\r\n" \
    "[tcpip]\r\ndriver = tcpip\r\ndriverType = 0\r\nlink = ppp\r\n" \
    "[accpnt]\r\ncontents = {\r\n00010001\r\n00020001\r\n}\r\nprevID = 2\r\n" \
    "[accessPoint0001]\r\nname = Default\r\n" \
    "[accessPoint0002]\r\nname = Home ISP\r\nphone = 5551234\r\n"
#elif defined(APP_SOCKINI)
/* the TCP/IP domain, over the test link driver (the images' names) */
#define APP_INI_EXTRA "[socket]\r\ndomains = tcpip\r\ndriverCloseDelay = 1\r\n" \
    "[tcpip]\r\ndriver = tcpip\r\ndriverType = 0\r\nlink = lnkdrv\r\n"
#else
#define APP_INI_EXTRA ""
#endif

/* the interface level (a title bar trigger of the idialc library is for the
 * introductory one) */
#ifdef APP_IDIALCUI
#define APP_UILEVEL_INI "interfaceLevel = 0\r\n"
#else
#define APP_UILEVEL_INI ""
#endif

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = " STR(APP_NAME) "\r\n"
	"[screen 0]\r\ndriver = hostvid\r\n"
	"device = Host Display: 640x480\r\n"
	"[input]\r\nkeyboardOnly = false\r\n"
	"[uiFeatures]\r\nexpressOptions = 4041\r\n"
	"docControlOptions = 0\r\nlaunchOptions = 32768\r\n"
	"launchModel = 2\r\nlaunchLevel = 3\r\nwindowOptions = 2048\r\n"
	"helpOptions = 0\r\n" APP_UILEVEL_INI
	"[motif options]\r\ntaskBarEnabled = true\r\n"
	"taskBarPosition = 2\r\ntaskBarAutoHide = false\r\n"
	"taskBarMovable = false\r\nbuttonInvertDelay = 6\r\n"
	"activetitlebarcolor = 8\r\nclickSounds = false\r\n"
	"rightClickHelp = true\r\ngadgetRepeatDelay = 18\r\n"
	"scrollArrowSize = 12\r\nhelpbgColor = 254\r\nselectColor = 135\r\n"
	/* (never the host's printers) */
	"[spool]\r\nhostPrinters = false\r\n" APP_INI_EXTRA;
    GeodeLoadError e;
    char *slash;
    GeodeHandle app, drv;
    ATState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    char name[GEODE_NAME_SIZE + 1];
    int i;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
#ifdef __linux__
    setenv("GEOS_DISPLAY", "window", 1);
#endif
    strncpy(top, argv[0], sizeof(top) - 16);
    top[sizeof(top) - 16] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, APP_TOPDIR);
    } else
	strcpy(top, APP_TOPDIR);
    RemoveTree(top);
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
    }
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
#if defined(APP_SOCKINI) || defined(APP_IRLAPINI) || defined(APP_PPPINI) || defined(APP_IDIALINI)
    Put("SYSTEM/SOCKET", NULL, 0);	/* where the socket library loads drivers from */
#endif
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/compress.geo", compress_geode, compress_geode_size);
#ifdef APP_IMPEXFILES
    /* the translation libraries the application imports with (the files
     * of SYSTEM\IMPEX: GeodeUseLibrary looks there) */
    Put("SYSTEM/IMPEX", NULL, 0);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/WASTE", NULL, 0);	/* where the converters keep temporary files */
    Put("SYSTEM/IMPEX/pcx.geo", pcx_geode, pcx_geode_size);
    Put("SYSTEM/IMPEX/bmp.geo", bmp_geode, bmp_geode_size);
#endif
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
#ifdef APP_SYSVER
    /* what the installers of Ensemble 4.01 products read of the desktop
     * (tainst: version.txt in the top directory) */
    Put("version.txt", "GEOS Ensemble Version 4.0\r\n", 27);
#endif
#define APPS_REG(n) APPS_REG_(n)
#define APPS_REG_(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    APPS_EMBEDDED(APPS_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    CHECK(SysGetInfo(SGIT_UI_PROCESS) != 0);
#ifdef APP_QUICKQUIT
    /* an application that does its work at start and ends so soon that
     * the poll may never see it (the DOS launcher: DosExec and quit): the
     * UI, whose last application it is, ends with it */
    {
	int w;

	for (w = 0; w < 6 && Find("ui      "); w++) {
	    WAIT_FOR(!Find("ui      "));
	}
    }
    printf("ended by itself: %u\n", !Find("ui      "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
#endif
    /* the geode's name as the kernel has it: the target name padded
     * (APP_GEODE_NAME is the .gp's, up to 8 characters) */
    snprintf(name, sizeof(name), "%-8.8s", APP_GEODE_NAME);
    WAIT_FOR(Find(name));
    app = Find(name);
    printf("%s: %s\n", name, app ? "loaded" : "NOT LOADED");
    CHECK(app != 0);
    if (!app)
	return 1;
#ifdef APP_SELFQUIT
    /* an application that does its work at start and ends by itself (no
     * user interface): gone, and the UI with it */
    WAIT_FOR(!Find(name));
    printf("ended by itself: %u\n", !Find(name));
    CHECK(!Find(name));
    WAIT_FOR(!Find("ui      "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
#endif
    drv = GeodeLoad("apptest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->ATS_attached);
    strncpy(st->ATS_name, name, sizeof(st->ATS_name) - 1);

#define V(i)	(st->ATS_vals[i])
#ifdef APP_ENTER
    /* a notification at start (the application waits for its OK): the
     * dialog is up once the application object is */
    for (i = 0; i < 100; i++) {
	TimerSleep(5);
	step(2);
	if (V(0))
	    break;
    }
    printf("notification answered: %u\n", V(0));
    CHECK(V(0));
#endif
    for (i = 0; i < 200; i++) {
	TimerSleep(5);
	step(1);
	if (V(0) && V(1) && V(2) && V(3))
	    break;
    }
    printf("up: application object %u, attached %u, children %u, "
	   "realized %u, with a window %u\n", V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) && V(1) && V(2) && V(3));
    Shot();

    /* quit: the application goes, and the UI shuts down */
    step(20);
    WAIT_FOR(!Find(name));
    printf("quit: gone %u\n", !Find(name));
    CHECK(!Find(name));

    printf("geode checks: %u, failed %u (first at apptest.goc line %u)\n",
	   st->ATS_checks, st->ATS_fails, st->ATS_failLine);
    CHECK(!st->ATS_fails);
#ifdef APP_SHUTDOWN
    /* the application is gone but the UI stays (a library with an
     * application part, the Mailbox, is on its field): the system
     * shutdown ends it */
    SysShutdown(SST_CLEAN_FORCED, NullOptr, 0);
#endif

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("apptest "));
    CHECK(!Find("apptest "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
