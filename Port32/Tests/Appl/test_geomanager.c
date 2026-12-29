/*
 * test_geomanager.c -- GeoManager (Appl/FileMgrs2/GeoManager), the file
 * manager, started as the UI starts an application (as test_geodraw.c
 * GeoDraw): booted with the Motif specific UI on the host video driver,
 * "[ui] execOnStartup = manager".  The test driver gmtest
 * (Geode/gmtest.goc), a process of its own, sends GeoManager's objects
 * what the user would and checks what they do.
 *
 * GEOMANAGER_SHOT=<file with %d>: the screen (640x480) as a PPM at the
 * steps of GEOMANAGER_SHOT_AT (several separated by commas, "all": every
 * step that has a shot); GEOMANAGER_SHOT_SIZE=<w>x<h> a larger part.
 */
#define _GNU_SOURCE		/* (setenv) */
#include "kernelC.h"
#include <Internal/im.h>
#include <input.h>
#include <initfile.h>
#include <sysstats.h>
#include <system.h>
#include "ghal.h"
#include "launcherFile.h"

#include <stdio.h>

/* of cdesktopInt.goh: the folder's states and view modes, the tree's
 * display mode */
#define FOS_SCANNED	0x1000
#define FOS_BOGUS	0x0800
#define FIDM_SHORT	0x08
#define FIDM_FULL	0x04
#define TIDM_OUTLINE 0x8000
#define TIDM_SCANNED 0x2000
#define FIDM_LICON	0x02
#include <stdlib.h>
#include <string.h>

#define GM_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(compress) X(ansic) \
    X(shell) X(manager) X(gmtest) X(foldered) X(openwith) X(linktool) \
    X(cvttool) GM_LAUNCH_X(X)
#ifdef GM_LAUNCH
#define GM_LAUNCH_X(X) X(launcher)
#else
#define GM_LAUNCH_X(X)
#endif
#define GM_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
GM_EMBEDDED(GM_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;
extern const unsigned char university_fnt[];
extern const unsigned long university_fnt_size;
extern const unsigned char token_seed[];
extern const unsigned long token_seed_size;

/* as gmtest.goc */
typedef struct {
    GeodeHandle	GMTS_process;
    word	GMTS_attached;
    word	GMTS_checks, GMTS_fails, GMTS_failLine;
    word	GMTS_failLines[32];
    word	GMTS_vals[16];
    char	GMTS_text[64];
} GMTState;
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
 * runs share it): the documents (and their directories, emptied
 * first), the state files */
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
	if (info.attrs & GHAL_FS_ATTR_DIR) {
	    char sub[600];

	    snprintf(sub, sizeof(sub), "%s%c%s", dirName, sep, name);
	    ClearDir(sub);
	    (void) ghal_fs_rmdir(file);
	} else
	    (void) ghal_fs_delete(file);
    }
    ghal_fs_closedir(dir);
}

/* whether a file or directory of the documents is there on the host
 * (want 1) or not (0), waited for: GeoManager's process thread changes
 * the disk after its boxes are gone */
