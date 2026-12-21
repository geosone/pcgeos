/*
 * test_bbxbrow.c -- WebMagick (Appl/Breadbox/BbxBrow, the Breadbox web
 * browser), started as the UI starts an application: booted with the Motif
 * specific UI on the host video driver, "[ui] execOnStartup = bbxbrow",
 * the TCP/IP domain over the test link driver, the HTTP URL driver
 * (wmg3http) in SYSTEM/www where the browser looks for its URL drivers.
 * The test driver bbxtest (Geode/bbxtest.goc), a process of its own with a
 * small HTTP server (the browser fetches from it over the loopback), types
 * an address the way the user does and enters it, and looks at what the
 * server saw and what the browser shows (the window title, the address
 * line): a page, a link followed, back and forward, the page again.
 *
 * APPS_SHOT=<file>: the screen (640x480) as a PPM once the page is shown.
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
    X(color) X(spool) X(math) X(ansic) X(compress) X(bbxtest) X(bbxbrow) \
    X(socket) X(netutils) X(tcpip) X(lnkdrv) X(resolver) X(accpnt) \
    X(config) X(extgraph) X(html4par) X(ibms) X(cookies) X(parentc) \
    X(idialc) X(sound) X(stream) X(wav) X(mailhub) X(ssl) X(wmg3http)
#define APPS_DECL(n) APPS_DECL_(n)
#define APPS_DECL_(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
APPS_EMBEDDED(APPS_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

#define STR_(x) #x
#define STR(x) STR_(x)

/* as bbxtest.goc */
#define MAX_REQ 24
typedef struct {
    GeodeHandle	BBS_process;
    word	BBS_attached;
    word	BBS_checks, BBS_fails, BBS_failLine;
    word	BBS_failLines[32];
    word	BBS_vals[16];
    char	BBS_text[400];
    char	BBS_title[100];
    word	BBS_connections;
    word	BBS_requests;
    char	BBS_req[MAX_REQ][60];
    word	BBS_serverDone;
    word	BBS_cond[MAX_REQ];
} BBState;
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

/* the browser with nothing to load (its stop item not enabled), twice
 * in a row */
