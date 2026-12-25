/*
 * test_slides.c -- the Slide Show (Appl/Slides), started as the UI
 * starts an application (as test_geowrite.c GeoWrite): booted with the
 * Motif specific UI on the host video driver, "[ui] execOnStartup =
 * slides".  The test driver sltest (Geode/sltest.goc), a process of its
 * own, puts a graphics string (a red rectangle) and text on the clipboard
 * and sends the Slide Show's objects what the user would: paste, paste at
 * end, the show started (dark blue background, the window over the whole
 * screen: the pixels are read back), the keys of the show through the
 * input manager (space, arrows, Escape), the transitions, then the
 * Scrapbook's steps: a slide renamed, deleted, the document saved, closed
 * and opened again, quit.
 *
 * SLIDES_SHOT=<file with %d>: the screen (640x480) as a PPM at the
 * steps of SLIDES_SHOT_AT (several separated by commas, "all": every
 * step that has a shot).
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

#define SL_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(impex) X(ansic) X(saver) X(slides) X(sltest) \
    X(compress) X(convert)
#define SL_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
SL_EMBEDDED(SL_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as sltest.goc */
typedef struct {
    GeodeHandle	SLTS_process;
    word	SLTS_attached;
    word	SLTS_checks, SLTS_fails, SLTS_failLine;
    word	SLTS_failLines[32];
    word	SLTS_vals[16];
    char	SLTS_text[64];
} SLTState;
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
    const char *f = getenv("SLIDES_SHOT"), *at = getenv("SLIDES_SHOT_AT");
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

/* the screen's pixel as 0xRRGGBB */
static unsigned long Pixel(int x, int y)
{
    return ghal_display_read_back(x, y) & 0xffffff;
}
#define PR(p)	(((p) >> 16) & 0xff)
#define PG(p)	(((p) >> 8) & 0xff)
#define PB(p)	((p) & 0xff)
/* red (the slide's rectangle), dark blue (the show's background) */
static int IsRed(unsigned long p)
{
    return PR(p) >= 0xc0 && PG(p) <= 0x40 && PB(p) <= 0x40;
}
static int IsBlue(unsigned long p)
{
    return PB(p) >= 0x60 && PR(p) <= 0x40 && PG(p) <= 0x40;
}
static int IsNotBlue(unsigned long p)
{
    return !IsBlue(p);
}

/* the picture of a slide or a transition is drawn some time after the page
 * text changed (slowly on a loaded or emulated machine): wait for the pixel,
 * the checks stay */
static void WaitPixel(int x, int y, int (*pred)(unsigned long))
{
    int i;

    for (i = 0; i < 500 && !pred(Pixel(x, y)); i++)
	TimerSleep(10);
}

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = slides\r\n"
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
    SLTState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    int i;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
#ifdef __linux__
    /* a screen of 640x480 whatever the X server's size (as the DOS
     * reference shots): a window, not the whole screen */
    setenv("GEOS_DISPLAY", "window", 1);
