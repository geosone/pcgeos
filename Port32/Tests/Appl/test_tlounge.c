/*
 * test_tlounge.c -- the Teacher's Lounge (Appl/EduApps/TLounge, an IRC
 * client), started as the UI starts an application: booted with the Motif
 * specific UI on the host video driver, "[ui] execOnStartup = tlounge",
 * the TCP/IP domain over the test link driver.  The test driver irctest
 * (Geode/irctest.goc), a process of its own with a small IRC server (the
 * Lounge connects to it over the loopback), fills the connect box the way
 * the user does and answers it, and looks at what the server saw (USER,
 * NICK, the PONG to its PING, the JOIN) and what the Lounge shows (the
 * message of the day, the topic, the names, a message of another user), a
 * line typed and sent, and the Lounge quit (it says QUIT).
 *
 * APPS_SHOT=<file>: the screen (640x480) as a PPM once connected.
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
    X(color) X(spool) X(math) X(ansic) X(compress) X(irctest) X(tlounge) \
    X(socket) X(netutils) X(tcpip) X(lnkdrv) X(resolver) X(accpnt) \
    X(config)
#define APPS_DECL(n) APPS_DECL_(n)
#define APPS_DECL_(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
APPS_EMBEDDED(APPS_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

#define STR_(x) #x
#define STR(x) STR_(x)

/* as irctest.goc */
typedef struct {
    GeodeHandle	ITS_process;
    word	ITS_attached;
    word	ITS_checks, ITS_fails, ITS_failLine;
    word	ITS_failLines[32];
    word	ITS_vals[16];
    char	ITS_text[800];
    word	ITS_connections;
    word	ITS_gotUser, ITS_gotNick, ITS_gotJoin, ITS_gotPong;
    word	ITS_gotPrivmsg, ITS_gotQuit, ITS_serverDone;
    char	ITS_userLine[80], ITS_nickLine[80], ITS_joinLine[80];
    char	ITS_msgLine[200];
} ITState;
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

/* the TCP/IP domain, over the test link driver (the images' names) */
#define APP_INI_EXTRA "[socket]\r\ndomains = tcpip\r\ndriverCloseDelay = 1\r\n" \
    "[tcpip]\r\ndriver = tcpip\r\ndriverType = 0\r\nlink = lnkdrv\r\n"

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = " "tlounge" "\r\n"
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
    ITState *st;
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
	strcpy(slash + 1, "ATtlounge");
    } else
	strcpy(top, "ATtlounge");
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
    Put("geos.ini", ini, sizeof(ini) - 1);
#define APPS_REG(n) APPS_REG_(n)
#define APPS_REG_(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    APPS_EMBEDDED(APPS_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    CHECK(SysGetInfo(SGIT_UI_PROCESS) != 0);
    snprintf(name, sizeof(name), "%-8s", "tlounge");
    WAIT_FOR(Find(name));
    app = Find(name);
    printf("%s: %s\n", name, app ? "loaded" : "NOT LOADED");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("irctest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->ITS_attached);

#define V(i)	(st->ITS_vals[i])
    /* (polled: the step until the value it waits for is there) */
#define POLL(n, cond, tries) \
    for (i = 0; i < (tries); i++) { TimerSleep(5); step(n); if (cond) break; }

    step(1);
    printf("server started: %u\n", V(0));
    CHECK(V(0));

    /* the connect box: filled with the site, the nick and the channel,
     * answered */
    POLL(2, V(0), 300);
    printf("connect box up: %u, port as default: %u\n", V(0), V(1));
    CHECK(V(0) && V(1));

    /* connected: the server saw what the Lounge says at the start, the
     * Lounge shows the message of the day, the names and a message */
    POLL(3, V(4), 600);
    printf("connections %u, USER+NICK %u, PONG %u, JOIN %u, message shown %u, "
	   "motd shown %u\n", V(0), V(1), V(2), V(3), V(4), V(5));
    printf("  %s\n  %s\n  %s\n", st->ITS_userLine, st->ITS_nickLine,
	   st->ITS_joinLine);
    CHECK(V(0) == 1 && V(1) && V(2) && V(3) && V(4) && V(5));
    CHECK(strstr(st->ITS_userLine, "USER tester") != NULL);
    CHECK(!strcmp(st->ITS_nickLine, "NICK tester"));
    CHECK(strstr(st->ITS_joinLine, "#test") != NULL);
    Shot();
    step(4);
    printf("header has channel %u, topic %u, names %u\n", V(0), V(1), V(2));
    CHECK(V(0) && V(1) && V(2) >= 2);

    /* a line typed */
    step(5);
    POLL(6, V(0), 200);
    printf("PRIVMSG to the server %u, right text %u (%s)\n", V(0), V(1),
	   st->ITS_msgLine);
    CHECK(V(0) && V(1));

    /* quit: the Lounge says QUIT, the application goes, and the UI shuts
     * down */
    step(20);
    WAIT_FOR(!Find(name));
    WAIT_FOR(st->ITS_gotQuit);
    printf("quit: gone %u, the server saw QUIT %u\n", !Find(name),
	   st->ITS_gotQuit);
    CHECK(!Find(name));
    CHECK(st->ITS_gotQuit);
    step(21);
    WAIT_FOR(st->ITS_serverDone);
    CHECK(st->ITS_serverDone);

    printf("geode checks: %u, failed %u (first at irctest.goc line %u)\n",
	   st->ITS_checks, st->ITS_fails, st->ITS_failLine);
    CHECK(!st->ITS_fails);

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("irctest "));
    CHECK(!Find("irctest "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