#define IDLE() \
    do { int k_; for (k_ = 0; k_ < 400; k_++) { TimerSleep(5); step(24); \
	if (V(0)) { TimerSleep(10); step(24); if (V(0)) break; } } } while (0)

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
    /* (the browser wants an active access point with a phone number) */ \
    "[accpnt]\r\nactive1 = 1\r\n" \
    "[accessPoint0001]\r\nname = Test\r\nphone = 5551234\r\n" \
    /* (the URL drivers of the browser: its list in the ini file) */ \
    "[HTMLView]\r\nurlDrivers = {\r\nwmg3http.geo,HTTP\r\n}\r\n"

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = " "bbxbrow" "\r\n"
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
    BBState *st;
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
	strcpy(slash + 1, "ATbbxbro");
    } else
	strcpy(top, "ATbbxbro");
    RemoveTree(top);
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
    }
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/SOCKET", NULL, 0);	/* where the socket library loads drivers from */
    Put("SYSTEM/www", NULL, 0);		/* where the browser looks for URL drivers */
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/compress.geo", compress_geode, compress_geode_size);
    Put("SYSTEM/spool.geo", spool_geode, spool_geode_size);
    Put("SYSTEM/www/wmg3http.geo", wmg3http_geode, wmg3http_geode_size);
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
#define APPS_REG(n) APPS_REG_(n)
#define APPS_REG_(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    APPS_EMBEDDED(APPS_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    CHECK(SysGetInfo(SGIT_UI_PROCESS) != 0);
    snprintf(name, sizeof(name), "%-8s", "bbxbrow");
    WAIT_FOR(Find(name));
    app = Find(name);
    printf("%s: %s\n", name, app ? "loaded" : "NOT LOADED");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("bbxtest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->BBS_attached);

#define V(i)	(st->BBS_vals[i])
    /* (polled: the step until the value it waits for is there) */
#define POLL(n, cond, tries) \
    for (i = 0; i < (tries); i++) { TimerSleep(5); step(n); if (cond) break; }

    step(1);
    printf("server started: %u\n", V(0));
    CHECK(V(0));

    /* the window and the address line on the screen */
    POLL(2, V(0), 400);
    printf("window and address line up: %u\n", V(0));
    CHECK(V(0));

    /* the first page */
    step(3);
    POLL(4, V(0) && V(1), 600);
    printf("GETs of /index.html %u, title ok %u, address ok %u (%s / %s)\n",
	   V(0), V(1), V(2), st->BBS_title, st->BBS_text);
    CHECK(V(0) == 1 && V(1) && V(2));
    Shot();

    /* the second page, typed */
    IDLE();
    step(5);
    POLL(6, V(0) && V(1), 600);
    printf("page 2: GETs %u, title ok %u, address ok %u, requests %u\n",
	   V(0), V(1), V(2), V(3));
    CHECK(V(0) == 1 && V(1) && V(2));

    /* back */
    IDLE();
    step(7);
    POLL(8, V(0) && V(1), 600);
    printf("back: title ok %u, address ok %u, requests %u, GETs of "
	   "index %u\n", V(0), V(1), V(2), V(3));
    CHECK(V(0) && V(1));

    /* forward */
    IDLE();
    step(9);
    POLL(10, V(0) && V(1), 600);
    printf("forward: title ok %u, address ok %u, requests %u, GETs of "
	   "page2 %u\n", V(0), V(1), V(2), V(3));
    CHECK(V(0) && V(1));

    /* reload */
    IDLE();
    step(11);
    POLL(12, V(0) && V(1), 600);
    printf("reload: one more request %u, title ok %u, requests %u\n",
	   V(0), V(1), V(2));
    CHECK(V(0) && V(1));
    IDLE();
    step(12);
    printf("reload settled: requests %u\n", V(2));

    /* a page that is not there */
    IDLE();
    step(13);
    POLL(14, V(0), 600);
    IDLE();
    step(14);
    printf("missing page: GETs %u, window up %u (%s / %s)\n", V(0), V(1),
	   st->BBS_title, st->BBS_text);
    CHECK(V(0) == 1 && V(1) && V(2));
    CHECK(!st->BBS_cond[0] && !st->BBS_cond[1]);	/* first loads: unconditional */
    CHECK(st->BBS_cond[2] && st->BBS_cond[3]);	/* back, forward: revalidated, 304 */
    CHECK(!st->BBS_cond[5]);
    {
	word k;

	for (k = 0; k < st->BBS_requests && k < MAX_REQ; k++)
	    printf("  request %u: %s%s\n", k, st->BBS_req[k],
		   st->BBS_cond[k] ? " (conditional)" : "");
    }

    /* a file that is no page */
    IDLE();
    step(15);
    POLL(16, V(0), 600);
    IDLE();
    step(16);
    printf("file: GETs %u, download dialog %u, progress dialog %u, window %u\n",
	   V(0), V(1), V(2), V(3));
    CHECK(V(0) == 1 && V(1));

    /* save it: the file lands in the documents, the bytes the server sent */
    step(17);
    printf("name offered: \"%s\"\n", st->BBS_text);
    POLL(18, V(0), 600);
    printf("dialog gone: %u\n", V(0));
    CHECK(V(0));
    {
	char path[300], name[260];
	ghal_dir *dir;
	ghal_fs_info info;
	int found = 0;

	for (i = 0; i < 400 && !found; i++) {
	    snprintf(path, sizeof(path), "%s%cDOCUMENT", top, sep);
	    if (ghal_fs_opendir(path, &dir) == GHAL_OK) {
		while (ghal_fs_readdir(dir, name, sizeof(name), &info) == GHAL_OK)
		    if (name[0] != '.' && !(info.attrs & GHAL_FS_ATTR_DIR)) {
			printf("saved: %s, %lu bytes\n", name,
			       (unsigned long) info.size);
			if (info.size == 3000)
			    found = 1;
		    }
		ghal_fs_closedir(dir);
	    }
	    if (!found)
		TimerSleep(5);
	}
	CHECK(found);
    }

    /* nobody listens there */
    IDLE();
    step(22);
    TimerSleep(40);
    IDLE();
    step(23);
    printf("unreachable: window up %u (%s / %s)\n", V(0), st->BBS_title,
	   st->BBS_text);
    CHECK(V(0));

    /* the error is not kept: a page loads again */
    IDLE();
    step(27);
    POLL(28, V(0), 600);
    printf("after the error: title ok %u, GETs of /index.html %u\n", V(0),
	   V(1));
    CHECK(V(0));

    /* a page with a meta refresh: the refresh is only carried out over a
     * connected link (CHECK_ISP, CheckConnected in the 16-bit source); the
     * test host has none, so the page stays and nothing more is requested */
    IDLE();
    step(29);
    POLL(30, V(0), 600);
    TimerSleep(300);
    step(30);
    printf("refresh: GETs of the page %u, page2 requested %u, title (%s)\n",
	   V(0), V(1), st->BBS_title);
    CHECK(V(0) == 1 && !V(1) && !V(2));

    /* a frameset: its frames are fetched (the refresh in the right frame is
     * held back the same way) and the set's title is the window title */
    IDLE();
    step(25);
    POLL(26, V(0) && V(1) && V(2), 600);
    TimerSleep(300);
    step(26);
    printf("frameset: GETs of the set %u, left %u, right %u, page2 %u, title "
	   "ok %u (%s), window %u\n", V(0), V(1), V(2), V(3), V(4),
	   st->BBS_title, V(5));
    CHECK(V(0) == 1 && V(1) == 1 && V(2) == 1);
    CHECK(!V(3));
    CHECK(V(4));
    CHECK(V(5));

    IDLE();
    /* quit */
    step(20);
    WAIT_FOR(!Find(name));
    printf("quit: gone %u\n", !Find(name));
    CHECK(!Find(name));
    step(21);
    WAIT_FOR(st->BBS_serverDone);
    CHECK(st->BBS_serverDone);

    printf("geode checks: %u, failed %u (first at bbxtest.goc line %u)\n",
	   st->BBS_checks, st->BBS_fails, st->BBS_failLine);
    CHECK(!st->BBS_fails);

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("bbxtest "));
    CHECK(!Find("bbxtest "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
