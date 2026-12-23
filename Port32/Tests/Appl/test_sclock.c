#define _GNU_SOURCE		/* (setenv) */
/*
 * test_sclock.c -- SysTray Clock (Appl/SysTray/SClock, sclock.geo), started
 * as the UI starts an application: booted with the Motif specific UI on the
 * host video driver with the task bar (the express menu: the system tray),
 * "[ui] execOnStartup = sclock".  The test driver sctest (Geode/sctest.goc),
 * a process of its own, looks at it (Port32/ABI.md 13fd): the clock the
 * express menu made in the tray (its class, usable and realized, the timer
 * of the minute, the time as its moniker), the date and time notification,
 * a click that opens the menu with the date, the second one that closes it,
 * a lost focus that closes it, the launch of the calendar and of the
 * preferences with none there; quit (the clock destroyed).
 *
 * With the argument "notray" there is no task bar (no system tray: the
 * express menu makes no clock) and the application ends by itself when its
 * timer of three seconds runs out.
 */
#include "kernelC.h"
#include <initfile.h>
#include <sysstats.h>
#include <system.h>
#include "ghal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SC_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(compress) X(sclock) X(sctest)
#define SC_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
SC_EMBEDDED(SC_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as sctest.goc */
typedef struct {
    GeodeHandle	SCTS_process;
    word	SCTS_attached;
    word	SCTS_checks, SCTS_fails, SCTS_failLine;
    word	SCTS_failLines[24];
    word	SCTS_vals[16];
} SCTState;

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

/* the state files of an earlier run gone */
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
    static const char iniHead[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = sclock\r\n"
	"[screen 0]\r\ndriver = hostvid\r\n"
	"device = Host Display: 640x480\r\n"
	"[input]\r\nkeyboardOnly = false\r\n";
    static const char iniTray[] =
	"[uiFeatures]\r\nexpressOptions = 4041\r\n"
	"docControlOptions = 0\r\nlaunchOptions = 32768\r\n"
	"launchModel = 2\r\nlaunchLevel = 3\r\nwindowOptions = 2048\r\n"
	"helpOptions = 0\r\n"
	"[motif options]\r\ntaskBarEnabled = true\r\n"
	"taskBarPosition = 2\r\ntaskBarAutoHide = false\r\n"
	"taskBarMovable = false\r\n";
    static const char iniNoTray[] =
	"[uiFeatures]\r\nexpressOptions = 0\r\n"
	"[motif options]\r\ntaskBarEnabled = false\r\n";
    static const char iniTail[] = "[spool]\r\nhostPrinters = false\r\n";
    int notray = argc > 1 && !strcmp(argv[1], "notray");
    char ini[1024];
    GeodeLoadError e;
    char *slash;
    GeodeHandle ui, app, drv;
    SCTState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    int i;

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
	strcpy(slash + 1, notray ? "SCNTOP" : "SCTOP");
    } else
	strcpy(top, notray ? "SCNTOP" : "SCTOP");
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
	snprintf(path, sizeof(path), "%s%cPRIVDATA%cToken Database", top,
		 sep, sep);
	(void) ghal_fs_delete(path);
    }
    snprintf(ini, sizeof(ini), "%s%s%s", iniHead,
	     notray ? iniNoTray : iniTray, iniTail);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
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
    Put("geos.ini", ini, strlen(ini));
#define SC_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    SC_EMBEDDED(SC_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("sclock  "));
    app = Find("sclock  ");
    CHECK(app != 0);
    if (!app)
	return 1;

    drv = GeodeLoad("sctest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->SCTS_attached);

#define V(i)	(st->SCTS_vals[i])

    if (notray) {
	/* no system tray: the express menu makes no clock; the
	 * application ends after its three seconds */
	TimerSleep(60);
	step(11);
	printf("notray: clock made %u, emc %u, attach timer %u (id %u)\n",
	       V(1), V(2), V(3), V(4));
	WAIT_FOR(!Find("sclock  "));
	printf("notray: sclock gone by itself %u\n", !Find("sclock  "));
	CHECK(!Find("sclock  "));
	CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		     &dp, sizeof(dp), NULL, 0);
	WAIT_FOR(!Find("sctest  "));
	SysShutdown(SST_CLEAN, NullOptr, 0);	/* (the UI stays: no user
						 * application) */
	WAIT_FOR(!Find("ui      ") && !Find("spool   "));
	CHECK(!Find("spool   "));
	CHECK(!Find("ui      "));
	printf(fails ? "%d FAILED\n" : "all passed\n", fails);
	return fails != 0;
    }


    /* 1. the clock of the tray */
    TimerSleep(120);			/* the express menu makes the item */
    step(1);
    TimerSleep(30);
    step(1);				/* (the visible clock has its timer) */
    printf("clock: made %u, emc %u, attach timer gone %u, class %u, usable"
	   " %u, realized %u, notify attr %u, vardata %u, timer %u, menu"
	   " closed %u, time %u\n", V(1), V(2), V(3), V(4), V(5), V(6), V(7),
	   V(8), V(9), V(10), V(11));
    CHECK(V(1) && V(2) && V(3) && V(4) && V(5) && V(6) && V(7) && V(8) &&
	  V(9) && V(10) && V(11));

    /* 2. the date and time notification */
    step(2);
    printf("time: replaced %u, notified %u, updated %u\n", V(1), V(2), V(3));
    CHECK(V(1) && V(2) && V(3));

    /* 3.-4. a click opens the menu: the date */
    step(3);
    printf("click: processed %u, open %u\n", V(1), V(2));
    CHECK(V(1) && V(2));
    TimerSleep(60);
    step(4);
    printf("menu: date in the trigger %u, realized %u, two triggers %u, "
	   "adjust %u\n", V(1), V(2), V(3), V(4));
    CHECK(V(1) && V(2) && V(3) && V(4));

    /* 5.-6. the second click closes it */
    step(5);
    TimerSleep(60);
    step(6);
    printf("second click: closed %u, menu down %u\n", V(1), V(1));
    CHECK(V(1));

    /* 7.-9. open again, the focus lost: closed */
    step(7);
    TimerSleep(60);
    step(8);
    TimerSleep(60);
    step(9);
    printf("focus: closed %u, menu down %u\n", V(1), V(2));
    CHECK(V(1) && V(2));

    /* 10. the calendar, the preferences: none there, the clock lives on */
    step(10);
    TimerSleep(60);
    printf("launch: clock alive %u, tray clock %u\n", V(1), V(2));
    CHECK(V(1) && V(2));

    printf("geode checks: %u, failed %u (first at sctest.goc line %u)\n",
	   st->SCTS_checks, st->SCTS_fails, st->SCTS_failLine);
    for (i = 0; i < st->SCTS_fails && i < 24; i++)
	printf("  failed: sctest.goc line %u\n", st->SCTS_failLines[i]);
    CHECK(!st->SCTS_fails);

    /* quit: the clock is destroyed in the express menu, the application
     * goes (it was the last one: the UI shuts down) */
    CObjMessageP(MF_FORCE_QUEUE, GeodeGetAppObject(Find("sclock  ")),
		 KMSG_META_QUIT, NULL, 0, NULL, 0);
    WAIT_FOR(!Find("sclock  "));
    printf("quit: sclock gone %u\n", !Find("sclock  "));
    CHECK(!Find("sclock  "));

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("sctest  "));
    CHECK(!Find("sctest  "));
    /* the clock is not an application a user can use: the UI does not
     * end with it; the system is shut down */
    SysShutdown(SST_CLEAN, NullOptr, 0);
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
