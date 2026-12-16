/*
 * test_dump.c -- the Screen Dumper (Appl/Dump, dump.app), started as the
 * UI starts an application (as test_tedit.c the Text File Editor):
 * booted with the Motif specific UI on the host video driver (24-bit
 * RGB, 640x480), "[ui] execOnStartup = dump".  The test driver dmptest
 * (Geode/dmptest.goc), a process of its own, sends the dumper's objects
 * what the user would and the dump keys to the input manager, and reads
 * the state back (Port32/ABI.md 13ci): up; Print Screen to the
 * clipboard (a graphics string of the screen); GIF, JPEG and BMP picked,
 * the screen dumped by Print Screen and Ctrl-F10, a rectangle made on
 * the frozen screen and dumped by F6; the files' headers and sizes
 * checked here; quit.
 *
 * DUMP_SHOT=<file with %d>: the screen (640x480) as a PPM at the steps
 * of DUMP_SHOT_AT (several separated by commas, "all": every step that
 * has a shot).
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

#define _GNU_SOURCE		/* (setenv) */
#include "kernelC.h"
#include <initfile.h>
#include <sysstats.h>
#include <system.h>
#include "ghal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DM_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(extgraph) X(giflib) \
    X(ijgjpeg) X(dump) X(dmptest) X(compress)
#define DM_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
DM_EMBEDDED(DM_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as dmptest.goc */
typedef struct {
    GeodeHandle	DMTS_process;
    word	DMTS_attached;
    word	DMTS_checks, DMTS_fails, DMTS_failLine;
    word	DMTS_failLines[32];
    word	DMTS_vals[16];
} DMTState;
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
    const char *f = getenv("DUMP_SHOT"), *at = getenv("DUMP_SHOT_AT");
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

/* a file of the top read back (at most size bytes): its length */
static long Get(const char *rel, unsigned char *buf, size_t size)
{
    char path[300], *p;
    ghal_file *f;
    size_t done = 0;

    snprintf(path, sizeof(path), "%s%c%s", top, sep, rel);
    for (p = path; *p; p++)
	if (*p == '/')
	    *p = sep;
    if (ghal_fs_open(path, GHAL_FS_READ, &f) != GHAL_OK)
	return -1;
    ghal_fs_read(f, buf, size, &done);
    ghal_fs_close(f);
    return (long) done;
}

static unsigned W16(const unsigned char *p) { return p[0] | (p[1] << 8); }
static unsigned long W32(const unsigned char *p)
{
    return W16(p) | ((unsigned long) W16(p + 2) << 16);
}
static unsigned B16(const unsigned char *p) { return (p[0] << 8) | p[1]; }

/* a file of DOCUMENT: its length (-1: none), its start in dbuf */
static unsigned char dbuf[2000000];

static long Doc(const char *name)
{
    char rel[64];

    snprintf(rel, sizeof(rel), "DOCUMENT/%s", name);
    return Get(rel, dbuf, sizeof(dbuf));
}

/* the size of a baseline JPEG from its SOF0 */
static int JpegSize(long n, unsigned *w, unsigned *h)
{
    long i = 2;

    while (i + 9 < n && dbuf[i] == 0xff) {
	if (dbuf[i + 1] == 0xc0) {
	    *h = B16(dbuf + i + 5);
	    *w = B16(dbuf + i + 7);
	    return 1;
	}
	i += 2 + B16(dbuf + i + 2);
    }
    return 0;
}

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = dump\r\n"
	"[screen 0]\r\ndriver = hostvid\r\n"
	"device = Host Display: 640x480\r\n"
	"[input]\r\nkeyboardOnly = false\r\n"
	/* the features of the DOS reference (the ensemble target) */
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
    GeodeHandle ui, app, drv;
    DMTState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    long n;
    unsigned w = 0, h = 0;
    int i;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
#ifdef __linux__
    /* a screen of 640x480 whatever the X server's size: a window */
    setenv("GEOS_DISPLAY", "window", 1);
#endif
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "DMTOP");
    } else
	strcpy(top, "DMTOP");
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
#define DM_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    DM_EMBEDDED(DM_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("dump    "));
    app = Find("dump    ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("dmptest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->DMTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->DMTS_vals[i])
