#define _GNU_SOURCE		/* (setenv) */
/*
 * test_navigate.c -- the navigation library (Library/Navigate): the process
 * geode navtest (Geode/navtest.goc) has a NavigateControl in an application
 * that is its own output: the history (insert, back, forward, home page,
 * an entry after going back), what the output is told, the page requests,
 * the state block and its copy.  Port32/ABI.md 13fm.
 */
#include "kernelC.h"
#include "ghal.h"
#include <driver.h>
#include <system.h>
#include <initfile.h>
#include <sysstats.h>
#include <stdlib.h>

#include <stdio.h>
#include <string.h>

#define EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(ansic) X(math) X(navigate) X(navtest)

#define DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
EMBEDDED(DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as navtest.goc */
typedef struct {
    GeodeHandle	NTS_process;
    word	NTS_attached;
    word	NTS_checks, NTS_fails, NTS_failLine;
    word	NTS_failLines[8];
    word	NTS_info[12];
} NTState;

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

#define GEODE	0x2340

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

static GeodeHandle Find(const char *name)
{
    return GeodeFind(name, GEODE_NAME_SIZE, 0, 0);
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

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = navtest\r\n"
	"[screen 0]\r\ndriver = hostvid\r\n"
	"device = Host Display: 640x480\r\n"
	"[input]\r\nkeyboardOnly = false\r\n"
	"[uiFeatures]\r\nexpressOptions = 4041\r\n"
	"launchModel = 2\r\nlaunchLevel = 3\r\nwindowOptions = 2048\r\n"
	"helpOptions = 0\r\n"
	"[motif options]\r\ntaskBarEnabled = false\r\n";
    static const word steps[] = { 10, 11, 12, 13, 20, 21, 22, 23, 24, 25, 26,
				30, 31, 32, 40, 41, 42, 43, 50, 51 };
    GeodeLoadError e;
    char *slash;
    GeodeHandle ui, app;
    NTState *st;
    void (*step)(word);
    int i, j, si;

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
	strcpy(slash + 1, "NVWTOP");
    } else
	strcpy(top, "NVWTOP");
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
    }
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/VIDEO/hostvid.geo", hostvid_geode, hostvid_geode_size);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/STATE", NULL, 0);
    ClearDir("PRIVDATA/STATE");
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("geos.ini", ini, sizeof(ini) - 1);
#define REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    EMBEDDED(REG)
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("navtest "));
    app = Find("navtest ");
    CHECK(app != 0);
    if (!app) {
	GeodeLoad("navtest", GA_PROCESS, 0, 0, 0, &e);
	printf("navtest not up: GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(app, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(app, 1);
    WAIT_FOR(st->NTS_attached);
    CHECK(Find("navigate") != 0);

    for (si = 0; si < (int) (sizeof(steps) / sizeof(steps[0])); si++) {
	word f = st->NTS_fails;

	i = steps[si];
	step((word) i);
	if (i >= 10 && i < 70)
	    TimerSleep(40);		/* the queue of the UI */
	printf("step %d: %u%s\n", i, st->NTS_info[0],
	       st->NTS_fails != f ? "  (failed)" : "");
	if (i >= 20)
	    printf("  info: %x %x %x %x %x %x %x %x %x\n", st->NTS_info[1], st->NTS_info[2],
		   st->NTS_info[3], st->NTS_info[4], st->NTS_info[5], st->NTS_info[6], st->NTS_info[7], st->NTS_info[8], st->NTS_info[9]);
	for (j = 0; j < st->NTS_fails && j < 8; j++)
	    printf("  failed: navtest.goc line %u\n", st->NTS_failLines[j]);
    }
    printf("geode checks: %u, failed %u (first at navtest.goc line %u)\n",
	   st->NTS_checks, st->NTS_fails, st->NTS_failLine);
    CHECK(st->NTS_checks >= 25 && !st->NTS_fails);

    /* quit: sent from here, the geode's code is not under the thread
     * that waits for it */
    CObjMessageP(MF_FORCE_QUEUE, GeodeGetAppObject(app), KMSG_META_QUIT,
		 NULL, 0, NULL, 0);
    WAIT_FOR(!Find("navtest "));
    CHECK(!Find("navtest "));
    { int w_; for (w_ = 0; w_ < 6 && Find("ui      "); w_++) TimerSleep(500); }
    CHECK(!Find("ui      "));
    if (Find("ui      "))
	printf("left: navigate %d motif %d\n", Find("navigate") != 0, Find("motif   ") != 0);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
