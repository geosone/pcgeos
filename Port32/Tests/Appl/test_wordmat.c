/*
 * test_wordmat.c -- the Word Matcher (Appl/WordMat, the Breadbox word
 * finder on the library wmlib), started as the UI starts an application:
 * booted with the Motif specific UI on the host video driver, "[ui]
 * execOnStartup = wordmat".  The test driver wmtest (Geode/wmtest.goc), a
 * process of its own, does what a user does: enters words (the application
 * finds none and asks whether to add the word, the user says yes), searches
 * with question marks for the letters not known, picks a word in the list
 * and deletes it (the application asks, yes), renames another one; this
 * test looks at the words the list shows after every step, and at the
 * word list file the application keeps in the user data.
 *
 * APPS_SHOT=<file>: the screen (640x480) as a PPM once words are listed.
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
    X(color) X(spool) X(math) X(ansic) X(compress) X(wmtest) X(wordmat) \
    X(wmlib)
#define APPS_DECL(n) APPS_DECL_(n)
#define APPS_DECL_(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
APPS_EMBEDDED(APPS_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as wmtest.goc */
#define MAX_ITEMS	8
typedef struct {
    GeodeHandle	WMS_process;
    word	WMS_attached;
    word	WMS_checks, WMS_fails, WMS_failLine;
    word	WMS_failLines[32];
    word	WMS_vals[16];
    word	WMS_nItems;
    char	WMS_items[MAX_ITEMS][24];
    word	WMS_answered;
    word	WMS_sel;
    char	WMS_arg[24];
    char	WMS_text[24];
} WMState;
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

static WMState *st;
static void (*step)(word);
#define V(i)	(st->WMS_vals[i])
/* (polled: the step until the value it waits for is there) */
#define POLL(n, cond, tries) \
    do { int p_; for (p_ = 0; p_ < (tries); p_++) { TimerSleep(5); step(n); \
	if (cond) break; } } while (0)

/* the list shows exactly the words in the string (separated by spaces), in
 * any order */
static int ListIs(const char *words)
{
    char copy[100], *w, *save;
    int n = 0, i, ok = 1;

    strncpy(copy, words, sizeof(copy) - 1);
    copy[sizeof(copy) - 1] = 0;
    for (w = strtok_r(copy, " ", &save); w; w = strtok_r(NULL, " ", &save)) {
	int found = 0;

	n++;
	for (i = 0; i < st->WMS_nItems && i < MAX_ITEMS; i++)
	    if (!strcmp(st->WMS_items[i], w))
		found = 1;
	if (!found)
	    ok = 0;
    }
    return ok && st->WMS_nItems == n;
}

static void PrintList(const char *what)
{
    int i;

    printf("%s: %u words:", what, st->WMS_nItems);
    for (i = 0; i < st->WMS_nItems && i < MAX_ITEMS; i++)
	printf(" %s", st->WMS_items[i]);
    printf("\n");
}

/* a word entered that is not there: the application asks, the user says
 * yes, the word is added and found */
static void AddWord(const char *w)
{
    strcpy(st->WMS_arg, w);
    step(2);
    POLL(3, V(0), 800);
    printf("  %s: asked and answered %u\n", w, V(0));
    CHECK(V(0));
    POLL(4, V(0) == 1, 800);
    PrintList(w);
    CHECK(ListIs(w));
}

static void Search(const char *w)
{
    strcpy(st->WMS_arg, w);
    step(2);
    POLL(4, V(0) >= 1, 800);
}

/* the TCP/IP domain is not needed here: just the UI */
int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = " "wordmat" "\r\n"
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
	"[spool]\r\nhostPrinters = false\r\n";
    GeodeLoadError e;
    char *slash;
    GeodeHandle app, drv;
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    char name[GEODE_NAME_SIZE + 1];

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
	strcpy(slash + 1, "ATwordma");
    } else
	strcpy(top, "ATwordma");
    RemoveTree(top);
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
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
    /* where the word list is kept ("WM Words", made by the application) */
    Put("USERDATA/Word Matcher", NULL, 0);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("geos.ini", ini, sizeof(ini) - 1);
