/*
 * test_newsread.c -- the News Reader (Appl/Breadbox/NewsRead) against an
 * NNTP server, started as the UI starts an application: booted with the
 * Motif specific UI on the host video driver, "[ui] execOnStartup =
 * newsread", the TCP/IP domain over the test link driver, the news server
 * (127.0.0.1:1119) and the user's name and address in the "[newsreader]"
 * category of geos.ini.  The test driver newstest (Geode/newstest.goc), a
 * process of its own with a small NNTP server (the reader connects to it
 * over the loopback), does what a user does: fetches the list of newsgroups,
 * subscribes groups, fetches the headers of a group (XOVER; and HEAD for a
 * group of a server without XOVER), reads an article and posts one.  This
 * test looks at what the server saw and at what the reader shows.
 *
 * APPS_SHOT=<file>: the screen (640x480) as a PPM once the groups are in.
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
    X(color) X(spool) X(math) X(ansic) X(compress) X(newstest) X(newsread) \
    X(socket) X(netutils) X(tcpip) X(lnkdrv) X(resolver) X(accpnt) \
    X(config) X(extui) X(inetmsg) X(parentc) X(idialc) X(spell)
#define APPS_DECL(n) APPS_DECL_(n)
#define APPS_DECL_(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
APPS_EMBEDDED(APPS_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as newstest.goc */
#define POST_MAX 700
typedef struct {
    GeodeHandle	NTS_process;
    word	NTS_attached;
    word	NTS_checks, NTS_fails, NTS_failLine;
    word	NTS_failLines[32];
    word	NTS_vals[16];
    char	NTS_text[600];
    char	NTS_arg[80];
    word	NTS_connections;
    word	NTS_serverDone;
    char	NTS_verbs[500];
    word	NTS_nList, NTS_nGroup, NTS_nXover, NTS_nHead, NTS_nBody;
    word	NTS_nPost, NTS_nQuit;
    char	NTS_post[POST_MAX];
    word	NTS_postSize;
    word	NTS_mode;
} NWTState;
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

static GeodeHandle Find(const char *name)
{
    return GeodeFind(name, GEODE_NAME_SIZE, 0, 0);
}

