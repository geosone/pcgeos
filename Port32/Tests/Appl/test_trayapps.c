#define _GNU_SOURCE		/* (setenv) */
/*
 * test_trayapps.c -- TrayApps (Appl/SysTray/TrayApps, trayapps.geo), started
 * as the UI starts an application: booted with the Motif specific UI on the
 * host video driver with the task bar (the express menu: the system tray),
 * "[ui] execOnStartup = trayapps".  USERDATA/TRAYAPPS holds an application
 * (Book Reader) put there before the boot.  The test driver traytest
 * (Geode/traytest.goc), a process of its own, looks at it (Port32/ABI.md
 * 13fc): the folder, the application found, the tray interaction of the
 * express menu with one trigger for it (token and file name), a press of
 * the trigger starting the application through IACP; quit (the tray
 * interaction destroyed).  With the argument "notray" there is no task bar:
 * the express menu makes no tray interaction and TrayApps ends by itself
 * after its timer of three seconds.
 */
#include "kernelC.h"
#include <initfile.h>
#include <sysstats.h>
#include <system.h>
#include "ghal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TR_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(compress) X(conview) X(reader) \
    X(trayapps) X(traytest)
#define TR_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
TR_EMBEDDED(TR_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as traytest.goc */
typedef struct {
    GeodeHandle	TRS_process;
    word	TRS_attached;
    word	TRS_checks, TRS_fails, TRS_failLine;
    word	TRS_failLines[16];
    word	TRS_vals[12];
} TRState;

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

int main(int argc, char **argv)
{
    static const char iniHead[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = trayapps\r\n"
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
    TRState *st;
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
	strcpy(slash + 1, notray ? "TRNTOP" : "TRTOP");
    } else
	strcpy(top, notray ? "TRNTOP" : "TRTOP");
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
	snprintf(path, sizeof(path), "%s%cPRIVDATA%cToken Database", top,
		 sep, sep);
	(void) ghal_fs_delete(path);
    }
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
    /* the folder of TrayApps with one application in it */
    Put("USERDATA/TRAYAPPS", NULL, 0);
    ClearDir("USERDATA/TRAYAPPS");
    Put("USERDATA/TRAYAPPS/reader.geo", reader_geode, reader_geode_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    snprintf(ini, sizeof(ini), "%s%s%s", iniHead,
	     notray ? iniNoTray : iniTray, iniTail);
    Put("geos.ini", ini, strlen(ini));
#define TR_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    TR_EMBEDDED(TR_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("trayapps"));
    app = Find("trayapps");
    CHECK(app != 0);
    if (!app)
	return 1;
    if (notray) {
	/* no system tray: the express menu makes no tray interaction; the
	 * application ends after its timer of three seconds (the timer's
	 * message carries the tick count before the timer ID) */
	WAIT_FOR(!Find("trayapps"));
	printf("notray: trayapps gone by itself %u\n", !Find("trayapps"));
	CHECK(!Find("trayapps"));
	SysShutdown(SST_CLEAN, NullOptr, 0);	/* (no user application) */
	WAIT_FOR(!Find("ui      ") && !Find("spool   "));
	CHECK(!Find("spool   "));
	CHECK(!Find("ui      "));
	printf(fails ? "%d FAILED\n" : "all passed\n", fails);
	return fails != 0;
    }
    drv = GeodeLoad("traytest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->TRS_attached);

#define V(i)	(st->TRS_vals[i])

    /* 1. the folder, the application, the tray interaction and its trigger */
    TimerSleep(120);			/* the express menu makes the item */
    step(1);
    TimerSleep(40);
    printf("tray: folder %u, apps found %u, items %u, usable %u, triggers"
	   " %u, trigger class %u, token ok %u\n", V(1), V(2), V(3), V(4),
	   V(5), V(6), V(7));
    CHECK(V(1) && V(2) == 1 && V(3) == 1 && V(4) && V(5) == 1 && V(6) &&
	  V(7));

    /* 2. the trigger pressed: the application starts */
    step(2);
    WAIT_FOR(Find("reader  "));
    printf("press: reader started %u\n", Find("reader  ") != 0);
    CHECK(Find("reader  ") != 0);

    printf("geode checks: %u, failed %u (first at traytest.goc line %u)\n",
	   st->TRS_checks, st->TRS_fails, st->TRS_failLine);
    for (i = 0; i < st->TRS_fails && i < 16; i++)
	printf("  failed: traytest.goc line %u\n", st->TRS_failLines[i]);
    CHECK(!st->TRS_fails);

    /* the reader (the one application a user can use) quits: the UI goes
     * with it and TrayApps, which is not one (its close message destroys
     * the tray interaction of the express menu) */
    if (Find("reader  "))
	CObjMessageP(MF_FORCE_QUEUE, GeodeGetAppObject(Find("reader  ")),
		     KMSG_META_QUIT, NULL, 0, NULL, 0);
    WAIT_FOR(!Find("reader  "));
    CHECK(!Find("reader  "));
    WAIT_FOR(!Find("trayapps"));
    printf("quit: trayapps gone %u\n", !Find("trayapps"));
    CHECK(!Find("trayapps"));

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("traytest"));
    CHECK(!Find("traytest"));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