#define APPS_REG(n) APPS_REG_(n)
#define APPS_REG_(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    APPS_EMBEDDED(APPS_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    CHECK(SysGetInfo(SGIT_UI_PROCESS) != 0);
    snprintf(name, sizeof(name), "%-8s", "wordmat");
    WAIT_FOR(Find(name));
    app = Find(name);
    printf("%s: %s\n", name, app ? "loaded" : "NOT LOADED");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("wmtest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->WMS_attached);

    POLL(1, V(0), 400);
    printf("window up: %u\n", V(0));
    CHECK(V(0));

    /* words that are not there: each is asked about and added */
    AddWord("APPLE");
    AddWord("APPLY");
    AddWord("AMPLE");
    AddWord("MAPLE");

    /* a word that is there: found, no question */
    Search("MAPLE");
    PrintList("MAPLE again");
    CHECK(ListIs("MAPLE"));

    /* question marks for the letters not known */
    Search("AP?L?");
    PrintList("AP?L?");
    CHECK(ListIs("APPLE APPLY"));
    Search("?MPLE");
    PrintList("?MPLE");
    CHECK(ListIs("AMPLE"));
    Search("A????");
    PrintList("A????");
    CHECK(ListIs("APPLE APPLY AMPLE"));
    Shot();

    /* a word picked in the list and deleted */
    Search("AP?L?");
    CHECK(ListIs("APPLE APPLY"));
    {
	int which = !strcmp(st->WMS_items[0], "APPLE") ? 0 : 1;
	char gone[24], left[24];

	strcpy(gone, st->WMS_items[which]);
	strcpy(left, st->WMS_items[1 - which]);
	st->WMS_sel = (word) which;
	step(5);
	POLL(6, V(0) && V(1), 400);
	printf("%s picked: delete enabled %u, rename enabled %u\n", gone,
	       V(0), V(1));
	CHECK(V(0) && V(1));
	step(7);
	POLL(3, V(0), 800);
	printf("delete asked and answered: %u\n", V(0));
	CHECK(V(0));
	POLL(4, V(0) == 1, 800);
	PrintList("after the delete");
	CHECK(ListIs(left));

	/* the word that is left: picked, renamed (as long as before) */
	st->WMS_sel = 0;
	step(5);
	POLL(6, V(0) && V(1), 400);
	step(8);
	POLL(9, V(0), 400);
	printf("rename dialog up %u with \"%s\"\n", V(0), st->WMS_text);
	CHECK(V(0) && !strcmp(st->WMS_text, left));
	strcpy(st->WMS_arg, "ANGLE");
	step(10);
	TimerSleep(40);
	step(4);
	PrintList("after the rename");
	CHECK(ListIs("ANGLE"));

	/* the old words are gone, the new one is there */
	/* (none: the application says so, the user answers) */
	strcpy(st->WMS_arg, "APP??");
	step(2);
	POLL(3, V(0), 800);
	printf("no word fits APP??: told and answered %u\n", V(0));
	CHECK(V(0));
	Search("?NGLE");
	PrintList("?NGLE");
	CHECK(ListIs("ANGLE"));
    }

    /* quit; the word list is in the user data */
    step(30);
    WAIT_FOR(!Find(name));
    printf("quit: gone %u\n", !Find(name));
    CHECK(!Find(name));
    {
	char path[300];
	ghal_dir *dir;
	ghal_fs_info info;
	char fname[260];
	int found = 0;

	snprintf(path, sizeof(path), "%s%cUSERDATA%cWord Matcher", top, sep,
		 sep);
	if (ghal_fs_opendir(path, &dir) == GHAL_OK) {
	    while (ghal_fs_readdir(dir, fname, sizeof(fname), &info) ==
		   GHAL_OK)
		if (fname[0] != '.' && info.size > 0) {
		    printf("word list file: %s, %lu bytes\n", fname,
			   (unsigned long) info.size);
		    found = 1;
		}
	    ghal_fs_closedir(dir);
	}
	CHECK(found);
    }

    printf("geode checks: %u, failed %u (first at wmtest.goc line %u)\n",
	   st->WMS_checks, st->WMS_fails, st->WMS_failLine);
    CHECK(!st->WMS_fails);

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("wmtest  "));
    CHECK(!Find("wmtest  "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
