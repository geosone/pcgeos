/*
 * test_bindery.c -- Bindery (Appl/Bindery, "Studio"), the desktop
 * publishing program, started as the UI starts an application (as
 * test_geowrite.c GeoWrite): booted with the Motif specific UI on the
 * host video driver, "[ui] execOnStartup = bindery".  The test driver
 * bytest (Geode/bytest.goc), a process of its own, sends Bindery's
 * objects what the user would and checks what they do; the text is
 * typed at the keyboard: a new document, its text replaced and typed,
 * saved, closed, opened again, quit.
 *
 * BINDERY_SHOT=<file with %d>: the screen (640x480) as a PPM at the
 * steps of BINDERY_SHOT_AT (several separated by commas, "all": every
 * step that has a shot); BINDERY_SHOT_SIZE=<w>x<h> a larger part.
 */
#define _GNU_SOURCE		/* (setenv) */
#include "kernelC.h"
#include <Internal/im.h>
#include <input.h>
#include <initfile.h>
#include <sysstats.h>
#include <system.h>
#include "ghal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GW_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(spline) X(bitmap) X(grobj) X(impex) X(ansic) \
    X(spell) X(hyprlnk) X(hotspot) X(bindery) X(bytest) X(pscript) \
    X(filestr) X(eps) X(compress) X(convert) X(ssmeta)
#define GW_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
GW_EMBEDDED(GW_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as bytest.goc */
typedef struct {
    GeodeHandle	BYTS_process;
    word	BYTS_attached;
    word	BYTS_checks, BYTS_fails, BYTS_failLine;
    word	BYTS_failLines[32];
    word	BYTS_vals[16];
    char	BYTS_text[64];
} BYTState;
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

/* a click of the first button at x, y on the screen, through the input
 * manager (as a mouse driver would send it) */
static void ToIM(Message m, word cx, word dx, word bp)
{
    IMParams p;

    p.IMP_cx = cx;
    p.IMP_dx = dx;
    p.IMP_bp = bp;
    p.IMP_si = 0;
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(ImInfoInputProcess(), 0), m,
		 &p, sizeof(p), NULL, 0);
}

static word now = 1000;

/* a click of the first button at x, y on the screen, through the input
 * manager (as a mouse driver would send it) */
