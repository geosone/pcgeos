/*
 * test_accpntui.c -- the UI classes of the access point library
 * (Library/AccPnt): an AccessPointControl with its list of the access
 * points of a type, in an application (Geode/apuitest.goc) under the Motif
 * specific UI on the host video driver.  The ini file has three access
 * points (two internet ones, one terminal); the steps read the controller's
 * type and selection, select, create (the list gets the new item) and
 * delete an access point (another one is selected).
 */
#define _GNU_SOURCE		/* (setenv) */
#include "kernelC.h"
#include <initfile.h>
#include <system.h>
#include <sysstats.h>
#include "ghal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CF_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(accpnt) X(apuitest) X(ansic) X(math)
#define CF_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
CF_EMBEDDED(CF_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as apuitest.goc */
typedef struct {
    GeodeHandle	APUS_process;
    word	APUS_attached;
    word	APUS_checks, APUS_fails, APUS_failLine;
    word	APUS_failLines[16];
    word	APUS_vals[8];
} APUState;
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

/* the files of an earlier run gone from a directory of the top */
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
	"execOnStartup = apuitest\r\n"
	"[screen 0]\r\ndriver = hostvid\r\n"
	"device = Host Display: 640x480\r\n"
	"[input]\r\nkeyboardOnly = false\r\n"
	"[uiFeatures]\r\nexpressOptions = 4041\r\n"
	"launchModel = 2\r\nlaunchLevel = 3\r\nwindowOptions = 2048\r\n"
	"helpOptions = 0\r\n"
	"[motif options]\r\ntaskBarEnabled = false\r\n"
	"[accpnt]\r\ncontents = {\r\n00010001\r\n00020001\r\n00030002\r\n}\r\n"
	"prevID = 3\r\n"
	"[accessPoint0001]\r\nname = Home\r\n"
	"[accessPoint0002]\r\nname = Work\r\n"
	"[accessPoint0003]\r\nname = Term\r\n";
    GeodeLoadError e;
    char *slash;
    GeodeHandle ui, app;
    APUState *st;
    void (*step)(word);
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
	strcpy(slash + 1, "APUTOP");
    } else
	strcpy(top, "APUTOP");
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
#define CF_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    CF_EMBEDDED(CF_REG)
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("apuitest"));
    app = Find("apuitest");
    CHECK(app != 0);
    if (!app) {
	GeodeLoad("apuitest", GA_PROCESS, 0, 0, 0, &e);
	printf("apuitest not up: GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(app, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(app, 1);
    WAIT_FOR(st->APUS_attached);
#define V(i)	(st->APUS_vals[i])
    /* 1. up: the type, the first access point selected */
    for (i = 0; i < 200; i++) {
	step(1);
	if (V(1))
	    break;
	TimerSleep(5);
    }
    printf("up: type %u, selections %u, selected %u\n", V(0), V(1), V(2));
    CHECK(V(0) == 1 && V(1) == 1 && V(2) == 1);
    /* 2. select the second */
    step(2);
    printf("select: %u, selections %u, multiple %u (%u)\n", V(0), V(1),
	   V(2), V(3));
    CHECK(V(0) == 2 && V(1) == 1 && V(2) == 1 && V(3) == 2);
    /* 3. a new access point */
    step(3);
    printf("create: id %u, selected %u\n", V(0), V(1));
    CHECK(V(0) == 4 && V(1) == 4);
    /* 4. deleted */
    step(4);
    printf("delete: id %u, now %u, selections %u\n", V(0), V(1), V(2));
    CHECK(V(0) == 4 && (V(1) == 1 || V(1) == 2) && V(2) == 1);
    printf("app checks: %u, failed %u (first at line %u)\n",
	   st->APUS_checks, st->APUS_fails, st->APUS_failLine);
    CHECK(!st->APUS_fails);

    CObjMessageP(MF_FORCE_QUEUE, GeodeGetAppObject(app), KMSG_META_QUIT,
		 NULL, 0, NULL, 0);
    WAIT_FOR(!Find("apuitest"));
    CHECK(!Find("apuitest"));
    WAIT_FOR(!Find("ui      "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
