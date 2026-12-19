/*
 * test_graphvwr.c -- the Graphics Viewer (Appl/Breadbox/Graphvwr,
 * graphvwr.app, the Breadbox picture viewer), started as the UI starts an
 * application: booted with the Motif specific UI on the host video driver,
 * "[ui] execOnStartup = graphvwr".  The test driver gvtest
 * (Geode/gvtest.goc) opens picture files of the DOCUMENT directory through
 * the document group, the way the file box of the viewer does; the viewer
 * imports each one with its libraries (webplib for WebP, pnglib, giflib,
 * ijgjpeg, its own BMP and PCX code) and shows it in the document window at
 * the scale of 1:1.  The test looks at the screen (640x480, read back from
 * the host video driver) for the picture: its pixels where the viewer draws
 * them, against the pixels of the reference (the .rgb files that libwebp,
 * and ImageMagick for the other formats, made): exact for WebP, PNG, BMP
 * and PCX, within 3 per color for the JPEG (the decoders differ in the
 * last bit) and the GIF.
 *
 * APPS_SHOT=<file>: the screen as a PPM once the last picture is shown.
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
    X(color) X(spool) X(math) X(ansic) X(compress) X(gvtest) X(graphvwr) \
    X(extui) X(extgraph) X(zlib) X(svglib) X(giflib) X(pnglib) X(webplib) \
    X(thumbdb) X(ijgjpeg)
#define APPS_DECL(n) APPS_DECL_(n)
#define APPS_DECL_(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
APPS_EMBEDDED(APPS_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* the pictures: the file (embedded), its reference pixels (red, green,
 * blue), the size, the largest difference of a color the reference allows */
#define PICS(X) \
    X(apple_webp, apple_webp_rgb, "APPLE.WEB", 128, 96, 0) \
    X(duck_webp, duck_webp_rgb, "DUCK.WEB", 160, 120, 0) \
    X(lighthouse_webp, lighthouse_webp_rgb, "LIGHTH.WEB", 192, 128, 0) \
    X(apple_png, apple_webp_rgb, "APPLE.PNG", 128, 96, 0) \
    X(apple_bmp, apple_webp_rgb, "APPLE.BMP", 128, 96, 0) \
    X(apple_pcx, apple_pcx_rgb, "APPLE.PCX", 128, 96, 0) \
    X(apple_gif, apple_gif_rgb, "APPLE.GIF", 128, 96, 3) \
    X(apple_jpg, apple_jpg_rgb, "APPLE.JPG", 128, 96, 3)
#define PIC_DECL(f, r, n, w, h, t) \
    extern const unsigned char gv_##f[], gv_##r[]; \
    extern const unsigned long gv_##f##_size, gv_##r##_size;
