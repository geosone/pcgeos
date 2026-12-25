/*
 * test_geofile.c -- GeoFile (Appl/GeoFile), the flat file database
 * application, with the FlatFile library (Library/FlatFile) under it,
 * started as the UI starts an application (as test_geocalc.c): booted
 * with the Motif specific UI on the host video driver, "[ui]
 * execOnStartup = geofile".  The test driver gftest (Geode/gftest.goc), a
 * process of its own, sends GeoFile's objects and its database object
 * what the user would and checks what they do: fields created, records
 * entered and read back, navigation, sort, search, the document saved,
 * closed and opened again, quit.
 *
 * GEOFILE_SHOT=<file with %d>: the screen (640x480) as a PPM at the
 * steps of GEOFILE_SHOT_AT (several separated by commas, "all": every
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

#define GDA_DIRTY	0x0200	/* as gDocC.goh */
#define GDA_UNTITLED	0x0400
#define GF_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(cell) X(parse) X(ssmeta) X(ssheet) \
    X(spline) X(bitmap) X(grobj) X(chart) X(impex) X(ansic) X(ffile) \
    X(geofile) X(gftest) X(pscript) X(filestr) X(eps) \
    X(compress) X(convert)
#define GF_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
GF_EMBEDDED(GF_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as gftest.goc */
typedef struct {
    GeodeHandle	GFTS_process;
    word	GFTS_attached;
    word	GFTS_checks, GFTS_fails, GFTS_failLine;
    word	GFTS_failLines[32];
    word	GFTS_vals[16];
    char	GFTS_text[64];
} GFTState;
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
    const char *f = getenv("GEOFILE_SHOT"), *at = getenv("GEOFILE_SHOT_AT");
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
	"execOnStartup = geofile\r\n"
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
    GFTState *st;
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
	strcpy(slash + 1, "GFTOP");
    } else
	strcpy(top, "GFTOP");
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
    Put("SYSTEM/convert.geo", convert_geode, convert_geode_size);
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
#define GF_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    GF_EMBEDDED(GF_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("geofile "));
    app = Find("geofile ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("gftest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->GFTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->GFTS_vals[i])

    /* 1. up: the primary */
    POLL(1, V(2));
    printf("up: app state %#x, documents %u, primary %u\n", V(0), V(1), V(2));
    CHECK(V(2));
    Shot(1);
    /* 2.-3. a new document: its database object, empty */
    step(2);
    POLL(3, V(0) == 1 && V(1));
    printf("new document: documents %u, database %u, fields %u, records "
	   "%u, layouts %u, mode %u\n", V(0), V(1), V(2), V(3), V(4), V(5));
    CHECK(V(0) == 1 && V(1) && !V(2) && !V(3));
    Shot(3);
    /* 4. three fields: Name, Age, City */
    step(4);
    printf("fields: columns %u %u %u, number of fields %u\n", V(0), V(1),
	   V(2), V(3));
    CHECK(V(3) == 3);
    /* 5.-6. three records entered and read back */
    step(5);
    printf("records: commit results %u %u %u, number of records %u, validation %#x\n", V(0),
	   V(1), V(2), V(3), V(4));
    CHECK(V(3) == 3);
    step(6);
    printf("read back: %u of 9 fields right (first wrong \"%s\")\n", V(0),
	   st->GFTS_text);
    CHECK(V(0) == 9);
    /* 7.-8. sorted: by Name, then by Age descending */
    step(7);
    printf("sort by name: %u of 3 rows in order (add %u, sort %d, first letters %.3s)\n", V(0), V(1), (short) V(2), st->GFTS_text);
    CHECK(V(0) == 3);
    step(8);
    printf("sort by age descending: %u of 3 rows in order\n", V(0));
    CHECK(V(0) == 3);
    /* 9. the marks */
    step(9);
    printf("marks: all %u, none %u, inverted %u\n", V(0), V(1), V(2));
    CHECK(V(0) == 3 && !V(1) && V(2) == 3);
    /* 10. a record deleted */
    step(10);
    printf("delete: records %u\n", V(0));
    CHECK(V(0) == 2);
    /* 11.-13. saved, closed, opened again */
    step(11);
    printf("save: saved %u, attrs %#x\n", V(0), V(1));
    step(12);
    printf("close: result %u, documents %u\n", V(0), V(1));
    step(13);
    printf("reopen: attrs %#x, database %u, fields %u, records %u, ages %u %u, name %u\n", V(6),
	   V(0), V(1), V(2), V(3), V(4), V(5));
    /* the reopened document is dirty, as the original makes it: opening an
     * existing file sends MSG_FFD_SET_CURRENT_MODE_TO_DATA_ENTRY
     * (GFDSetUIForDocument), which writes the GrObjects' locks and the
     * layout's mode into the file (ffDatabaseLayout.goc); the document is
     * clean again when it is saved (step 14) */
    CHECK((V(6) & GDA_DIRTY) && !(V(6) & GDA_UNTITLED));
    Shot(13);
    /* 14. quit (File > Exit): GeoFile goes */
    step(14);
    WAIT_FOR(!Find("geofile "));
    printf("quit: GeoFile gone %u\n", !Find("geofile "));
    CHECK(!Find("geofile "));

    printf("geode checks: %u, failed %u (first at gftest.goc line %u)\n",
	   st->GFTS_checks, st->GFTS_fails, st->GFTS_failLine);
    for (i = 0; i < st->GFTS_fails && i < 32; i++)
	printf("  failed: gftest.goc line %u\n", st->GFTS_failLines[i]);
    CHECK(!st->GFTS_fails);

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("gftest  "));
    CHECK(!Find("gftest  "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
