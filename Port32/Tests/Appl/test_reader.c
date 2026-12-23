#define _GNU_SOURCE		/* (setenv) */
/*
 * test_reader.c -- Book Reader (Appl/Reader, reader.geo), started as the
 * UI starts an application: booted with the Motif specific UI on the
 * host video driver, "[ui] execOnStartup = reader".  The test driver
 * rdtest (Geode/rdtest.goc), a process of its own, looks at the
 * application and sends its objects what the user would (Port32/ABI.md
 * 13fb): up with the view, the controllers and the primary; the token of
 * the book files the process installs; a book of two pages loaded into
 * the view (history of one entry, the first page), a page turned (two
 * entries, the second page); the classed event of the special hyperlinks
 * sent to the process reaching the navigation controller (back to the
 * first page) and one of another class leaving it alone; the state the
 * process hands the state file (the history, the controller lets go of
 * it); quit.
 */
#include "kernelC.h"
#include <initfile.h>
#include <sysstats.h>
#include <system.h>
#include "ghal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RD_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(compress) X(conview) X(reader) \
    X(rdtest)
#define RD_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
RD_EMBEDDED(RD_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as rdtest.goc */
typedef struct {
    GeodeHandle	RDS_process;
    word	RDS_attached;
    word	RDS_checks, RDS_fails, RDS_failLine;
    word	RDS_failLines[16];
    word	RDS_vals[12];
} RDState;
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

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = reader\r\n"
	"[screen 0]\r\ndriver = hostvid\r\n"
	"device = Host Display: 640x480\r\n"
	"[input]\r\nkeyboardOnly = false\r\n"
	"[uiFeatures]\r\nexpressOptions = 4041\r\n"
	"docControlOptions = 0\r\nlaunchOptions = 32768\r\n"
	"launchModel = 2\r\nlaunchLevel = 3\r\nwindowOptions = 2048\r\n"
	"helpOptions = 0\r\n"
	"[motif options]\r\ntaskBarEnabled = false\r\n"
	"[spool]\r\nhostPrinters = false\r\n";
    GeodeLoadError e;
    char *slash;
    GeodeHandle ui, app, drv;
    RDState *st;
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
	strcpy(slash + 1, "RDTOP");
    } else
	strcpy(top, "RDTOP");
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
    /* the token database of the run before: the book token is not in it */
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cPRIVDATA%cToken Database", top, sep,
		 sep);
	(void) ghal_fs_delete(path);
    }
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("geos.ini", ini, sizeof(ini) - 1);
#define RD_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    RD_EMBEDDED(RD_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("reader  "));
    app = Find("reader  ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("rdtest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->RDS_attached);

#define V(i)	(st->RDS_vals[i])
#define STEP(s)	do { step(s); TimerSleep(40); } while (0)

    /* 10. up */
    TimerSleep(60);
    STEP(10);
    printf("up: state %x, primary %u, view class %u, nav class %u, token %u,"
	   " history %x\n", V(0) == 10 ? V(0) : 0, V(1), V(2), V(3), V(4),
	   V(5));
    CHECK(V(1) && V(2) && V(3) && V(4) && V(5) == 0xff);

    /* 20-22. a book of two pages: the first, one entry; a page turned */
    STEP(20);
    printf("load: error %u\n", V(1));
    CHECK(V(1) == 0);
    STEP(21);
    printf("first page: history %x, text %x\n", V(1), V(2));
    CHECK(V(1) == 0x0100 && V(2) == 0x10a);
    STEP(22);
    printf("page turned: history %x, text %x\n", V(1), V(2));
    CHECK(V(1) == 0x0201 && V(2) == 0x20b);

    /* 30-32. the classed event of the special hyperlinks */
    STEP(30);
    STEP(31);
    printf("classed event: history %x, text %x\n", V(1), V(2));
    CHECK(V(1) == 0x0200 && V(2) == 0x10a);
    STEP(32);
    printf("other class: history %x\n", V(1));
    CHECK(V(1) == 0x0200);

    /* 40. the state of the application: the history */
    STEP(40);
    printf("state: block %u, history left %u\n", V(1), V(2));
    CHECK(V(1) == 1 && V(2) == 0);

    printf("geode checks: %u, failed %u (first at rdtest.goc line %u)\n",
	   st->RDS_checks, st->RDS_fails, st->RDS_failLine);
    for (i = 0; i < st->RDS_fails && i < 16; i++)
	printf("  failed: rdtest.goc line %u\n", st->RDS_failLines[i]);
    CHECK(!st->RDS_fails);

    /* quit: the reader goes (its process frees the history), the UI with it */
    CObjMessageP(MF_FORCE_QUEUE, GeodeGetAppObject(app), KMSG_META_QUIT,
		 NULL, 0, NULL, 0);
    WAIT_FOR(!Find("reader  "));
    printf("quit: reader gone %u\n", !Find("reader  "));
    CHECK(!Find("reader  "));

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("rdtest  "));
    CHECK(!Find("rdtest  "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
