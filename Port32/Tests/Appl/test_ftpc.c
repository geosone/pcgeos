/*
 * test_ftpc.c -- the FTP client (Appl/Breadbox/ftpc), started as the UI
 * starts an application: booted with the Motif specific UI on the host video
 * driver, "[ui] execOnStartup = ftpc", the TCP/IP domain over the test link
 * driver.  The test driver ftpctest (Geode/ftpctest.goc), a process of its
 * own with a small FTP server (the client connects to it over the loopback),
 * does what a user does: opens the connection dialog, adds a site in the
 * site list's own dialog (name, address, user, password), connects, looks at
 * the remote list, downloads a file to the local directory, uploads one from
 * it, and closes the connection; this test looks at what the server saw
 * (the login, the verbs, the bytes of the upload) and at the file that landed
 * in the local directory.
 *
 * APPS_SHOT=<file>: the screen (640x480) as a PPM once the list is shown.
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

#define APPS_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(compress) X(ftpctest) X(ftpc) \
    X(socket) X(netutils) X(tcpip) X(lnkdrv) X(resolver) X(accpnt) \
    X(config) X(extui) X(ftplib) X(flllib) X(sitelist) X(parentc)
#define APPS_DECL(n) APPS_DECL_(n)
#define APPS_DECL_(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
APPS_EMBEDDED(APPS_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as ftpctest.goc */
#define DATA_SIZE	300
#define UP_SIZE		400
#define MAX_NAMES	12
typedef struct {
    GeodeHandle	FTS_process;
    word	FTS_attached;
    word	FTS_checks, FTS_fails, FTS_failLine;
    word	FTS_failLines[32];
    word	FTS_vals[16];
    char	FTS_text[200];
    word	FTS_connections;
    word	FTS_serverDone;
    char	FTS_user[40], FTS_pass[40];
    char	FTS_verbs[300];
    word	FTS_retr, FTS_stor;
    word	FTS_upSize;
    unsigned char FTS_upFile[UP_SIZE + 4];
    word	FTS_quit;
    word	FTS_nNames;
    char	FTS_names[MAX_NAMES][24];
} FTCState;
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
 * tree) */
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

/* nothing transferring (the progress dialog of the client not up), twice in
 * a row */
#define IDLE() \
    do { int k_; for (k_ = 0; k_ < 400; k_++) { TimerSleep(5); step(18); \
	if (V(0)) { TimerSleep(10); step(18); if (V(0)) break; } } } while (0)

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

/* the TCP/IP domain, over the test link driver (the images' names) */
#define APP_INI_EXTRA "[socket]\r\ndomains = tcpip\r\ndriverCloseDelay = 1\r\n" \
    "[tcpip]\r\ndriver = tcpip\r\ndriverType = 0\r\nlink = lnkdrv\r\n" \
    "[accpnt]\r\nactive1 = 1\r\n" \
    "[accessPoint0001]\r\nname = Test\r\nphone = 5551234\r\n"

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = " "ftpc" "\r\n"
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
	/* (never the host's printers) */
	"[spool]\r\nhostPrinters = false\r\n" APP_INI_EXTRA;
    GeodeLoadError e;
    char *slash;
    GeodeHandle app, drv;
    FTCState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    char name[GEODE_NAME_SIZE + 1];
    unsigned char upData[UP_SIZE], dataFile[DATA_SIZE];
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
	strcpy(slash + 1, "ATftpc");
    } else
	strcpy(top, "ATftpc");
    RemoveTree(top);
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
    }
    for (i = 0; i < UP_SIZE; i++)
	upData[i] = (unsigned char) (i * 5 + 1);
    for (i = 0; i < DATA_SIZE; i++)
	dataFile[i] = (unsigned char) (i * 3 + 7);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/SOCKET", NULL, 0);	/* where the socket library loads drivers from */
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/compress.geo", compress_geode, compress_geode_size);
    Put("SYSTEM/spool.geo", spool_geode, spool_geode_size);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/SPOOL", NULL, 0);
    Put("PRIVDATA/STATE", NULL, 0);
    Put("PRIVDATA/WASTE", NULL, 0);	/* the client lists a directory through a temporary file there */
    ClearDir("PRIVDATA/STATE");
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    /* what the user uploads: in the local directory the client starts in */
    Put("DOCUMENT/up.bin", upData, UP_SIZE);
    Put("geos.ini", ini, sizeof(ini) - 1);