static void Click(word x, word y)
{
    ToIM(MSG_IM_PTR_CHANGE, x, y, PI_absX | PI_absY);
    TimerSleep(2);
    now += 1000;
    ToIM(MSG_IM_BUTTON_CHANGE, now, 0, BUTTON_0 | BI_PRESS);
    TimerSleep(2);
    now += 10;
    ToIM(MSG_IM_BUTTON_CHANGE, now, 0, BUTTON_0);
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
    const char *f = getenv("BINDERY_SHOT"), *at = getenv("BINDERY_SHOT_AT");
    char name[400];
    FILE *o;
    int x, y, w = 640, h = 480;

    /* BINDERY_SHOT_SIZE=<w>x<h>: more of the screen than 640x480 */
    if (getenv("BINDERY_SHOT_SIZE") &&
	sscanf(getenv("BINDERY_SHOT_SIZE"), "%dx%d", &w, &h) != 2)
	w = 640, h = 480;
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
	"execOnStartup = bindery\r\n"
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
	"[spool]\r\nhostPrinters = false\r\n"
	/* a PostScript printer to a file */
	"[printer]\r\nprinters = {\r\nPS File\r\n}\r\n"
	"count = 1\r\nnumPrinters = 1\r\ndefaultPrinter = 0\r\n"
	"[PS File]\r\ndriver = pscript.geo\r\n"
	"device = PostScript Compatible\r\nport = FILE\r\n";
    GeodeLoadError e;
    char *slash;
    GeodeHandle ui, app, drv;
    BYTState *st;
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
	strcpy(slash + 1, "BYTOP");
    } else
	strcpy(top, "BYTOP");
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
    }
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/PRINTER", NULL, 0);
    Put("SYSTEM/PRINTER/pscript.geo", pscript_geode, pscript_geode_size);
    Put("SYSTEM/filestr.geo", filestr_geode, filestr_geode_size);
    /* the PostScript driver's EPS library */
    Put("SYSTEM/IMPEX", NULL, 0);
    Put("SYSTEM/IMPEX/eps.geo", eps_geode, eps_geode_size);
    /* Bindery's noload libraries, loaded from SP_SYSTEM: the 1.X
     * document converter, compress (help files), ssmeta (merging) */
    Put("SYSTEM/compress.geo", compress_geode, compress_geode_size);
    Put("SYSTEM/convert.geo", convert_geode, convert_geode_size);
    Put("SYSTEM/ssmeta.geo", ssmeta_geode, ssmeta_geode_size);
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
#define GW_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    GW_EMBEDDED(GW_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("bindery "));
    app = Find("bindery ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("bytest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->BYTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->BYTS_vals[i])

    /* 1. up: the primary on the screen, the New/Open dialog over it */
    POLL(1, V(2) && V(3));
    printf("up: app state %#x, documents %u, primary %u, dialog %u\n",
	   V(0), V(1), V(2), V(3));
    CHECK(V(2) && V(3) && V(1) == 0);
    Shot(1);
    /* 2. the primary's children, the threads */
    step(2);
    printf("primary: %u children\n", V(0));
    /* 3. "New" in the dialog: an untitled document, its views up, the
     * dialog gone */
    Click(196, 150);
    POLL(3, V(0) == 1 && V(2) && V(3));
    printf("new: documents %u, attrs %#x, views %u, dialog gone %u, "
	   "text %u, pages %u\n", V(0), V(1), V(2), V(3), V(4), V(5));
    CHECK(V(0) == 1 && V(2) && V(3));
    Shot(3);
    /* 4. the File menu opened by a click on its title, closed by a
     * second one */
    Click(20, 30);
    POLL(5, V(0));
    printf("File menu up %u\n", V(0));
    CHECK(V(0));
    Shot(5);
    Click(20, 30);
    POLL(7, V(0));
    CHECK(V(0));
    /* 8-9. the text: replaced in the main article, more typed */
    step(8);
    printf("replaced: size %u \"%s\"\n", V(0), st->BYTS_text);
    POLL(9, V(2) && V(3));
    printf("typed: size %u, attrs %#x, \"%s\"\n", V(0), V(1),
	   st->BYTS_text);
    CHECK(V(2) && V(3));
    Shot(9);
    /* 16-18. saved, closed, opened again */
    step(16);
    printf("saved: %u, attrs %#x, name \"%s\"\n", V(0), V(1),
	   st->BYTS_text);
    step(17);
    printf("closed: %u, documents %u, file free %u\n", V(0), V(1), V(2));
    Shot(17);
    step(18);
    printf("opened: documents %u, attrs %#x, text %u \"%s\"\n", V(0), V(1),
	   V(2), st->BYTS_text);
    POLL(19, V(0));
    printf("dialog gone, views up %u\n", V(0));
    CHECK(V(0));
    Shot(18);
    /* 20. quit (File > Exit): Bindery goes */
    step(20);
    WAIT_FOR(!Find("bindery "));
    printf("quit: Bindery gone %u\n", !Find("bindery "));
    CHECK(!Find("bindery "));

    printf("geode checks: %u, failed %u (first at bytest.goc line %u)\n",
	   st->BYTS_checks, st->BYTS_fails, st->BYTS_failLine);
    for (i = 0; i < st->BYTS_fails && i < 32; i++)
	printf("  failed: bytest.goc line %u\n", st->BYTS_failLines[i]);
    CHECK(!st->BYTS_fails);

    /* the driver goes; Bindery was the last application: the UI shuts
     * down by itself */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("bytest  "));
    CHECK(!Find("bytest  "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    CHECK(!Find("motif   "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