static int OnDisk(const char *rel, int want)
{
    char path[300], *p;
    ghal_fs_info info;
    int n, there = 0;

    snprintf(path, sizeof(path), "%s%cDOCUMENT%c%s", top, sep, sep, rel);
    for (p = path + strlen(top); *p; p++)
	if (*p == '/')
	    *p = sep;
    for (n = 0; n < 200; n++) {
	there = ghal_fs_stat(path, &info) == GHAL_OK;
	if (there == want)
	    break;
	TimerSleep(5);
    }
    return there;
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
static void __attribute__((unused)) Click(word x, word y)
{
    ToIM(MSG_IM_PTR_CHANGE, x, y, PI_absX | PI_absY);
    TimerSleep(2);
    now += 1000;
    ToIM(MSG_IM_BUTTON_CHANGE, now, 0, BUTTON_0 | BI_PRESS);
    TimerSleep(2);
    now += 10;
    ToIM(MSG_IM_BUTTON_CHANGE, now, 0, BUTTON_0);
}

/* a drag with the first button from x1, y1 to x2, y2, in steps */
static void __attribute__((unused)) Drag(word x1, word y1, word x2, word y2)
{
    int i;

    ToIM(MSG_IM_PTR_CHANGE, x1, y1, PI_absX | PI_absY);
    TimerSleep(2);
    now += 1000;
    ToIM(MSG_IM_BUTTON_CHANGE, now, 0, BUTTON_0 | BI_PRESS);
    TimerSleep(2);
    for (i = 1; i <= 8; i++) {
	ToIM(MSG_IM_PTR_CHANGE, (word) (x1 + (x2 - x1) * i / 8),
	     (word) (y1 + (y2 - y1) * i / 8), PI_absX | PI_absY);
	TimerSleep(2);
    }
    now += 500;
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
    const char *f = getenv("GEOMANAGER_SHOT"), *at = getenv("GEOMANAGER_SHOT_AT");
    char name[400];
    FILE *o;
    int x, y, w = 640, h = 480;

    /* GEOMANAGER_SHOT_SIZE=<w>x<h>: more of the screen than 640x480 */
    if (getenv("GEOMANAGER_SHOT_SIZE") &&
	sscanf(getenv("GEOMANAGER_SHOT_SIZE"), "%dx%d", &w, &h) != 2)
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
	/* the fonts of the DOS reference */
	"[system]\r\nfontid = berkeley\r\nfontsize = 12\r\n"
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = manager\r\n"
	"fontid = berkeley\r\nfontsize = 10\r\n"
	"editableTextFontID = berkeley\r\neditableTextFontsize = 10\r\n"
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
	"[fileManager]\r\nfeatures = 16385\r\nstartupDrivesLocation = 0\r\n"
	"filenameTokens = {\r\n"
	"  *.EXE = \"gDOS\",0\r\n"
	"  *.COM = \"gDOS\",0\r\n"
	"  *.BAT = \"gDOS\",0\r\n"
	"  *.TXT = \"dTXT\",0,\"TeEd\",0\r\n"
	"  *.GIF = \"dGIF\",0,\"GrVr\",16431\r\n"
	"  *.JPG = \"dJPG\",0,\"GrVr\",16431\r\n"
	"  *.JPE = \"dJPG\",0,\"GrVr\",16431\r\n"
	"  *.JPEG = \"dJPG\",0,\"GrVr\",16431\r\n"
	"  *.PNG = \"dPNG\",0,\"GrVr\",16431\r\n"
	"  *.WEB = \"dWEB\",0,\"WMK3\",16431\r\n"
	"  *.BMP = \"FILE\",0,\"GrVr\",16431\r\n"
	"  *.CSV = \"GCDa\",0,\"GCAL\",0\r\n"
	"  *.WKS = \"GCDa\",0,\"GCAL\",0\r\n"
	"  *.HTM = \"dHTM\",0,\"WMK3\",16431\r\n"
	"  *.HTML = \"dHTM\",0,\"WMK3\",16431\r\n"
	"  *.URL = \"GLOB\",5,\"WMK3\",16431\r\n"
	"  *.ZIP = \"dZIP\",0,\"GZip\",16431\r\n"
	"  *.PDF = \"dPDF\",0,\"PDFV\",0\r\n"
	"  *.* = \"FILE\",0,\"TeEd\",0\r\n"
	"}\r\n"
	"[spool]\r\nhostPrinters = false\r\n";
    GeodeLoadError e;
    char *slash;
    GeodeHandle ui, app, drv;
    GMTState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    int i, m;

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
	strcpy(slash + 1, "GMTOP");
    } else
	strcpy(top, "GMTOP");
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
    /* the spooler, loaded by the UI as an application from SP_SYSTEM */
    Put("SYSTEM/spool.geo", spool_geode, spool_geode_size);
    /* GeoManager's tools (its Utilities menu): found by their token */
    Put("SYSTEM/FILEMGR", NULL, 0);
    ClearDir("SYSTEM/FILEMGR");
    /* (in the order of the 16-bit install: the menu takes them so) */
    Put("SYSTEM/FILEMGR/cvttool.geo", cvttool_geode, cvttool_geode_size);
    Put("SYSTEM/FILEMGR/foldered.geo", foldered_geode, foldered_geode_size);
    Put("SYSTEM/FILEMGR/openwith.geo", openwith_geode, openwith_geode_size);
    Put("SYSTEM/FILEMGR/linktool.geo", linktool_geode, linktool_geode_size);
    Put("PRIVDATA", NULL, 0);
    /* the product's token database (folder and file icons), as a new
     * installation has it (Loader/CMakeLists.txt) */
    Put("PRIVDATA/Token Database", token_seed, token_seed_size);
    Put("PRIVDATA/SPOOL", NULL, 0);
    Put("PRIVDATA/STATE", NULL, 0);
    ClearDir("PRIVDATA/STATE");
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("USERDATA/FONT/Universi.fnt", university_fnt, university_fnt_size);
    Put("WORLD", NULL, 0);
#ifdef GM_LAUNCH
    Put("WORLD/launcher.geo", launcher_geode, launcher_geode_size);
#endif
    Put("DOCUMENT", NULL, 0);
    ClearDir("DOCUMENT");
    /* (upper case: the names as the DOS reference shows them) */
    Put("DOCUMENT/ALPHA.TXT", "alpha\r\n", 7);
    Put("DOCUMENT/BETA.TXT", "beta, longer\r\n", 14);
    Put("DOCUMENT/SUB", NULL, 0);
    /* a DOS program, to make a launcher of (the launcher test) */
    Put("DOCUMENT/PROG.BAT", "echo prog\r\n", 11);
#ifdef GM_LAUNCH
    {
	/* a launcher geode of the 16-bit GEOS (built from our sources):
	 * its strings are what Edit Launcher reads of such a file */
	FILE *lf = fopen(LAUNCHER16_FIXTURE, "rb");
	static unsigned char l16[16384];
	size_t n = lf ? fread(l16, 1, sizeof(l16), lf) : 0;

	if (lf)
	    fclose(lf);
	CHECK(n > 256 && n < sizeof(l16));
	Put("PRIVDATA/LAUNCH16.GEO", l16, n);
    }
#endif
    Put("geos.ini", ini, sizeof(ini) - 1);
#define GM_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    GM_EMBEDDED(GM_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("manager "));
    app = Find("manager ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("gmtest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->GMTS_attached);

/* step s run (at least once: the values are its own) until cond holds */
#define POLL(s, cond) \
    do { for (i = 0; ; i++) { \
	step(s); \
	if ((cond) || i >= 200) break; \
	TimerSleep(5); } } while (0)
#define V(i)	(st->GMTS_vals[i])

    /* 1. up: the primary on the screen */
    POLL(1, V(1));
    printf("up: app state %#x, primary %u\n", V(0), V(1));
    CHECK(V(1));
    Shot(1);

    /* 2.-3. the Document folder opened: its window the target, on the
     * screen, the folder scanned in the large icon mode */
    step(2);
    POLL(3, V(1) && (V(2) & FOS_SCANNED));
    printf("folder: target %u, window %u, state %#x, mode %#x\n",
	   V(0), V(1), V(2), V(3));
    CHECK(V(0) && V(1));
    CHECK(V(2) & FOS_SCANNED);
    CHECK(!(V(2) & FOS_BOGUS));
    CHECK(V(3) == FIDM_LICON);
    Shot(3);

    /* 4. all selected: the three entries */
    POLL(4, V(0) && V(1) == 4 && V(3) == 0x47);
    printf("select all: block %u, files %u, document %u, names %#x, "
	   "Sub a folder %u\n", V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) && V(1) == 4 && V(2) && V(3) == 0x47 && V(4));

    /* 5.-7. the view modes */
    for (m = 5; m <= 7; m++) {
	static const word modes[] = { FIDM_FULL, FIDM_SHORT, FIDM_LICON };

	POLL(m, V(0) == modes[m - 5]);
	printf("view mode %#x: mode %#x, state %#x\n", modes[m - 5], V(0),
	       V(1));
	CHECK(V(0) == modes[m - 5]);
	CHECK(!(V(1) & FOS_BOGUS));
	Shot(m);
    }

    /* 16.-19. File > Create Folder: the box, a name, Create; the box
     * goes, the folder is on the disk and (the file change
     * notification) in the window */
    step(16);
    printf("create folder: menu item enabled %u\n", V(0));
    CHECK(V(0));
    POLL(17, V(0));
    printf("create folder: box %u, Create enabled %u\n", V(0), V(1));
    CHECK(V(0) && !V(1));
    POLL(23, V(3) == 6 && V(2));
    printf("create folder: name of %u bytes, Create enabled %u\n", V(3),
	   V(2));
    CHECK(V(3) == 6 && V(2));
    step(18);
    POLL(19, !V(0));
    printf("create folder: box gone %u\n", !V(0));
    CHECK(!V(0));
    /* the process thread makes the directory after the box is gone */
    {
	char path[300];
	ghal_dir *dir;
	int n;

	snprintf(path, sizeof(path), "%s%cDOCUMENT%cNEWDIR", top, sep, sep);
	for (n = 0; n < 200; n++) {
	    if (ghal_fs_opendir(path, &dir) == GHAL_OK) {
		ghal_fs_closedir(dir);
		break;
	    }
	    TimerSleep(5);
	}
	printf("create folder: on the disk %d\n", n < 200);
	CHECK(n < 200);
    }
    POLL(4, V(1) == 5);
    printf("create folder: files in the window %u\n", V(1));
    CHECK(V(1) == 5);

    /* 24.-29. File > Rename: ALPHA.TXT selected by its first letter,
     * the box with its name, Rename enabled once the user types a new
     * one; the file renamed on the disk */
    POLL(24 | ('a' << 8), V(0) == 1 && V(1) == 1 && V(2));
    printf("rename: selected %u (names %#x), menu item enabled %u\n", V(0),
	   V(1), V(2));
    CHECK(V(0) == 1 && V(1) == 1 && V(2));
    step(25);
    POLL(26, V(0) && V(1));
    printf("rename: box %u, old name %u, Rename enabled %u\n", V(0), V(1),
	   V(2));
    CHECK(V(0) && V(1) && !V(2));
    Shot(26);
    POLL(27, V(0) && V(1));
    printf("rename: new name %u, Rename enabled %u\n", V(0), V(1));
    CHECK(V(0) && V(1));
    step(28);
    POLL(29, !V(0));
    printf("rename: box gone %u\n", !V(0));
    CHECK(!V(0));
    i = OnDisk("GAMMA.TXT", 1);
    m = OnDisk("ALPHA.TXT", 0);
    printf("rename: GAMMA.TXT on the disk %d, ALPHA.TXT %d\n", i, m);
    CHECK(i && !m);

    /* 30.-33. File > Duplicate: BETA.TXT, the new name BETA~.TXT that
     * GeoManager makes */
    POLL(24 | ('b' << 8), V(0) == 1 && V(1) == 2);
    printf("duplicate: selected %u (names %#x)\n", V(0), V(1));
    CHECK(V(0) == 1 && V(1) == 2);
    step(30);
    POLL(31, V(0) && V(1));
    printf("duplicate: box %u, new name BETA~.TXT %u, Duplicate enabled "
	   "%u\n", V(0), V(1), V(2));
    CHECK(V(0) && V(1) && V(2));
    Shot(31);
    step(32);
    POLL(33, !V(0));
    printf("duplicate: box gone %u\n", !V(0));
    CHECK(!V(0));
    i = OnDisk("BETA~.TXT", 1);
    printf("duplicate: BETA~.TXT on the disk %d\n", i);
    CHECK(i);

    /* 34.-37. File > Copy of BETA~.TXT and File > Move of GAMMA.TXT,
     * both to SUB (the box's folder list set to it) */
    for (m = 0; m < 2; m++) {
	static const char *const what[] = { "copy", "move" };
	static const word bit[] = { 16, 8 };
	static const char key[] = { 'b', 'g' };
	static const char *const file[] = { "BETA~.TXT", "GAMMA.TXT" };
	char sub[40];
	int j, k;

	POLL(24 | (key[m] << 8), V(0) == 1 && V(1) == bit[m]);
	printf("%s: selected %u (names %#x)\n", what[m], V(0), V(1));
	CHECK(V(0) == 1 && V(1) == bit[m]);
	step(34 | (m << 8));
	POLL(35 | ((m | 2) << 8), V(0));
	Shot(35 + 100 * m);
	POLL(35 | (m << 8), V(0) && V(1));
	printf("%s: box %u, to SUB %u\n", what[m], V(0), V(1));
	CHECK(V(0) && V(1));
	step(36 | (m << 8));
	POLL(37 | (m << 8), !V(0));
	printf("%s: box gone %u\n", what[m], !V(0));
	CHECK(!V(0));
	snprintf(sub, sizeof(sub), "SUB/%s", file[m]);
	j = OnDisk(sub, 1);
	k = OnDisk(file[m], !m);
	printf("%s: in SUB %d, still in DOCUMENT %d\n", what[m], j, k);
	CHECK(j && k == !m);
    }

    /* 38.-39. File > Delete of BETA~.TXT: the question, Yes */
    POLL(24 | ('b' << 8), V(0) == 1 && V(1) == 16);
    printf("delete: selected %u (names %#x)\n", V(0), V(1));
    CHECK(V(0) == 1 && V(1) == 16);
    step(38);
    POLL(39, V(0));
    printf("delete: question %u\n", V(0));
    CHECK(V(0));
    Shot(39);
    step(39 | (1 << 8));
    POLL(39, !V(0));
    printf("delete: question gone %u\n", !V(0));
    CHECK(!V(0));
    i = OnDisk("BETA~.TXT", 0);
    printf("delete: BETA~.TXT on the disk %d\n", i);
    CHECK(!i);
    POLL(4, V(1) == 4);
    printf("file operations: files in the window %u\n", V(1));
    CHECK(V(1) == 4);

    /* 40.-43. File > Get Info of BETA.TXT, Cancel */
    POLL(24 | ('b' << 8), V(0) == 1 && V(1) == 2);
    printf("get info: selected %u (names %#x)\n", V(0), V(1));
    CHECK(V(0) == 1 && V(1) == 2);
    step(40);
    POLL(41, V(0) && V(1));
    printf("get info: box %u, name BETA.TXT %u\n", V(0), V(1));
    CHECK(V(0) && V(1));
    Shot(41);
    step(42);
    POLL(43, !V(0));
    printf("get info: box gone %u\n", !V(0));
    CHECK(!V(0));

    /* 44.-46. the menus of the bar opened and closed, BETA.TXT selected */
    for (m = 0; m < 7; m++) {
	POLL(45 | (m << 8), !V(0));
	step(44 | (m << 8));
	POLL(45 | (m << 8), V(0));
	printf("menu %d: up %u\n", m, V(0));
	CHECK(V(0));
	Shot(50 + m);
	step(46 | (m << 8));
	POLL(45 | (m << 8), !V(0));
	printf("menu %d: gone %u\n", m, !V(0));
	CHECK(!V(0));
    }

    /* 60.-64. DOS Room > Create Launcher: PROG.BAT selected, the box
     * with the name of the program and the icons of the token database;
     * a name, arguments and the folder of the program set, OK; the
     * launcher is a launcher file (Appl/Launcher/launcherFile.h, ABI.md
     * 13if) in DOCUMENT with the data of the box */
    POLL(24 | ('p' << 8), V(0) == 1 && V(1) == 0x40);
    printf("create launcher: selected %u (names %#x)\n", V(0), V(1));
    CHECK(V(0) == 1 && V(1) == 0x40);
    step(60);
    POLL(61, V(0) && V(1));
    printf("create launcher: box %u, name prog %u, icons %u, args %#x, "
	   "ask on return %#x, no args text %u\n", V(0), V(1), V(2), V(3),
	   V(4), V(5));
    CHECK(V(0) && V(1) && V(2));
    CHECK(V(3) == 0x40 && V(4) == 0x80 && V(5));
    Shot(61);
    POLL(62, V(0));
    step(63);
    POLL(64, !V(0));
    printf("create launcher: box gone %u\n", !V(0));
    CHECK(!V(0));
    {
	LauncherFileData *d = (LauncherFileData *) malloc(sizeof(*d));
	word err = 1;
	GeodeToken tok, cr;
	word ft = 0;
	FileHandle fh = 0;

	for (m = 0; m < 200 && !fh; m++) {
	    FileSetStandardPath(SP_DOCUMENT);
	    fh = FileOpen("MYPROG", FILE_ACCESS_R | FILE_DENY_NONE);
	    if (!fh)
		TimerSleep(5);
	}
	printf("create launcher: MYPROG opened %d\n", fh != 0);
	CHECK(fh != 0);
	if (fh) {
	    err = LauncherFileRead(fh, d);
	    memset(&tok, 0, sizeof(tok));
	    memset(&cr, 0, sizeof(cr));
	    CHECK(!FileGetHandleExtAttributes(fh, FEA_FILE_TYPE, &ft,
					      sizeof(ft)));
	    CHECK(!FileGetHandleExtAttributes(fh, FEA_TOKEN, &tok,
					      sizeof(tok)));
	    CHECK(!FileGetHandleExtAttributes(fh, FEA_CREATOR, &cr,
					      sizeof(cr)));
	    FileClose(fh, FALSE);
	}
	printf("create launcher: read %u, type %u, token %.4s/%u, creator "
	       "%.4s/%u\n", err, ft, tok.GT_chars, tok.GT_manufID,
	       cr.GT_chars, cr.GT_manufID);
	CHECK(!err && ft == GFT_DATA);
	CHECK(!memcmp(cr.GT_chars, "LAUN", 4) &&
	      cr.GT_manufID == MANUFACTURER_ID_GEOWORKS);
	CHECK(!memcmp(tok.GT_chars, "DLCH", 4) &&
	      tok.GT_manufID == MANUFACTURER_ID_DOS_LAUNCHER);
	if (!err) {
	    printf("create launcher: flags %#x, file \"%s\", args \"%s\", "
		   "directory \"%s\", disk save %u\n", d->LFD_flags,
		   d->LFD_launchFile, d->LFD_arguments,
		   d->LFD_workingDirectory, d->LFD_diskSaveSize);
	    CHECK(d->LFD_flags == LDF_ARGS_SET);
	    CHECK(!strcmp(d->LFD_arguments, "-x one"));
	    CHECK(strlen(d->LFD_launchFile) > 8 &&
		  !strcmp(d->LFD_launchFile + strlen(d->LFD_launchFile) - 9,
			  "\\PROG.BAT"));
	    CHECK(d->LFD_diskSaveSize != 0);
	    CHECK(d->LFD_customText[0]);
	}
	free(d);
    }

    /* 60.-64. Edit Launcher: MYPROG (in the window, selected by its
     * first letter) read back into the box, the arguments changed */
    POLL(4, V(1) == 5);
    POLL(24 | ('m' << 8), V(0) == 1 && V(1) == 0x80);
    printf("edit launcher: selected %u (names %#x)\n", V(0), V(1));
    CHECK(V(0) == 1 && V(1) == 0x80);
    step(60 | (1 << 8));
    POLL(61 | (1 << 8), V(0) && V(1));
    printf("edit launcher: box %u, name myprog %u, icons %u, args %#x, "
	   "ask on return %#x, args text %u\n", V(0), V(1), V(2), V(3), V(4),
	   V(5));
    CHECK(V(0) && V(1) && V(2));
    CHECK(V(3) == LDF_ARGS_SET && V(4) == 0 && V(5));
    Shot(62);
    POLL(62 | (1 << 8), V(0));
    step(63);
    POLL(64, !V(0));
    printf("edit launcher: box gone %u\n", !V(0));
    CHECK(!V(0));
    {
	LauncherFileData *d = (LauncherFileData *) malloc(sizeof(*d));
	word err = 1;
	FileHandle fh = 0;

	for (m = 0; m < 200; m++) {
	    FileSetStandardPath(SP_DOCUMENT);
	    fh = FileOpen("MYPROG", FILE_ACCESS_R | FILE_DENY_NONE);
	    if (fh) {
		err = LauncherFileRead(fh, d);
		FileClose(fh, FALSE);
		if (!err && !strcmp(d->LFD_arguments, "-y two"))
		    break;
	    }
	    TimerSleep(5);
	}
	printf("edit launcher: read %u, args \"%s\"\n", err,
	       err ? "" : d->LFD_arguments);
	CHECK(!err && !strcmp(d->LFD_arguments, "-y two"));
	free(d);
    }

