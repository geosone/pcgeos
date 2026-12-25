/*
 * test_ntaker.c -- Note Taker ("Contacts", Appl/Note Taker), started as the UI
 * starts an application (as test_scrapbook.c the Scrapbook): booted with
 * the Motif specific UI on the host video driver, "[ui] execOnStartup =
 * ntaker".  The test driver ntktest (Geode/ntktest.goc), a process of its
 * own, sends Note Taker's objects what the user would: two records typed and
 * saved with New, sorted, Previous and Next, View > Both, the records
 * exported and imported into a new document, saved, closed, opened
 * again, quit.
 *
 * NTAKER_SHOT=<file with %d>: the screen (640x480) as a PPM at the steps
 * of NTAKER_SHOT_AT (several separated by commas, "all": every step that
 * has a shot).
 *
 * "doc16" (app.ntaker.doc16): the same on an empty document the 16-bit
 * Note Taker wrote (Data/contacts16.000): read, the records added, saved
 * as the 16-bit format (dxref-cmp.sh DXREF_DOC shows them in the
 * original).
 *
 * NTAKER_DOC=<file>: that document (e.g. one the 16-bit Note Taker wrote)
 * opened instead of a new one; the records it has come before the
 * test's two.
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

#define NT_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(ntaker) X(ntktest)  \
    X(compress) X(pen)
#define NT_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
NT_EMBEDDED(NT_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as ntktest.goc */
typedef struct {
    GeodeHandle	NTKS_process;
    word	NTKS_attached;
    word	NTKS_checks, NTKS_fails, NTKS_failLine;
    word	NTKS_failLines[32];
    word	NTKS_vals[16];
    char	NTKS_text[64];
} NTKState;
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
 * runs share it): the documents, the state files */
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

/* NTAKER_DOC: a document (with its GEOS header, as a 16-bit GEOS
 * wrote it) as DOCUMENT\My Contacts, the default document Note Taker opens */

static GeodeHandle Find(const char *name)
{
    return GeodeFind(name, GEODE_NAME_SIZE, 0, 0);
}

static int ShotAt(const char *at, int step)
{
    if (!strcmp(at, "all"))
	return 1;
    while (*at) {
	if (atoi(at) == step)
	    return 1;
	while (*at && *at != ',')
	    at++;
	if (*at)
	    at++;
    }
    return 0;
}

static void Shot(int step)
{
    const char *f = getenv("NTAKER_SHOT"), *at = getenv("NTAKER_SHOT_AT");
    char name[400];
    FILE *o;
    int x, y, w = 640, h = 480;

    if (!f || (at && !ShotAt(at, step)))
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
	"execOnStartup = ntaker\r\n"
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
    GeodeHandle ui, app, drv;
    NTKState *st;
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
	strcpy(slash + 1, "NTTOP");
    } else
	strcpy(top, "NTTOP");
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
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    ClearDir("DOCUMENT");
    Put("geos.ini", ini, sizeof(ini) - 1);
#define NT_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    NT_EMBEDDED(NT_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("ntaker  "));
    app = Find("ntaker  ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("ntktest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->NTKS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->NTKS_vals[i])

    POLL(1, V(0) && V(1) == 1 && V(2));
    printf("up: primary %u, documents %u, file %u, notes %u\n", V(0), V(1),
	   V(2), V(3));
    CHECK(V(0) && V(1) == 1 && V(2) && V(3) == 1);
    Shot(1);
    step(2);
    POLL(3, V(0) == 2);
    printf("new: notes %u, type %u (text 2), pages %u, card object %u\n",
	   V(0), V(1), V(2), V(3));
    CHECK(V(0) == 2 && V(1) == 2 && V(2) == 1 && V(3));
    Shot(3);
    step(4);
    step(5);
    printf("saved %u, closed %u, documents left %u\n", V(0), V(1), V(2));
    CHECK(V(0) && V(1) == 0 && V(2) == 0);
    step(6);
    POLL(7, V(0) == 2 && V(1));
    printf("reopen: notes %u, card %u, text \"%s\"\n", V(0), V(1),
	   st->NTKS_text);
    CHECK(V(0) == 2 && V(1));
    {
	int first = V(3);

	step(8);
	step(9);
	printf("next card: text \"%s\", the typed one on a card %u\n",
	       st->NTKS_text, first || V(0));
	CHECK(first || V(0));
    }
    /* 10.-22. a topic, a card moved into it, down into it, search by the
     * keyword, delete */
    step(10);
    step(11);
    printf("topic: notes %u, topics %u, first child a topic %u\n", V(0), V(1), V(2));
    CHECK(V(0) == 2 && V(1) == 1 && V(2));
    step(12);
    step(13);
    step(14);
    step(15);
    printf("moved: head notes %u topics %u, the topic has %u, the note in it %u\n", V(0), V(1), V(2), V(3));
    CHECK(V(0) == 1 && V(1) == 1 && V(2) == 1 && V(3));
    step(16);
    step(17);
    printf("down: not the head folder %u, a folder %u\n", V(0), V(1));
    CHECK(V(0) && V(1));
    step(18);
    step(19);
    printf("search: found %u, closed %u\n", V(0), V(1));
    CHECK(V(0) && V(1));
    step(21);
    step(22);
    printf("delete: notes %u, topics %u\n", V(0), V(1));
    CHECK(V(0) == 1);
    step(23);
    CHECK(V(0));
    Shot(7);
    step(20);
    WAIT_FOR(!Find("ntaker  "));
    printf("quit: gone %u\n", !Find("ntaker  "));
    CHECK(!Find("ntaker  "));

    printf("geode checks: %u, failed %u (first at ntktest.goc line %u)\n",
	   st->NTKS_checks, st->NTKS_fails, st->NTKS_failLine);
    for (i = 0; i < st->NTKS_fails && i < 32; i++)
	printf("  failed: ntktest.goc line %u\n", st->NTKS_failLines[i]);
    CHECK(!st->NTKS_fails);

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("ntktest "));
    CHECK(!Find("ntktest "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
