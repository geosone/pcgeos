/*
 * test_geowrite.c -- GeoWrite (Appl/GeoWrite), the word processor,
 * started as the UI starts an application (as test_geodraw.c GeoDraw):
 * booted with the Motif specific UI on the host video driver, "[ui]
 * execOnStartup = write".  The test driver gwtest (Geode/gwtest.goc), a
 * process of its own, sends GeoWrite's objects what the user would and
 * checks what they do; the text is typed at the keyboard.
 *
 * GEOWRITE_SHOT=<file with %d>: the screen (640x480) as a PPM at the
 * steps of GEOWRITE_SHOT_AT (several separated by commas, "all": every
 * step that has a shot); GEOWRITE_SHOT_SIZE=<w>x<h> a larger part.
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
    X(spell) X(write) X(gwtest) X(pscript) X(filestr) X(eps) X(compress) \
    X(convert) X(ssmeta)
#define GW_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
GW_EMBEDDED(GW_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as gwtest.goc */
typedef struct {
    GeodeHandle	GWTS_process;
    word	GWTS_attached;
    word	GWTS_checks, GWTS_fails, GWTS_failLine;
    word	GWTS_failLines[32];
    word	GWTS_vals[16];
    char	GWTS_text[64];
    char	GWTS_open[40];
} GWTState;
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

/* a file of the top read whole (NULL: none); free() it */
static char *Get(const char *rel, size_t *len)
{
    char path[400];
    FILE *f;
    char *b;
    long n;

    snprintf(path, sizeof(path), "%s%c%s", top, sep, rel);
    f = fopen(path, "rb");
    if (!f)
	return NULL;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    b = malloc((size_t) n + 1);
    if (b && fread(b, 1, (size_t) n, f) != (size_t) n) {
	free(b);
	b = NULL;
    }
    fclose(f);
    if (b) {
	b[n] = 0;
	*len = (size_t) n;
    }
    return b;
}

/* the occurrences of s in b */
static int Count(const char *b, size_t len, const char *s)
{
    size_t n = strlen(s), i;
    int c = 0;

    for (i = 0; i + n <= len; i++)
	if (!memcmp(b + i, s, n))
	    c++;
    return c;
}

/* PrintedPS: the job printed to DOCUMENT/name (its PostScript trailer
 * there) */