#ifdef GM_LAUNCH
    {
	/* the launcher geode of the 16-bit GEOS read as a launcher file
	 * (the master launcher: ask before returning, no arguments, no
	 * program, all strings empty) */
	LauncherFileData *d = (LauncherFileData *) malloc(sizeof(*d));
	FileHandle fh;
	word err = 1;

	FileSetStandardPath(SP_PRIVATE_DATA);
	fh = FileOpen("LAUNCH16.GEO", FILE_ACCESS_R | FILE_DENY_NONE);
	if (fh) {
	    err = LauncherFileRead(fh, d);
	    FileClose(fh, FALSE);
	}
	printf("16-bit launcher: read %u, flags %#x, program \"%s\", "
	       "arguments \"%s\", custom text %u, disk save %u\n", err,
	       err ? 0 : d->LFD_flags, err ? "?" : d->LFD_launchFile,
	       err ? "?" : d->LFD_arguments, err ? 0 : d->LFD_customText[0],
	       err ? 0 : d->LFD_diskSaveSize);
	CHECK(!err && d->LFD_flags == (LDF_PROMPT_USER | LDF_NO_ARGS));
	CHECK(!d->LFD_launchFile[0] && !d->LFD_arguments[0] &&
	      !d->LFD_workingDirectory[0] && !d->LFD_customText[0] &&
	      !d->LFD_diskSaveSize);
	free(d);
    }