#define APPS_REG(n) APPS_REG_(n)
#define APPS_REG_(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    APPS_EMBEDDED(APPS_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    CHECK(SysGetInfo(SGIT_UI_PROCESS) != 0);
    snprintf(name, sizeof(name), "%-8s", "ftpc");
    WAIT_FOR(Find(name));
    app = Find(name);
    printf("%s: %s\n", name, app ? "loaded" : "NOT LOADED");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("ftpctest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->FTS_attached);

#define V(i)	(st->FTS_vals[i])
    /* (polled: the step until the value it waits for is there) */
#define POLL(n, cond, tries) \
    for (i = 0; i < (tries); i++) { TimerSleep(5); step(n); if (cond) break; }

    step(1);
    CHECK(V(0));
    POLL(2, V(0), 400);
    printf("window up: %u\n", V(0));
    CHECK(V(0));

    /* "Open Connection": the dialog with the site list */
    step(3);
    POLL(4, V(0) && V(1), 600);
    printf("connection dialog up %u, site list built %u\n", V(0), V(1));
    CHECK(V(0) && V(1));

    /* a site added in the site list's own dialog */
    step(5);
    POLL(6, V(0), 600);
    printf("site dialog up: %u\n", V(0));
    CHECK(V(0));
    step(7);
    POLL(8, V(0) && V(1), 600);
    printf("site added: current site %u, address ok %u (%s)\n", V(0), V(1),
	   st->FTS_text);
    CHECK(V(0) && V(1));

    /* connect */
    step(9);
    POLL(10, V(0) && V(2) >= 2 && V(3), 800);
    printf("connected: connections %u, login ok %u (%s/%s), remote list %u "
	   "entries, data.bin and sub there %u\n", V(0), V(1), st->FTS_user,
	   st->FTS_pass, V(2), V(3));
    printf("server saw so far: %s\n", st->FTS_verbs);
    CHECK(V(0) == 1 && V(1) && V(2) >= 2 && V(3));
    {
	word k;

	for (k = 0; k < st->FTS_nNames; k++)
	    printf("  remote %u: %s\n", k, st->FTS_names[k]);
    }
    Shot();
    step(11);
    {
	word k;

	for (k = 0; k < st->FTS_nNames; k++)
	    printf("  local %u: %s\n", k, st->FTS_names[k]);
    }

    /* download */
    step(12);
    printf("data.bin chosen: %u\n", V(0));
    CHECK(V(0));
    POLL(13, V(0), 800);
    printf("download: server saw RETR %u\n", V(0));
    CHECK(V(0));
    {
	char path[300];
	ghal_file *f;
	size_t got = 0;
	unsigned char buf[DATA_SIZE + 4];
	int found = 0;

	snprintf(path, sizeof(path), "%s%cDOCUMENT%cdata.bin", top, sep, sep);
	for (i = 0; i < 400 && !found; i++) {
	    got = 0;
	    if (ghal_fs_open(path, GHAL_FS_READ, &f) == GHAL_OK) {
		ghal_fs_read(f, buf, sizeof(buf), &got);
		ghal_fs_close(f);
		if (got == DATA_SIZE)
		    found = 1;
	    }
	    if (!found)
		TimerSleep(5);
	}
	printf("downloaded: %lu bytes\n", (unsigned long) got);
	CHECK(found && !memcmp(buf, dataFile, DATA_SIZE));
    }

    /* upload (after the download's batch: its progress dialog gone) */
    IDLE();
    printf("status: %s\n", st->FTS_text);
    step(14);
    printf("up.bin chosen: %u\n", V(0));
    CHECK(V(0));
    POLL(15, V(0) && V(1) == UP_SIZE, 800);
    printf("upload: server saw STOR %u, %u bytes\n", V(0), V(1));
    CHECK(V(0) && V(1) == UP_SIZE && !memcmp(st->FTS_upFile, upData, UP_SIZE));

    /* close the connection */
    step(16);
    POLL(17, V(0), 600);
    printf("closed: server saw QUIT %u\n", V(0));
    CHECK(V(0));
    printf("server saw: %s\n", st->FTS_verbs);

    /* quit */
    step(20);
    WAIT_FOR(!Find(name));
    printf("quit: gone %u\n", !Find(name));
    CHECK(!Find(name));
    step(21);
    WAIT_FOR(st->FTS_serverDone);
    CHECK(st->FTS_serverDone);

    printf("geode checks: %u, failed %u (first at ftpctest.goc line %u)\n",
	   st->FTS_checks, st->FTS_fails, st->FTS_failLine);
    CHECK(!st->FTS_fails);

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("ftpctest"));
    CHECK(!Find("ftpctest"));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