static int PrintedPS(const char *name)
{
    char rel[80], *b;
    size_t n = 0;
    int ok;

    snprintf(rel, sizeof(rel), "DOCUMENT/%s", name);
    b = Get(rel, &n);
    ok = b && n > 12 && !memcmp(b + n - 12, "%%Trailer\r\n\x04", 12);
    free(b);
    return ok;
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
    const char *f = getenv("GEOWRITE_SHOT"), *at = getenv("GEOWRITE_SHOT_AT");
    char name[400];
    FILE *o;
    int x, y, w = 640, h = 480;

    /* GEOWRITE_SHOT_SIZE=<w>x<h>: more of the screen than 640x480 */
    if (getenv("GEOWRITE_SHOT_SIZE") &&
	sscanf(getenv("GEOWRITE_SHOT_SIZE"), "%dx%d", &w, &h) != 2)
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

/* CheckPS: one page of PostScript, its title the document's, the
 * text and the master page's rectangle on it */
static void CheckPS(const char *name)
{
    char rel[80], *ps;
    size_t len = 0;

    snprintf(rel, sizeof(rel), "DOCUMENT/%s", name);
    ps = Get(rel, &len);
    printf("%s: %lu bytes, pages %d\n", rel, (unsigned long) len,
	   ps ? Count(ps, len, "%%Page: ") : 0);
    CHECK(ps != NULL);
    if (!ps)
	return;
    CHECK(len > 1000 && !memcmp(ps, "%!PS-Adobe-3.0\r\n", 16));
    CHECK(Count(ps, len, "%%Title: GWTest\r\n") == 1);
    CHECK(Count(ps, len, "%%Page: ") == 1);
    /* the article's text, in one string */
    CHECK(Count(ps, len, "(Hello from gwtest. Typed!)") == 1);
    /* the master page's rectangle (step 25): 200x30 points at 72,20,
     * filled and framed */
    CHECK(Count(ps, len, "[0.125 0 0 0.125 72 20] SOT\r\n1600 240 0 0  FR")
	  == 1);
    CHECK(Count(ps, len, "1600 240 0 0  DR") == 1);
    free(ps);
}

/* 26-27: a 1.X GeoWrite document of GeoWorks Ensemble 1.2 ($GEOS12_DOCS,
 * by default ~/mars/.tmptest/geos12/inst/GEOWORKS/DOCUMENT; never in the
 * repository), TEMPLATE/RESUME1/RESUME#1.000, copied to DOCUMENT, made a
 * 2.0 VM file by the convert library (ConvertVMFile), opened in
 * GeoWrite, which converts it (documentConvert), saved and closed */
static void Open1X(GWTState *st, void (*step)(word))
{
    const char *dir = getenv("GEOS12_DOCS");
    char path[400];
    static unsigned char buf[0x40000];
    ghal_file *f;
    size_t n = 0;
    GeodeHandle lib;
    GeodeLoadError e;
    word (_pascal *convertVMFile)(const char *, DiskHandle);

    if (dir)
	snprintf(path, sizeof(path), "%s/TEMPLATE/RESUME1/RESUME#1.000", dir);
    else
	snprintf(path, sizeof(path), "%s/mars/.tmptest/geos12/inst/GEOWORKS/"
		 "DOCUMENT/TEMPLATE/RESUME1/RESUME#1.000",
		 getenv("HOME") ? getenv("HOME") : "");
    if (ghal_fs_open(path, GHAL_FS_READ, &f) != GHAL_OK) {
	printf("1.X document: none (%s), skipped\n", path);
	return;
    }
    ghal_fs_read(f, buf, sizeof(buf), &n);
    ghal_fs_close(f);
    Put("DOCUMENT/RESUME#1.000", buf, (unsigned long) n);

    FilePushDir();
    FileSetStandardPath(SP_SYSTEM);
    lib = GeodeUseLibrary("convert.geo", 1, 0, &e);
    CHECK(lib != 0);
    FileSetStandardPath(SP_DOCUMENT);
    if (lib) {
	convertVMFile = ProcGetLibraryEntry(lib, 0);
	CHECK(convertVMFile("Resume#1", 0) == 0);
	GeodeFreeLibrary(lib);
    }
    FilePopDir();

    strcpy(st->GWTS_open, "Resume#1");
    step(26);
    printf("1.X document: documents %u, text %u \"%s\", attrs %#x\n",
	   st->GWTS_vals[0], st->GWTS_vals[1], st->GWTS_text,
	   st->GWTS_vals[2]);
    CHECK(st->GWTS_vals[0] == 2 && st->GWTS_vals[1] > 0 &&
	  st->GWTS_vals[1] != 0xffff);
    Shot(26);
    step(27);
    printf("1.X document saved %u, closed: %u, documents %u\n",
	   st->GWTS_vals[2], st->GWTS_vals[0], st->GWTS_vals[1]);
    CHECK(st->GWTS_vals[2] && st->GWTS_vals[1] == 1);
}

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = write\r\n"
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
    GWTState *st;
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
	strcpy(slash + 1, "GWTOP");
    } else
	strcpy(top, "GWTOP");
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
    /* GeoWrite's noload libraries, loaded from SP_SYSTEM: the 1.X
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
    WAIT_FOR(Find("write   "));
    app = Find("write   ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("gwtest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->GWTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->GWTS_vals[i])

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
	   "text %u\n", V(0), V(1), V(2), V(3), V(4));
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
    printf("replaced: size %u \"%s\"\n", V(0), st->GWTS_text);
    POLL(9, V(2) && V(3));
    printf("typed: size %u, attrs %#x, \"%s\"\n", V(0), V(1),
	   st->GWTS_text);
    CHECK(V(2) && V(3));
    printf("ruler: view x %d, main view x %d, origin %d\n", (sword) V(5),
	   (sword) V(4), (sword) V(6));
    Shot(9);
    /* 16-18. saved, closed, opened again */
    step(16);
    printf("saved: %u, attrs %#x, name \"%s\"\n", V(0), V(1),
	   st->GWTS_text);
    step(17);
    printf("closed: %u, documents %u, file free %u\n", V(0), V(1), V(2));
    Shot(17);
    step(18);
    printf("opened: documents %u, attrs %#x, text %u \"%s\"\n", V(0), V(1),
	   V(2), st->GWTS_text);
    POLL(19, V(0));
    printf("dialog gone, views up %u\n", V(0));
    CHECK(V(0));
    Shot(18);
    /* 10-14. more pages: lines appended, the text as saved again */
    step(10);
    printf("appended: size %u\n", V(0));
    step(11);
    POLL(11, V(0) == 2 && V(1) == 2);
    printf("pages %u, regions %u, the second at %u, its text %u high\n",
	   V(0), V(1), V(2), V(3));
    CHECK(V(0) == 2 && V(1) == 2);
    CHECK(V(2) == 792 + 72);	/* the page height, the top margin */
    Shot(11);
    step(14);
    printf("scrolled to %u\n", V(0));
    Shot(14);
    step(12);
    printf("replaced: size %u\n", V(0));
    step(13);
    POLL(13, V(0) == 1);
    printf("pages %u, saved %u, attrs %#x\n", V(0), V(1), V(2));
    CHECK(V(0) == 1 && V(1) && !(V(2) & 0x0200));	/* GDA_DIRTY */
    /* 28-30. text wrap around a rectangle at the top left */
    step(28);
    printf("wrap: lines %u, rectangle %u\n", V(0), V(1));
    CHECK(V(1) && V(0) >= 3);
    {
	word plain = V(0);

	POLL(29, V(0) > plain + 1);
	printf("wrapped: lines %u (were %u)\n", V(0), plain);
	CHECK(V(0) > plain + 1);
    }
    Shot(29);
    step(30);
    printf("unwrapped: lines %u, saved %u, attrs %#x\n", V(0), V(1),
	   V(2));
    CHECK(V(0) == 1 && V(1) && !(V(2) & 0x0200));
    /* 31-34. zoomed to 150% and back: the ruler (a linked view) along */
    step(31);
    POLL(32, V(3) == 0x180);
    printf("zoom: view %#x, ruler view %#x/%#x, ruler %#x\n", V(0), V(1),
	   V(2), V(3));
    CHECK(V(0) == 0x180 && V(1) == 0x180 && V(2) == 0x100 &&
	  V(3) == 0x180);
    Shot(32);
    step(33);
    POLL(34, V(3) == 0x100);
    printf("unzoomed: view %#x, ruler view %#x, ruler %#x\n", V(0), V(1),
	   V(3));
    CHECK(V(0) == 0x100 && V(1) == 0x100 && V(3) == 0x100);
    /* 25. a rectangle on the master page (printed below) */
    step(25);
    printf("master page: body %u, rectangle %u\n", V(0), V(1));
    CHECK(V(0) && V(1));
    /* 21-24. print: File > Print, the dialog, to a file in DOCUMENT */
    step(21);
    POLL(22, V(0));
    Shot(22);
    printf("print dialog %u\n", V(0));
    CHECK(V(0));
    step(23);
    printf("to file: triggers %u, name %u, print %u\n", V(0), V(1),
	   V(2));
    CHECK(V(0) && V(1) && V(2));
    POLL(24, V(0) && V(1) && PrintedPS("GWPRINT.PS"));
    printf("printed: dialog gone %u, queue empty %u\n", V(0), V(1));
    CHECK(V(0) && V(1));
    CheckPS("GWPRINT.PS");
    /* 35. the master page's rectangle gone again, saved */
    step(35);
    printf("master page cleared: saved %u, attrs %#x\n", V(0), V(1));
    CHECK(V(0) && !(V(1) & 0x0200));
    /* 26-27. a real 1.X GeoWrite document, if there is one */
    Open1X(st, step);
    /* 20. quit (File > Exit): GeoWrite goes */
    step(20);
    WAIT_FOR(!Find("write   "));
    printf("quit: GeoWrite gone %u\n", !Find("write   "));
    CHECK(!Find("write   "));

    printf("geode checks: %u, failed %u (first at gwtest.goc line %u)\n",
	   st->GWTS_checks, st->GWTS_fails, st->GWTS_failLine);
    for (i = 0; i < st->GWTS_fails && i < 32; i++)
	printf("  failed: gwtest.goc line %u\n", st->GWTS_failLines[i]);
    CHECK(!st->GWTS_fails);

    /* the driver goes; GeoWrite was the last application: the UI shuts
     * down by itself */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("gwtest  "));
    CHECK(!Find("gwtest  "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    CHECK(!Find("motif   "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