#endif
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "SLTOP");
    } else
	strcpy(top, "SLTOP");
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
    }
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    /* the Scrapbook's noload library, loaded from SP_SYSTEM: the 1.X
     * document converter; compress (help files) */
    Put("SYSTEM/compress.geo", compress_geode, compress_geode_size);
    Put("SYSTEM/convert.geo", convert_geode, convert_geode_size);
    /* the spooler, loaded by the UI as an application from SP_SYSTEM */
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
#define SL_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    SL_EMBEDDED(SL_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("slides  "));
    app = Find("slides  ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("sltest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->SLTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->SLTS_vals[i])

    /* 1. up: the primary, the default document (new, no slides) */
    POLL(1, V(2) && V(1) == 1 && V(5));
    printf("up: app state %#x, documents %u, primary %u, slides %u, "
	   "number \"%s\"\n", V(0), V(1), V(2), V(3), st->SLTS_text);
    CHECK(V(2) && V(1) == 1 && V(3) == 0 && V(5));
    Shot(1);
    /* 2. the threads, the triggers off, no show */
    step(2);
    printf("threads: cut %u, copy %u, show window %u\n", V(0), V(1), V(2));
    /* 3.-4. the picture on the clipboard: paste on */
    step(3);
    POLL(4, V(0) && V(1));
    printf("clipboard: paste %u, paste at end %u\n", V(0), V(1));
    CHECK(V(0) && V(1));
    /* 5.-6. Paste: the first slide, three words an entry */
    step(5);
    POLL(6, V(0) == 1 && V(4));
    printf("paste: slides %u, formats %u, name %u, \"Page 1 of 1\" %u, map "
	   "block of 2 + 6 bytes %u, extra words zero %u\n", V(0), V(1), V(2),
	   V(4), V(5), V(6));
    CHECK(V(0) == 1 && V(1) == 1 && V(2) && V(4) && V(5) && V(6));
    Shot(6);
    /* 7.-8. Paste at End: the text, two slides */
    step(7);
    POLL(8, V(0) == 2 && V(2));
    printf("paste at end: slides %u, \"Page 1 of 2\" %u, next %u, map "
	   "block of 2 + 12 bytes %u\n", V(0), V(2), V(3), V(4));
    CHECK(V(0) == 2 && V(2) && V(3) && V(4));
    /* 9.-10. the background dark blue, Start Slide Show: the window */
    step(9);
    POLL(10, V(0));
    printf("show: window %u, 640 x 480 %u, \"Page 1 of 2\" %u\n", V(0),
	   V(1), V(3));
    CHECK(V(0) && V(1) && V(3));
    TimerSleep(60);
    WaitPixel(50, 30, IsRed);
    {
	unsigned long red = Pixel(50, 30), back = Pixel(300, 300);

	printf("show: slide pixel %06lx, background pixel %06lx, right edge %06lx, "
	       "beside the slide %06lx\n", red, back, Pixel(630, 100),
	       Pixel(150, 20));
	CHECK(IsRed(red) && IsBlue(back) && IsBlue(Pixel(630, 100)) &&
	      IsBlue(Pixel(150, 20)));
    }
    Shot(10);
    /* 11. a second start: the same window */
    step(11);
    printf("second start: same window %u\n", V(1));
    CHECK(V(1));
    /* 12.-13. the space bar: the second slide (text, nothing drawn) */
    step(12);
    POLL(13, V(1));
    printf("space: \"Page 2 of 2\" %u, window %u\n", V(1), V(2));
    CHECK(V(1) && V(2));
    TimerSleep(60);
    WaitPixel(50, 30, IsBlue);
    {
	unsigned long a = Pixel(50, 30), b = Pixel(300, 300);

	printf("space: pixels %06lx, %06lx\n", a, b);
	CHECK(IsBlue(a) && IsBlue(b));
    }
    Shot(13);
    /* 14.-15. the left arrow: the first slide again */
    step(14);
    POLL(15, V(1));
    printf("left: \"Page 1 of 2\" %u\n", V(1));
    CHECK(V(1));
    TimerSleep(60);
    WaitPixel(50, 30, IsRed);
    {
	unsigned long a = Pixel(50, 30);

	printf("left: pixel %06lx\n", a);
	CHECK(IsRed(a));
    }
    /* 16.-21. the transitions: corner wipe (next), edge wipe (previous),
     * fade (right arrow) */
    step(16);
    POLL(17, V(1) && V(2));
    printf("corner wipe: \"Page 2 of 2\" %u, transition set %u\n", V(1),
	   V(2));
    CHECK(V(1) && V(2));
    step(18);
    POLL(19, V(1));
    printf("edge wipe: \"Page 1 of 2\" %u\n", V(1));
    CHECK(V(1));
    step(20);
    POLL(21, V(1));
    printf("fade: \"Page 2 of 2\" %u\n", V(1));
    CHECK(V(1));
    /* 22.-23. clear, left arrow: the first slide, the picture drawn */
    step(22);
    POLL(23, V(1));
    printf("clear: \"Page 1 of 2\" %u\n", V(1));
    CHECK(V(1));
    TimerSleep(60);
    WaitPixel(50, 30, IsRed);
    {
	unsigned long a = Pixel(50, 30), b = Pixel(300, 300);

	printf("after the transitions: pixels %06lx, %06lx\n", a, b);
	CHECK(IsRed(a) && IsBlue(b));
    }
    Shot(23);
    /* 24.-26. Escape: the show ends; the space bar is no slide change
     * any more */
    step(24);
    POLL(25, V(0));
    printf("escape: window gone %u\n", V(0));
    CHECK(V(0));
    TimerSleep(60);
    WaitPixel(300, 300, IsNotBlue);
    {
	unsigned long b = Pixel(300, 300);

	printf("escape: background pixel %06lx\n", b);
	CHECK(!IsBlue(b));
    }
    step(26);
    printf("space after the show: \"Page 1 of 2\" %u\n", V(1));
    CHECK(V(1));
    /* 27.-30. the show once more, ended by the down arrow */
    step(27);
    POLL(28, V(0));
    CHECK(V(0));
    step(29);
    POLL(30, V(0));
    printf("down: window gone %u\n", V(0));
    CHECK(V(0));
    /* 41.-48. the background green through the color selector (the
     * control of the dialog, it applies to the show), a show; the mouse:
     * left next, right previous, both buttons end the show */
    step(41);
    printf("color selector: color applied %u\n", V(0));
    CHECK(V(0));
    POLL(42, V(0) && V(2));
    printf("show 2: window %u, \"Page 1 of 2\" %u\n", V(0), V(2));
    CHECK(V(0) && V(2));
    TimerSleep(60);
    {
	unsigned long a = Pixel(50, 30), b = Pixel(300, 300);

	printf("show 2: slide pixel %06lx, background pixel %06lx\n", a, b);
	CHECK(IsRed(a) && PG(b) >= 0x90 && PR(b) <= 0x40 && PB(b) <= 0x40);
    }
    step(43);
    printf("left button: processed %u\n", V(3));
    CHECK(V(3));
    POLL(44, V(0) && V(2));
    printf("left button: \"Page 2 of 2\" %u\n", V(2));
    CHECK(V(0) && V(2));
    step(45);
    printf("right button: processed %u\n", V(3));
    CHECK(V(3));
    POLL(46, V(0) && V(2));
    printf("right button: \"Page 1 of 2\" %u\n", V(2));
    CHECK(V(0) && V(2));
    step(47);
    printf("both buttons: processed %u\n", V(3));
    CHECK(V(3));
    POLL(48, V(0));
    printf("both buttons: window gone %u\n", V(0));
    CHECK(V(0));
    /* 31.-33. next, the name typed anew, previous: the name kept */
    step(31);
    step(32);
    POLL(33, V(0) && V(2));
    printf("rename: name saved %u, first shown %u\n", V(0), V(2));
    CHECK(V(0) && V(2));
    /* 34.-35. Delete: one slide left, the second */
    step(34);
    POLL(35, V(0) == 1 && V(2));
    printf("delete: slides %u, text %u, \"Page 1 of 1\" %u, next %u\n",
	   V(0), V(2), V(4), V(5));
    CHECK(V(0) == 1 && V(2) && V(4) && !V(5));
    /* 36. saved and closed */
    step(36);
    printf("save and close: saved %u, attrs %#x, close %u, documents %u\n",
	   V(0), V(1), V(2), V(3));
    /* 37.-38. opened again */
    step(37);
    POLL(38, V(0) == 1 && V(2));
    printf("reopen: slides %u, text %u, name %u\n", V(0), V(2), V(3));
    CHECK(V(0) == 1 && V(2) && V(3));
    Shot(38);
    /* 40. quit (File > Exit): the Slide Show goes */
    step(40);
    WAIT_FOR(!Find("slides  "));
    printf("quit: Slide Show gone %u\n", !Find("slides  "));
    CHECK(!Find("slides  "));

    printf("geode checks: %u, failed %u (first at sltest.goc line %u)\n",
	   st->SLTS_checks, st->SLTS_fails, st->SLTS_failLine);
    for (i = 0; i < st->SLTS_fails && i < 32; i++)
	printf("  failed: sltest.goc line %u\n", st->SLTS_failLines[i]);
    CHECK(!st->SLTS_fails);

    /* the driver goes; the Scrapbook was the last application: the UI
     * shuts down by itself */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("sltest  "));
    CHECK(!Find("sltest  "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
