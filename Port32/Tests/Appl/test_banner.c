/*
 * test_banner.c -- GeoBanner (Appl/Banner, banner.app), started as the
 * UI starts an application (as test_tedit.c the Text File Editor):
 * booted with the Motif specific UI on the host video driver, "[ui]
 * execOnStartup = banner".  The test driver bntest (Geode/bntest.goc), a
 * process of its own, sends the banner's objects what the user would and
 * reads their state back (Port32/ABI.md 13cj): up; a message typed, the
 * preview after the pause as wide as the text at the point size that
 * fills the paper; a thin border, a large shadow, the 3D effect, no
 * effect (each with room for it); bold; URW Sans; printed into a
 * gstring (pages of the paper's width, the preview's sizes back); quit.
 *
 * BANNER_SHOT=<file with %d>: the screen (640x480) as a PPM at the steps
 * of BANNER_SHOT_AT (several separated by commas, "all": every step that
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

#define BN_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(banner) X(bntest) X(compress) \
    X(truetype)
#define BN_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
BN_EMBEDDED(BN_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;
/* the banner's fonts, URW Roman (the default) and URW Sans, plain and
 * bold: the Nimbus TrueType fonts */
#define BN_FONTS(X) X(nromre) X(nrombo) X(nsansre) X(nsansbo)
#define BN_FONT_DECL(n) extern const unsigned char n##_ttf[]; \
    extern const unsigned long n##_ttf_size;
BN_FONTS(BN_FONT_DECL)

/* as bntest.goc */
typedef struct {
    GeodeHandle	BNTS_process;
    word	BNTS_attached;
    word	BNTS_checks, BNTS_fails, BNTS_failLine;
    word	BNTS_failLines[32];
    word	BNTS_vals[16];
} BNTState;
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
    const char *f = getenv("BANNER_SHOT"), *at = getenv("BANNER_SHOT_AT");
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

/* (bannerInt.goh) */
#define SE_THIN_BOX		0x0800
#define SE_LARGE_SHADOW		0x4000
#define SE_THREE_D		0x2000
#define SE_EFFECTS		0xf000
#define SE_BORDERS		0x0e00
#define TS_BOLD			0x20

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = banner\r\n"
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
	/* the Nimbus TrueType fonts as the URW faces (as the product's
	 * geos.ini) */
	"[FontMapping]\r\nNimbusRoman = 20480\r\nNimbusSans = 20992\r\n"
	/* (never the host's printers) */
	"[spool]\r\nhostPrinters = false\r\n";
    GeodeLoadError e;
    char *slash;
    GeodeHandle ui, app, drv;
    BNTState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    word plainSize, plainWidth, borderSize;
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
	strcpy(slash + 1, "BNTOP");
    } else
	strcpy(top, "BNTOP");
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
    }
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    /* compress (help files); the spooler, loaded by the UI as an
     * application from SP_SYSTEM */
    Put("SYSTEM/compress.geo", compress_geode, compress_geode_size);
    Put("SYSTEM/spool.geo", spool_geode, spool_geode_size);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/SPOOL", NULL, 0);
    Put("PRIVDATA/STATE", NULL, 0);
    ClearDir("PRIVDATA/STATE");
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    /* the banner's fonts and their driver */
    Put("USERDATA/FONT/TTF", NULL, 0);