/* a dump file there and the dumper done with it */
#define DUMPED(name) \
    do { WAIT_FOR(Doc(name) > 0); TimerSleep(10); step(7); \
	n = Doc(name); } while (0)

    /* 1. up: the primary, the clipboard, the 24-bit formats on */
    POLL(1, V(0) && V(2));
    printf("up: primary %u, format %u, GIF/JPEG/BMP enabled %u, "
	   "number %u\n", V(0), V(1), V(2), V(3));
    CHECK(V(0) && V(1) == 0 && V(2) && V(3) == 0);
    Shot(1);

    /* 2.-3. Print Screen: the screen to the clipboard */
    step(2);
    POLL(3, V(0) == 1 && V(1) && V(2) == 640 && V(3) == 480 && V(4));
    printf("clipboard: formats %u, gstring %u, %ux%u, named %u\n", V(0),
	   V(1), V(2), V(3), V(4));
    CHECK(V(0) == 1 && V(1) && V(2) == 640 && V(3) == 480 && V(4));
    Shot(3);

    /* 4. GIF, Print Screen: DOCUMENT\dump00.gif of the screen */
    step(4);
    CHECK(V(0));
    DUMPED("dump00.gif");
    printf("gif: file UI enabled %u, %ld bytes, %.6s %ux%u, number %u\n",
	   V(0) ? 1 : 0, n, n > 6 ? (char *) dbuf : "-",
	   n > 10 ? W16(dbuf + 6) : 0, n > 10 ? W16(dbuf + 8) : 0, V(0));
    CHECK(n > 13 && !memcmp(dbuf, "GIF8", 4) && W16(dbuf + 6) == 640 &&
	  W16(dbuf + 8) == 480 && dbuf[n - 1] == 0);
    /* (giflib ends the image with its zero block, no trailer ';': as the
     * 16-bit dumps) */
    CHECK(V(0) == 1);

    /* 5. JPEG, Ctrl-F10: dump01.jpg */
    step(5);
    DUMPED("dump01.jpg");
    CHECK(n > 4 && JpegSize(n, &w, &h));
    printf("jpeg: %ld bytes, SOI %u, EOI %u, %ux%u, number %u\n", n,
	   n > 2 && dbuf[0] == 0xff && dbuf[1] == 0xd8,
	   n > 2 && dbuf[n - 2] == 0xff && dbuf[n - 1] == 0xd9, w, h, V(0));
    CHECK(dbuf[0] == 0xff && dbuf[1] == 0xd8 && dbuf[n - 2] == 0xff &&
	  dbuf[n - 1] == 0xd9 && w == 640 && h == 480 && V(0) == 2);

    /* 6. BMP, a rectangle of 19x19 on the frozen screen: dump02.bmp */
    step(6);
    DUMPED("dump02.bmp");
    printf("bmp: %ld bytes, %.2s, size %lu, offset %lu, %lux%lu, "
	   "%u bits, image %lu, number %u\n", n, n > 2 ? (char *) dbuf : "-",
	   n > 54 ? W32(dbuf + 2) : 0, n > 54 ? W32(dbuf + 10) : 0,
	   n > 54 ? W32(dbuf + 18) : 0, n > 54 ? W32(dbuf + 22) : 0,
	   n > 54 ? W16(dbuf + 28) : 0, n > 54 ? W32(dbuf + 34) : 0, V(0));
    CHECK(n == 54 + 60 * 19 && !memcmp(dbuf, "BM", 2) &&
	  W32(dbuf + 2) == (unsigned long) n && W32(dbuf + 10) == 54 &&
	  W32(dbuf + 14) == 40 && W32(dbuf + 18) == 19 &&
	  W32(dbuf + 22) == 19 && W16(dbuf + 26) == 1 &&
	  W16(dbuf + 28) == 24 && W32(dbuf + 34) == 60 * 19);
    CHECK(V(0) == 3);
    Shot(6);

    /* 20. quit: the dumper goes */
    step(20);
    WAIT_FOR(!Find("dump    "));
    printf("quit: dumper gone %u\n", !Find("dump    "));
    CHECK(!Find("dump    "));

    printf("geode checks: %u, failed %u (first at dmptest.goc line %u)\n",
	   st->DMTS_checks, st->DMTS_fails, st->DMTS_failLine);
    for (i = 0; i < st->DMTS_fails && i < 32; i++)
	printf("  failed: dmptest.goc line %u\n", st->DMTS_failLines[i]);
    CHECK(!st->DMTS_fails);

    /* the driver goes; the dumper was the last application: the UI
     * shuts down by itself */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("dmptest "));
    CHECK(!Find("dmptest "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