#endif

#ifdef GM_LAUNCH
    {
	/* the launcher file made to run the command interpreter (no
	 * program, no disk): what the default launcher does */
	LauncherFileData *d = (LauncherFileData *) malloc(sizeof(*d));
	FileHandle fh;
	word err = 1;

	FileSetStandardPath(SP_DOCUMENT);
	fh = FileOpen("MYPROG", FILE_ACCESS_RW | FILE_DENY_NONE);
	if (fh) {
	    err = LauncherFileRead(fh, d);
	    if (!err) {
		d->LFD_launchFile[0] = 0;
		d->LFD_workingDirectory[0] = 0;
		d->LFD_diskSaveSize = 0;
		d->LFD_flags = LDF_ARGS_SET;
		err = LauncherFileWrite(fh, d);
	    }
	    FileClose(fh, FALSE);
	}
	CHECK(!err);
	free(d);
    }
    /* 65. File > Open on the launcher file: the launcher application is
     * started with it as its data file, runs the command interpreter
     * (dxshell writes its mark: the arguments of the launcher file) and
     * quits */
    POLL(24 | ('m' << 8), V(0) == 1 && V(1) == 0x80);
    step(65);
    {
	const char *mark = getenv("DXSHELL_MARK");
	char line[256];
	int got = 0, ran = 0;

	for (m = 0; m < 400 && !got; m++) {
	    FILE *f = mark ? fopen(mark, "r") : NULL;

	    if (f) {
		ran = 0;
		while (fgets(line, sizeof(line), f)) {
		    if (!strncmp(line, "dxshell ran", 11))
			ran = 1;
		    if (strstr(line, "-y two"))
			got = 1;
		}
		fclose(f);
	    }
	    if (!got)
		TimerSleep(5);
	}
	printf("open launcher: the interpreter ran %d, with the arguments "
	       "of the file %d\n", ran, got);
	CHECK(ran && got);
    }