#define BN_FONT_PUT(n) \
    Put("USERDATA/FONT/TTF/" #n ".ttf", n##_ttf, n##_ttf_size);
    BN_FONTS(BN_FONT_PUT)
    Put("SYSTEM/FONT", NULL, 0);
    Put("SYSTEM/FONT/truetype.geo", truetype_geode, truetype_geode_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("geos.ini", ini, sizeof(ini) - 1);
#define BN_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    BN_EMBEDDED(BN_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("banner  "));
    app = Find("banner  ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("bntest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->BNTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->BNTS_vals[i])
#define SIZES(what) \
    printf("%s: effects %04x, point size %u, width %u, border %u, " \
	   "bounds %ux%u, dirty %02x\n", what, V(0), V(1), V(2), V(3), \
	   V(4), V(5), V(6))

    /* 1. up: the primary, the preview; no text, the default font */
    POLL(1, V(0) && V(1) && V(2));
    printf("up: primary %u, preview %u, default font %u, width %u, "
	   "effects %04x\n", V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) && V(1) && V(2) && V(3) == 0 && V(4) == 0);
    Shot(1);

    /* 2.-3. the message typed: the preview after the pause */
    step(2);
    printf("typed: text size %u\n", V(0));
    CHECK(V(0) == 4);
    POLL(3, V(2) && !V(6) && V(0) == 0 && V(1) > 0 && V(3) > 0 && V(4) == V(2) && V(5) > 0);
    SIZES("preview");
    CHECK(V(0) == 0 && V(1) > 0 && V(2) > 0 && V(3) > 0 && !V(6));
    /* the banner as wide as its width, as high as the preview */
    CHECK(V(4) == V(2) && V(5) > 0);
    plainSize = V(1);
    plainWidth = V(2);
    Shot(3);

    /* 4. a thin border: the text smaller inside it */
    step(4);
    POLL(4, !V(6) && V(0) == SE_THIN_BOX && V(1) < plainSize);
    SIZES("thin border");
    CHECK(V(0) == SE_THIN_BOX && V(1) < plainSize && V(3) > 0 && !V(6));
    borderSize = V(1);
    Shot(4);

    /* 5. a large shadow: the border kept, the text smaller still */
    step(5);
    POLL(5, !V(6) && V(0) == (SE_THIN_BOX | SE_LARGE_SHADOW) && V(1) < borderSize);
    SIZES("large shadow");
    CHECK(V(0) == (SE_THIN_BOX | SE_LARGE_SHADOW) && V(1) < borderSize);
    Shot(5);

    /* 6. 3D instead */
    step(6);
    POLL(6, !V(6) && V(0) == (SE_THIN_BOX | SE_THREE_D) && V(1) < borderSize);
    SIZES("3D");
    CHECK(V(0) == (SE_THIN_BOX | SE_THREE_D) && V(1) < borderSize);
    Shot(6);

    /* 7. no effect: the border's size again */
    step(7);
    POLL(7, !V(6) && V(0) == SE_THIN_BOX && V(1) == borderSize);
    SIZES("no effect");
    CHECK(V(0) == SE_THIN_BOX && V(1) == borderSize);

    /* 8. bold: the banner's styles and the text's */
    step(8);
    POLL(8, !V(6) && V(0) == (SE_THIN_BOX | TS_BOLD) && (V(7) & TS_BOLD));
    SIZES("bold");
    printf("bold: text styles %02x\n", V(7));
    CHECK(V(0) == (SE_THIN_BOX | TS_BOLD) && (V(7) & TS_BOLD));
    Shot(8);

    /* 9. URW Sans: the banner's font and the text's */
    step(9);
    POLL(9, !V(6) && V(7) && V(8) && V(2) > 0);
    SIZES("URW Sans");
    printf("URW Sans: text %u, banner %u\n", V(7), V(8));
    CHECK(V(7) && V(8) && V(2) > 0);
    Shot(9);

    /* 10. printed into a gstring: pages, the preview's sizes back */
    step(10);
    printf("printed: %u pages, complete %u, printing state %u, "
	   "width back %u (%u, %u), point size back %u\n", V(0), V(1),
	   V(2), V(3), V(5), V(6), V(4));
    CHECK(V(0) >= 1 && V(1) && V(2) && V(3) && V(4));
    (void) plainWidth;

    /* 20. quit: the banner goes */
    step(20);
    WAIT_FOR(!Find("banner  "));
    printf("quit: banner gone %u\n", !Find("banner  "));
    CHECK(!Find("banner  "));

    printf("geode checks: %u, failed %u (first at bntest.goc line %u)\n",
	   st->BNTS_checks, st->BNTS_fails, st->BNTS_failLine);
    for (i = 0; i < st->BNTS_fails && i < 32; i++)
	printf("  failed: bntest.goc line %u\n", st->BNTS_failLines[i]);
    CHECK(!st->BNTS_fails);

    /* the driver goes; the banner was the last application: the UI
     * shuts down by itself */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("bntest  "));
    CHECK(!Find("bntest  "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