static void Shot(void)
{
    const char *base = getenv("APPS_SHOT");
    static int n;
    char f1[300];
    const char *f = f1;
    FILE *o;
    int x, y, w = 640, h = 480;

    if (!base)
	return;
    snprintf(f1, sizeof f1, "%s.%d", base, ++n);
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
    "[accessPoint0001]\r\nname = Test\r\nphone = 5551234\r\n" \
    "[newsreader]\r\nserver = 127.0.0.1:1119\r\nrealname = Test User\r\n" \
    "emailaddress = tester@example.org\r\norganization = Test Org\r\n"

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = " "newsread" "\r\n"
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
    NWTState *st;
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
	strcpy(slash + 1, "ATnews");
    } else
	strcpy(top, "ATnews");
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
    Put("PRIVDATA/WASTE", NULL, 0);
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
    snprintf(name, sizeof(name), "%-8s", "newsread");
    WAIT_FOR(Find(name));
    app = Find(name);
    printf("%s: %s\n", name, app ? "loaded" : "NOT LOADED");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("newstest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->NTS_attached);

#define V(i)	(st->NTS_vals[i])
    /* (polled: the step until the value it waits for is there) */
#define POLL(n, cond, tries) \
    for (i = 0; i < (tries); i++) { TimerSleep(5); step(n); if (cond) break; }

    step(1);
    CHECK(V(0));
    POLL(2, V(0), 400);
    printf("window up: %u\n", V(0));
    CHECK(V(0));
    Shot();

    /* "Add a Newsgroup": the dialog, "Update List" fetches the groups */
    step(3);
    POLL(4, V(0), 600);
    printf("add dialog up: %u\n", V(0));
    CHECK(V(0));
    step(5);
    POLL(6, V(0) && V(1) == 4 && V(2), 800);
    printf("group list: server saw LIST %u, list shows %u groups\n", V(0),
	   V(1));
    CHECK(V(0) == 1 && V(1) == 4);
    CHECK(!strcmp(st->NTS_verbs, "LIST|"));

    /* the groups subscribed one by one in the dialog (the reader fetches
     * the headers of a group when it is subscribed): test.gamma is empty,
     * test.beta is on a server without XOVER (HEAD for each article),
     * test.alpha with XOVER */
    strcpy(st->NTS_arg, "test.gamma");
    step(7);
    POLL(8, V(0) == 1 && st->NTS_nGroup == 1, 400);
    printf("gamma: groups %u, article rows %u\n", V(0), V(1));
    CHECK(V(0) == 1 && V(1) == 0);
    /* the reader says so (a box, answered) */
    POLL(13, V(0), 400);
    printf("box: %u (%s)\n", V(0), st->NTS_text);
    CHECK(V(0) == 1 && !strcmp(st->NTS_text, "No news in this group."));
    TimerSleep(30);

    strcpy(st->NTS_arg, "test.beta");
    step(7);
    POLL(8, V(0) == 2 && V(3) == 2 && V(1) == 2, 600);
    printf("beta: groups %u, article rows %u, XOVER %u, HEAD %u\n", V(0),
	   V(1), V(2), V(3));
    CHECK(V(0) == 2 && V(1) == 2 && V(3) == 2);

    strcpy(st->NTS_arg, "test.alpha");
    step(7);
    POLL(8, V(0) == 3 && V(2) == 2 && V(1) == 3, 600);
    printf("alpha: groups %u, article rows %u, XOVER %u, HEAD %u\n", V(0),
	   V(1), V(2), V(3));
    CHECK(V(0) == 3 && V(1) == 3 && V(2) == 2 && V(3) == 2);
    TimerSleep(60);
    printf("server saw: %s\n", st->NTS_verbs);
    CHECK(!strcmp(st->NTS_verbs, "LIST|GROUP test.gamma|GROUP test.beta|"
		  "XOVER 1-2|HEAD 1|HEAD 2|GROUP test.alpha|XOVER 1-3|"));
    Shot();

    /* close the dialog, read the first article (the body is fetched with BODY) */
    step(9);
    POLL(10, V(0), 200);
    step(11);
    POLL(111, V(0), 200);
    printf("Read enabled: %u\n", V(0));
    CHECK(V(0));
    step(112);
    POLL(113, V(0), 400);
    printf("question: %u (%s)\n", V(0), st->NTS_text);
    CHECK(V(0));
    POLL(12, V(0) == 1 && V(1), 600);
    printf("read: BODY %u, text shown %u\n", V(0), V(1));
    CHECK(V(0) == 1 && V(1));
    Shot();

    /* write a post (a line starting with a dot is sent doubled) */
    step(14);
    POLL(15, V(0), 400);
    Shot();
    printf("post window up: %u, groups line \"%s\"\n", V(0), st->NTS_text);
    CHECK(V(0));
    step(16);
    POLL(17, V(0) == 1 && V(1), 600);
    printf("post: server saw %u POST, %u bytes, box up %u\n", V(0), V(1), V(2));
    CHECK(V(0) == 1 && V(1));
    printf("post text:\n%s\n", st->NTS_post);
    CHECK(strstr(st->NTS_post, "From: Test User <tester@example.org>\n"));
    CHECK(strstr(st->NTS_post, "Newsgroups: test.alpha\n"));
    CHECK(strstr(st->NTS_post, "Subject: A test post\n"));
    CHECK(strstr(st->NTS_post, "Organization: Test Org\n"));
    CHECK(strstr(st->NTS_post, "Message-ID: <"));
    CHECK(strstr(st->NTS_post, "Test Org\n\nFirst line of the post.\n"));
    CHECK(strstr(st->NTS_post, "post.\n.dotted second line\n"));
    /* (the closing NUL of the text goes out with the last block, as in the
     * 16-bit code: HAL_COUNT of the block is sent, not the count less one) */
    CHECK(strstr(st->NTS_post, "line\nLast line.") && !st->NTS_post[V(1) - 2]);
    TimerSleep(40);
    Shot();

    /* quit */
    step(20);
    WAIT_FOR(!Find(name));
    printf("quit: gone %u\n", !Find(name));
    CHECK(!Find(name));
    step(21);
    WAIT_FOR(st->NTS_serverDone);
    CHECK(st->NTS_serverDone);

    printf("geode checks: %u, failed %u (first at newstest.goc line %u)\n",
	   st->NTS_checks, st->NTS_fails, st->NTS_failLine);
    CHECK(!st->NTS_fails);

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("newstest"));
    CHECK(!Find("newstest"));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
