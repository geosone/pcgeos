/*
 * test_instf.c -- the Universal Installer (Appl/Install/Instf, install.app)
 * started as the UI starts an application (as test_pdfvu.c): booted with the
 * Motif specific UI on the host video driver, "[ui] execOnStartup = install".
 * The test driver iftest (Geode/iftest.goc) makes an install document the
 * way the DOS16 Install Creator wrote it (byte by byte at the DOS16
 * offsets: the 822-byte map block, two 309-byte entries, the files in
 * HugeArrays of 512-byte elements), opens it in the installer, presses
 * Install and answers the box at the end.  This program then looks at the
 * host files: DOCUMENT/INSTTEST holds the DOS file (1000 bytes, native)
 * and the GEOS file (the 256-byte header of DOS16, then the data), and the
 * driver has looked at them through the GEOS file system (name, type,
 * release, protocol, tokens, notes, data).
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

#define IF_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) X(color) \
    X(spool) X(math) X(ansic) X(instf) X(iftest)
#define IF_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
IF_EMBEDDED(IF_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as iftest.goc */
typedef struct {
    GeodeHandle	IFTS_process;
    word	IFTS_attached;
    word	IFTS_checks, IFTS_fails, IFTS_failLine;
    word	IFTS_failLines[32];
    word	IFTS_vals[16];
} IFTState;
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

/* the bytes of a host file (-1: not there) */
static long ReadHost(const char *rel, unsigned char *buf, long max)
{
    char path[400];
    FILE *f;
    long n;

    snprintf(path, sizeof(path), "%s%c%s", top, sep, rel);
    f = fopen(path, "rb");
    if (!f)
	return -1;
    n = (long) fread(buf, 1, max, f);
    fclose(f);
    return n;
}

static unsigned char DataByte(unsigned seed, unsigned i)
{
    return (unsigned char) (i * 7 + seed);
}

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = install\r\n"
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
	"[spool]\r\nhostPrinters = false\r\n";
    GeodeLoadError e;
    char *slash;
    GeodeHandle app, drv;
    IFTState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    int i;
    static unsigned char buf[2000];
    long n;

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
	strcpy(slash + 1, "IFTOP");
    } else
	strcpy(top, "IFTOP");
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
    }
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/spool.geo", spool_geode, spool_geode_size);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/SPOOL", NULL, 0);
    Put("PRIVDATA/STATE", NULL, 0);
    Put("PRIVDATA/WASTE", NULL, 0);
    ClearDir("PRIVDATA/STATE");
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    ClearDir("DOCUMENT");
    ClearDir("DOCUMENT/INSTTEST");
    Put("geos.ini", ini, sizeof(ini) - 1);
#define IF_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    IF_EMBEDDED(IF_REG)
    /* (the UI loads the application by its geode name) */
    GeodeRegisterImage("install", instf_geode, instf_geode_size);

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    CHECK((GeodeHandle) SysGetInfo(SGIT_UI_PROCESS) != 0);
    WAIT_FOR(Find("install "));
    app = Find("install ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("iftest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->IFTS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(30); step(s); } } while (0)
#define V(i)	(st->IFTS_vals[i])

    /* 1. up: the primary */
    POLL(1, V(2));
    printf("up: app state %#x, documents %u, primary %u\n", V(0), V(1), V(2));
    CHECK(V(2));
    /* 2. the install document made, 3. opened, 4. its two entries */
    step(2);
    CHECK(V(0));
    step(3);
    POLL(4, V(0) && V(1) && V(2) == 2);
    printf("document: open %u, entries %u\n", V(1), V(2));
    CHECK(V(0) && V(1) && V(2) == 2);
    /* 5. Install, 6. the box at the end, 7. answered */
    step(5);
    POLL(6, V(0));
    printf("install done box up: %u\n", V(0));
    CHECK(V(0));
    step(7);
    TimerSleep(30);
    /* 8. the files, seen by the GEOS file system */
    step(8);
    for (i = 0; i < 14; i++)
	printf("  file check %d: %u\n", i, V(i));
    for (i = 0; i < 14; i++)
	CHECK(V(i));
    /* and by the host */
    n = ReadHost("DOCUMENT/INSTTEST/HELLO.TXT", buf, sizeof(buf));
    printf("host HELLO.TXT: %ld bytes\n", n);
    CHECK(n == 1000);
    for (i = 0; i < n && i < 1000; i++)
	if (buf[i] != DataByte(3, i)) {
	    CHECK(0);
	    break;
	}
    n = ReadHost("DOCUMENT/INSTTEST/INSTDATA.000", buf, sizeof(buf));
    printf("host GEOS file: %ld bytes\n", n);
    CHECK(n == 256 + 700);
    if (n == 256 + 700) {
	CHECK(buf[0] == ('G' | 0x80) && buf[1] == 'E' &&
	      buf[2] == ('A' | 0x80) && buf[3] == 'S');
	for (i = 0; i < 700; i++)
	    if (buf[256 + i] != DataByte(9, i)) {
		CHECK(0);
		break;
	    }
    }
    /* 9. document closed, 10. quit */
    step(9);
    CHECK(V(0) == 0);
    step(10);
    WAIT_FOR(!Find("install "));
    printf("quit: Installer gone %u\n", !Find("install "));
    CHECK(!Find("install "));

    printf("geode checks: %u, failed %u (first at iftest.goc line %u)\n",
	   st->IFTS_checks, st->IFTS_fails, st->IFTS_failLine);
    for (i = 0; i < st->IFTS_fails && i < 32; i++)
	printf("  failed: iftest.goc line %u\n", st->IFTS_failLines[i]);
    CHECK(!st->IFTS_fails);

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("iftest  "));
    CHECK(!Find("iftest  "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
