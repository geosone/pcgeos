/*
 * test_kerr.c -- the Kernel Error Tester (Appl/Test/KernelErrorTest,
 * kerr.app, ABI.md 13im), started as the UI starts an application: booted
 * with the Motif specific UI on the host video driver, "[ui] execOnStartup
 * = kerr".  The test driver kerrtest (Geode/kerrtest.goc) sends the
 * messages of the tester's triggers; what the kernel does about the error
 * is seen by this program's hooks, one scenario per run:
 *
 *   test_kerr <step> <what>
 *     fatal <KernelFatalError name>: the kernel's fatal error (a hook of
 *         kernelFatalHook ends the run with the verdict);
 *     fault <kinds>: a processor exception the GHAL reports (the
 *         handler of ghal_fault_set_handler: ACCESS, DIVIDE, ILLEGAL,
 *         BREAKPOINT; several separated by '|' where hosts differ);
 *     notify <flags> <n>: SysNotify (kernelSysNotifyHook) with the flags
 *         (hex) and n strings; the strings are "String # 1", "String # 2"
 *         (the tester's), or, with n 9, the tester's own notification
 *         that a host has no such exception.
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
#include <unistd.h>

#define KT_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(kerr) X(kerrtest) X(compress)
#define KT_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
KT_EMBEDDED(KT_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as kerrtest.goc */
typedef struct {
    GeodeHandle	KTS_process;
    word	KTS_attached;
} KTState;

static int fails;
static const char *expect = "";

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

static void Verdict(int ok)
{
    printf(ok ? "all passed\n" : "FAILED\n");
    fflush(stdout);
#ifdef __DJGPP__
    /* _exit skips the atexit hooks that give the real-mode callbacks, the
     * timer and the PIT back: on DOS the next interrupt then ran into a
     * callback that was gone (a GPF in RMCB after "all passed") */
    ghal_exit(ok ? GHAL_EXIT_NORMAL : GHAL_EXIT_ERROR);
#else
    _exit(ok ? 0 : 1);
#endif
}

/* the kernel's fatal error: the run ends here (the hook does not return) */
static void OnFatal(KernelFatalError code)
{
    printf("fatal error: %s\n", KernelFatalErrorName(code));
    Verdict(!strcmp(KernelFatalErrorName(code), expect));
}

static void OnFault(const ghal_fault_info *info)
{
    static const char *const names[] = {
	"ACCESS", "DIVIDE", "ILLEGAL", "BREAKPOINT", "FPU"
    };
    const char *n = names[info->kind];

    printf("fault: %s\n", n);
    Verdict(strstr(expect, n) != NULL);
}

/* SysNotify: what was asked, for the main thread to check */
static volatile int notified;
static word notifyFlags;
static char notifyS1[64], notifyS2[64];

static word OnNotify(word flags, const char *s1, const char *s2)
{
    notifyFlags = flags;
    snprintf(notifyS1, sizeof(notifyS1), "%s", s1 ? s1 : "(null)");
    snprintf(notifyS2, sizeof(notifyS2), "%s", s2 ? s2 : "(null)");
    notified = 1;
    return SNF_CONTINUE;
}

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
	"execOnStartup = kerr\r\n"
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
    KTState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    int what, nstr = 0;
    const char *kind;

    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc < 4) {
	printf("usage: test_kerr <step> fatal|fault|notify <expected> [n]\n");
	return 2;
    }
    what = atoi(argv[1]);
    kind = argv[2];
    expect = argv[3];
    if (argc > 4)
	nstr = atoi(argv[4]);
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
	strcpy(slash + 1, "KETOP");
    } else
	strcpy(top, "KETOP");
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
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    /* the tester's "foo" (the unrecoverable read) is made in the top */
    Put("geos.ini", ini, sizeof(ini) - 1);
#define KT_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    KT_EMBEDDED(KT_REG)
    if (!strcmp(kind, "fatal"))
	kernelFatalHook = OnFatal;
    else if (!strcmp(kind, "fault"))
	CHECK(ghal_fault_set_handler(OnFault) == GHAL_OK);
    else
	kernelSysNotifyHook = OnNotify;
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    WAIT_FOR(Find("kerr    "));
    app = Find("kerr    ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("kerrtest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->KTS_attached);
    /* let the tester's application come up before it is told to fail */
    TimerSleep(120);
    printf("step %d (%s, expecting %s)\n", what, kind, expect);
    step(what);
    if (strcmp(kind, "notify")) {
	/* the hook or the handler ends the run; the end of the wait is
	 * the failure */
	WAIT_FOR(0);
	TimerSleep(300);
	printf("nothing happened\n");
	Verdict(0);
    }
    WAIT_FOR(notified);
    printf("SysNotify: flags %04x, \"%s\", \"%s\"\n", notifyFlags, notifyS1,
	   notifyS2);
    CHECK(notified);
    CHECK(notifyFlags == (word) strtoul(expect, NULL, 16));
    if (nstr == 1)
	CHECK(!strcmp(notifyS1, "String # 1") && !strcmp(notifyS2, "(null)"));
    else if (nstr == 2)
	CHECK(!strcmp(notifyS1, "String # 1") &&
	      !strcmp(notifyS2, "String # 2"));
    else if (nstr == 9)
	CHECK(notifyS2[0] && strstr(notifyS2, "no such processor exception"));
    /* quit: the tester goes, and the UI shuts down */
    step(20);
    WAIT_FOR(!Find("kerr    "));
    CHECK(!Find("kerr    "));
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("kerrtest"));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