#endif

    /* 9.-10. the folder window closed */
    step(9);
    POLL(10, !V(0));
    printf("folder closed: window %u\n", V(0));
    CHECK(!V(0));

    /* 11.-12. Tree > Show Tree Window: the tree of the drive, scanned
     * one level below the root (DOCUMENT, WORLD; not yet SUB) */
    step(11);
    POLL(12, V(0) && V(2) && (V(1) & TIDM_SCANNED));
    printf("tree: window %u, mode %#x, entries %u, names %#x, "
	   "DOCUMENT level %u\n", V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0));
    CHECK(V(1) & TIDM_OUTLINE);
    CHECK((V(3) & 3) == 3);
    CHECK(!(V(3) & 4));
    CHECK(V(4) == 1);
    Shot(12);

    /* 13. Tree > Expand All: SUB (in DOCUMENT) too */
    step(13);
    printf("expand all: entries %u, names %#x\n", V(2), V(3));
    CHECK(V(3) == 7);
    Shot(13);

    /* 14.-15. the tree window closed */
    step(14);
    POLL(15, !V(0));
    printf("tree closed: window %u\n", V(0));
    CHECK(!V(0));

    /* 20.-22. quit (File > Exit): asked to confirm, GeoManager goes */
    step(20);
    POLL(21, V(0));
    printf("quit: confirm box %u\n", V(0));
    CHECK(V(0));
    Shot(21);
    step(22);
    WAIT_FOR(!Find("manager "));
    printf("quit: GeoManager gone %u\n", !Find("manager "));
    CHECK(!Find("manager "));

    printf("geode checks: %u, failed %u (first at gmtest.goc line %u)\n",
	   st->GMTS_checks, st->GMTS_fails, st->GMTS_failLine);
    for (i = 0; i < st->GMTS_fails && i < 32; i++)
	printf("  failed: gmtest.goc line %u\n", st->GMTS_failLines[i]);
    CHECK(!st->GMTS_fails);

    /* the driver goes; GeoManager was the last application: the UI shuts
     * down by itself */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("gmtest  "));
    CHECK(!Find("gmtest  "));
    WAIT_FOR(!Find("ui      "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