PICS(PIC_DECL)
#define PIC_ROW(f, r, n, w, h, t) \
    { n, gv_##f, &gv_##f##_size, gv_##r, w, h, t },
static const struct {
    const char *name;
    const unsigned char *data;
    const unsigned long *size;
    const unsigned char *ref;
    int w, h, tol;
} pics[] = { PICS(PIC_ROW) };

#define STR_(x) #x
#define STR(x) STR_(x)

/* as gvtest.goc */
typedef struct {
    GeodeHandle	GVS_process;
    word	GVS_attached;
    word	GVS_checks, GVS_fails, GVS_failLine;
    word	GVS_failLines[32];
    word	GVS_vals[16];
    char	GVS_name[40];
} GVState;
static int fails;
static int fails_shot;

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
    while (done < size) {
	size_t n = 0;

	if (ghal_fs_write(f, (const char *) data + done, size - done, &n) !=
	    GHAL_OK || !n)
	    break;
	done += n;
    }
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

#define SCR_W 640
#define SCR_H 480
static uint32_t screen[SCR_W * SCR_H];

static void ReadScreen(void)
{
    ghal_display_read_back_rect(0, 0, SCR_W, SCR_H, screen);
}

static void Shot(void)
{
    const char *f = getenv("APPS_SHOT");
    FILE *o;
    int x, y;

    if (!f)
	return;
    TimerSleep(30);
    ReadScreen();
    o = fopen(f, "wb");
    if (!o)
	return;
    fprintf(o, "P6\n%d %d\n255\n", SCR_W, SCR_H);
    for (y = 0; y < SCR_H; y++)
	for (x = 0; x < SCR_W; x++) {
	    unsigned long p = screen[y * SCR_W + x];

	    fputc((int) (p >> 16) & 0xff, o);
	    fputc((int) (p >> 8) & 0xff, o);
	    fputc((int) p & 0xff, o);
	}
    fclose(o);
}

static int Near(unsigned long p, const unsigned char *rgb, int tol)
{
    int dr = (int) ((p >> 16) & 0xff) - rgb[0];
    int dg = (int) ((p >> 8) & 0xff) - rgb[1];
    int db = (int) (p & 0xff) - rgb[2];

    return dr >= -tol && dr <= tol && dg >= -tol && dg <= tol &&
	   db >= -tol && db <= tol;
}

/* the picture on the screen: the position where most of its pixels are,
 * how many are wrong there (-1: nowhere) */
static int FindPicture(const unsigned char *ref, int w, int h, int tol,
		       int *atX, int *atY)
{
    int x, y, i, j, best = -1;
    static const int probe[5][2] = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 2, 2 },
				     { 3, 1 } };

    for (y = 0; y + h <= SCR_H; y++)
	for (x = 0; x + w <= SCR_W; x++) {
	    int wrong = 0;

	    for (i = 0; i < 5; i++)
		if (!Near(screen[(y + probe[i][1]) * SCR_W + x + probe[i][0]],
			  ref + (probe[i][1] * w + probe[i][0]) * 3, tol))
		    break;
	    if (i < 5)
		continue;
	    for (j = 0; j < h && (best < 0 || wrong < best); j++)
		for (i = 0; i < w; i++)
		    if (!Near(screen[(y + j) * SCR_W + x + i],
			      ref + (j * w + i) * 3, tol))
			wrong++;
	    if (best < 0 || wrong < best) {
		best = wrong;
		*atX = x;
		*atY = y;
	    }
	}
    return best;
}

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = " "graphvwr" "\r\n"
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
    GVState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    char name[GEODE_NAME_SIZE + 1];
    int i, k;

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
	strcpy(slash + 1, "ATgraphv");
    } else
	strcpy(top, "ATgraphv");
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
    Put("PRIVDATA/WASTE", NULL, 0);	/* the viewer imports through a temporary file there */
    Put("PRIVDATA/STATE", NULL, 0);
    ClearDir("PRIVDATA/STATE");
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    for (i = 0; i < (int) (sizeof(pics) / sizeof(pics[0])); i++) {
	char rel[80];

	snprintf(rel, sizeof(rel), "DOCUMENT/%s", pics[i].name);
	Put(rel, pics[i].data, *pics[i].size);
    }
    Put("geos.ini", ini, sizeof(ini) - 1);
#define APPS_REG(n) APPS_REG_(n)
#define APPS_REG_(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    APPS_EMBEDDED(APPS_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    CHECK(SysGetInfo(SGIT_UI_PROCESS) != 0);
    snprintf(name, sizeof(name), "%-8s", "graphvwr");
    WAIT_FOR(Find(name));
    app = Find(name);
    printf("%s: %s\n", name, app ? "loaded" : "NOT LOADED");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("gvtest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->GVS_attached);

#define V(i)	(st->GVS_vals[i])
#define POLL(n, cond, tries) \
    for (k = 0; k < (tries); k++) { TimerSleep(5); step(n); if (cond) break; }

    /* the window up */
    POLL(1, V(0), 600);
    printf("window up: %u\n", V(0));
    CHECK(V(0));

    for (i = 0; i < (int) (sizeof(pics) / sizeof(pics[0])); i++) {
	int atX = -1, atY = -1, wrong = -1;

	memset(st->GVS_name, 0, sizeof(st->GVS_name));
	strcpy(st->GVS_name, pics[i].name);
	step(2);
	printf("%s: opened %u\n", pics[i].name, V(0));
	CHECK(V(0));
	/* (polled: the picture on the screen) */
	for (k = 0; k < 60; k++) {
	    TimerSleep(10);
	    ReadScreen();
	    wrong = FindPicture(pics[i].ref, pics[i].w, pics[i].h,
				pics[i].tol, &atX, &atY);
	    if (wrong == 0)
		break;
	}
	printf("%s: %dx%d at %d,%d, %d of %d pixels wrong\n", pics[i].name,
	       pics[i].w, pics[i].h, atX, atY, wrong,
	       pics[i].w * pics[i].h);
	CHECK(wrong == 0);
	if ((i == (int) (sizeof(pics) / sizeof(pics[0])) - 1 && !getenv("APPS_SHOT_FAIL")) ||
	    (wrong != 0 && getenv("APPS_SHOT_FAIL") && !fails_shot++))
	    Shot();
	step(3);
	printf("%s: documents %u\n", pics[i].name, V(0));
	CHECK(V(0) == 1);
	/* closed again */
	step(4);
	CHECK(V(0));
    }

    /* quit */
    step(20);
    WAIT_FOR(!Find(name));
    printf("quit: gone %u\n", !Find(name));
    CHECK(!Find(name));

    printf("geode checks: %u, failed %u (first at gvtest.goc line %u)\n",
	   st->GVS_checks, st->GVS_fails, st->GVS_failLine);
    CHECK(!st->GVS_fails);

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("gvtest  "));
    CHECK(!Find("gvtest  "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
