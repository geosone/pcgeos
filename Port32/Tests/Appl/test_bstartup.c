/*
 * test_bstartup.c -- the Graphical Setup of the Bullet (Appl/Startup/
 * BStartup, bstartup.app) started the way the system starts the
 * startup application: a geos.ini of its own with "[system]
 * continueSetup = true", the UI loads the application instead of going
 * on with its startup (Library/User/User/userMain.goc).  A product
 * installs its startup application where the UI looks for it
 * (SYSTEM/SYSAPPL, "setup.geo": the long name of both is "Graphical
 * Setup").  The screen is touched as the pen of the Bullet touches it,
 * through the input manager (the pointer to the position, the button
 * pressed and released); the test driver bstest (Geode/bstest.goc)
 * reads which screens are up (Port32/ABI.md 13hl):
 *
 *   the welcome screen, a touch; the calibration of the pen digitizer,
 *   four touches, the thank-you screen with its quit button, a touch
 *   in the button (the pen is calibrated: "[system] penCalibrated");
 *   the date and time, its OK; the "Thank you" box, ENTER: the UI goes
 *   on (the clipboard file made), the startup is gone, "[system]
 *   continueSetup" false in the .ini on the host.
 *
 * With the argument "calibrated", penCalibrated is true in the .ini
 * before: the welcome touch ends the startup at once.
 *
 * The host's pointer driver has no digitizer: its calibration functions
 * are refused and the screen emulates the Zoomer as the asm's PC
 * emulation does.  The real display is never switched, no sound
 * (GEOS_AUDIO=null), no printer is touched ("[spool] hostPrinters").
 *
 * BSTART_SHOT=<file with %d>: the screen (640x480) as a PPM at the steps
 * of BSTART_SHOT_AT (several separated by commas, "all").
 */
#define _GNU_SOURCE		/* (setenv) */
#include "kernelC.h"
#include <initfile.h>
#include <sysstats.h>
#include <system.h>
#include "ghal.h"
#include <Internal/im.h>
#include <input.h>
#include <geosdriver.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define BS_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(spell) X(config) X(bstest) \
    X(compress)
#define BS_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
BS_EMBEDDED(BS_DECL)
BS_DECL(bstartup)
BS_DECL(hostmse)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as bstest.goc */
typedef struct {
    GeodeHandle	BSTS_process;
    word	BSTS_attached;
    word	BSTS_checks, BSTS_fails, BSTS_failLine;
    word	BSTS_failLines[32];
    word	BSTS_vals[16];
} BSTState;
static int fails;

/* the bits of the screens, bstest's step 1 */
#define S_WELCOME	1
#define S_CALIBRATION	2
#define S_TIME_DATE	4

/* VisScreenState (bstartupInt.goh) */
#define VSS_EMULATE	0x0002
#define VSS_QUIT	0x0008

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

static void Path(char *path, size_t size, const char *rel)
{
    char *p;

    snprintf(path, size, "%s%c%s", top, sep, rel);
    for (p = path; *p; p++)
	if (*p == '/')
	    *p = sep;
}

static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300];
    ghal_file *f;
    size_t done = 0;

    Path(path, sizeof(path), rel);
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

    Path(path, sizeof(path), dirName);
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

/* the clipboard file in PRIVDATA: "Clipboard" where the host keeps
 * long names, its 8.3 DOS name (CLIPBOAR.*) on a DOS host */
static int HasClipboard(void)
{
    char path[300], name[260];
    ghal_dir *dir;
    ghal_fs_info info;
    int found = 0;

    Path(path, sizeof(path), "PRIVDATA");
    if (ghal_fs_opendir(path, &dir) != GHAL_OK)
	return 0;
    while (!found &&
	   ghal_fs_readdir(dir, name, sizeof(name), &info) == GHAL_OK)
	found = !strncasecmp(name, "clipboar", 8);
    ghal_fs_closedir(dir);
    return found;
}

/* a file of the top read back (at most size bytes): its length, -1 if
 * there is none */
static long Get(const char *rel, unsigned char *buf, size_t size)
{
    char path[300];
    ghal_file *f;
    size_t done = 0;

    Path(path, sizeof(path), rel);
    if (ghal_fs_open(path, GHAL_FS_READ, &f) != GHAL_OK)
	return -1;
    ghal_fs_read(f, buf, size, &done);
    ghal_fs_close(f);
    return (long) done;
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
    const char *f = getenv("BSTART_SHOT"), *at = getenv("BSTART_SHOT_AT");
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

/* (Input/Char: VC_ENTER of the control set) */
#define ENTER	0xff0d

static BSTState *st;
static void (*step)(word);
static void (*Key)(word);
#define V(i)	(st->BSTS_vals[i])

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

/* the pen touches the screen at x, y, and is lifted (the Bullet's pen
 * is the mouse's button 0 here) */
static void Touch(word x, word y)
{
    static word now = 30000;

    ToIM(MSG_IM_PTR_CHANGE, x, y, PI_absX | PI_absY);
    TimerSleep(2);
    now += 1000;
    ToIM(MSG_IM_BUTTON_CHANGE, now, 0, BUTTON_0 | BI_PRESS);
    TimerSleep(2);
    now += 100;
    ToIM(MSG_IM_BUTTON_CHANGE, now, 0, BUTTON_0);
}


/* the screens up once all of want are (the notification's flag in
 * V(1)) */
static word WaitScreens(int want, int notification)
{
    int i;

    for (i = 0; i < 400; i++) {
	step(1);
	if ((V(0) & want) == want && (!notification || V(1)))
	    return V(0);
	TimerSleep(3);
    }
    printf("  (screens 0x%x, notification %u)\n", V(0), V(1));
    return V(0);
}

static int Up(int want, const char *what, int shot)
{
    word m = WaitScreens(want, 0);

    printf("%s: screens 0x%x\n", what, m);
    Shot(shot);
    return (m & want) == want;
}

/* "[system] key" in the .ini on the host, 1 true, 0 false, -1 none */
static int IniBool(const char *key)
{
    static unsigned char file[16384];
    long n = Get("geos.ini", file, sizeof(file) - 1);
    char *p;

    file[n > 0 ? n : 0] = 0;
    p = n > 0 ? strstr((char *) file, key) : NULL;
    if (p)
	p = strchr(p, '=');
    while (p && (*p == '=' || *p == ' '))
	p++;
    if (!p)
	return -1;
    return !strncmp(p, "true", 4);
}

int main(int argc, char **argv)
{
    static const char ini[] =
	"[system]\r\ncontinueSetup = true\r\n%s"
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"[screen 0]\r\ndriver = hostvid\r\n"
	"device = Host Display: 640x480\r\n"
	"[input]\r\nkeyboardOnly = false\r\n"
	/* (the pointer of the host: no digitizer to calibrate) */
	"[mouse]\r\ndriver = hostmse.geo\r\ndevice = Host Pointer\r\n"
	"[motif options]\r\nclickSounds = false\r\n"
	/* (never the host's printers) */
	"[spool]\r\nhostPrinters = false\r\n";
    GeodeLoadError e;
    char *slash;
    GeodeHandle ui, drv;
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    int calibrated = argc > 1 && !strcmp(argv[1], "calibrated");
    word i, px, py, left, topPos;
    word pts[8];
    char iniFile[1024];
    int iniSize;

    setvbuf(stdout, NULL, _IONBF, 0);
    setenv("GEOS_AUDIO", "null", 1);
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
	strcpy(slash + 1, calibrated ? "BSCTOP" : "BSTOP");
    } else
	strcpy(top, calibrated ? "BSCTOP" : "BSTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/compress.geo", compress_geode, compress_geode_size);
    Put("SYSTEM/spool.geo", spool_geode, spool_geode_size);
    /* the startup application: a file of SYSTEM/SYSAPPL, as the UI looks
     * for the Graphical Setup */
    Put("SYSTEM/SYSAPPL", NULL, 0);
    Put("SYSTEM/SYSAPPL/setup.geo", bstartup_geode, bstartup_geode_size);
    Put("SYSTEM/MOUSE", NULL, 0);
    Put("SYSTEM/MOUSE/hostmse.geo", hostmse_geode, hostmse_geode_size);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/SPOOL", NULL, 0);
    Put("PRIVDATA/STATE", NULL, 0);
    ClearDir("PRIVDATA/STATE");
    /* (the clipboard and the token database of an earlier run gone) */
    ClearDir("PRIVDATA");
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    ClearDir("DOCUMENT");
    /* ("[system] penCalibrated = true": the pen calibrated before) */
    iniSize = snprintf(iniFile, sizeof(iniFile), ini,
		       calibrated ? "penCalibrated = true\r\n" : "");
    Put("geos.ini", iniFile, (unsigned long) iniSize);
#define BS_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    BS_EMBEDDED(BS_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("bstartup"));
    printf("bstartup loaded by the UI: %u\n", Find("bstartup") != 0);
    CHECK(Find("bstartup"));
    if (!Find("bstartup"))
	return 1;
    drv = GeodeLoad("bstest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    Key = (void (*)(word)) ProcGetLibraryEntry(drv, 2);
    WAIT_FOR(st->BSTS_attached);

    /* the UI waits: no clipboard file yet; the pointer driver is the
     * startup's to load */
    CHECK(!HasClipboard());
    CHECK(GeodeGetDefaultDriver(GDDT_MOUSE) != 0);

    /* the welcome screen, a touch */
    CHECK(Up(S_WELCOME, "welcome", 1));
    Touch(320, 240);

    if (calibrated) {
	/* the pen was calibrated: no calibration, the startup is done */
	WAIT_FOR(!Find("bstartup"));
	printf("bstartup gone at once: %u\n", !Find("bstartup"));
	CHECK(!Find("bstartup"));
	WAIT_FOR(HasClipboard());
	printf("UI went on (clipboard): %u\n", HasClipboard());
	CHECK(HasClipboard());
	CHECK(IniBool("continueSetup") == 0);
	CHECK(IniBool("penCalibrated") == 1);
	goto done;
    }

    /* the calibration: the welcome screen away, the pen not yet
     * calibrated */
    CHECK(Up(S_CALIBRATION, "calibration", 2));
    WAIT_FOR(!(WaitScreens(0, 0) & S_WELCOME));
    CHECK(!(V(0) & S_WELCOME));
    CHECK(IniBool("penCalibrated") != 1);
    /* (the window is realized before MSG_VIS_OPEN has set the points and
     * the emulation flag: wait for them) */
    WAIT_FOR((step(2), V(1) & VSS_EMULATE));
    printf("calibration: point %u, state 0x%x, flash %u; points "
	   "(%u,%u) (%u,%u) (%u,%u) (%u,%u)\n", V(0), V(1), V(3), V(4), V(5),
	   V(6), V(7), V(8), V(9), V(10), V(11));
    CHECK(V(0) == 0);
    CHECK(V(1) & VSS_EMULATE);
    /* (the Zoomer emulation: the corners of the screen) */
    CHECK(V(4) < V(6) && V(5) == V(7) && V(8) == V(4) && V(10) == V(6) &&
	  V(9) == V(11) && V(9) > V(5));
    for (i = 0; i < 8; i++)
	pts[i] = V(4 + i);
    step(3);
    left = V(0);
    topPos = V(1);
    printf("calibration window at %u,%u\n", left, topPos);
    /* four touches, one point each */
    for (i = 0; i < 4; i++) {
	px = left + pts[2 * i];
	py = topPos + pts[2 * i + 1];
	Touch(px, py);
	WAIT_FOR((step(2), V(0) == i + 1));
	printf("point %u touched at %u,%u: now point %u\n", i + 1, px, py,
	       V(0));
	CHECK(V(0) == i + 1);
    }
    /* the thank-you screen with its quit button */
    WAIT_FOR((step(2), V(1) & VSS_QUIT));
    printf("all points: state 0x%x\n", V(1));
    CHECK(V(1) & VSS_QUIT);
    Shot(3);
    /* a touch outside the button restarts the calibration */
    Touch(left + 100, topPos + 100);
    WAIT_FOR((step(2), V(0) == 0));
    printf("restarted: point %u, state 0x%x\n", V(0), V(1));
    CHECK(V(0) == 0 && !(V(1) & VSS_QUIT));
    for (i = 0; i < 4; i++) {
	Touch(left + pts[2 * i], topPos + pts[2 * i + 1]);
	WAIT_FOR((step(2), V(0) == i + 1));
	CHECK(V(0) == i + 1);
    }
    WAIT_FOR((step(2), V(1) & VSS_QUIT));
    CHECK(V(1) & VSS_QUIT);
    /* a touch in the quit button: the pen is calibrated, the date and
     * time follow */
    Touch(left + 310, topPos + 210);
    CHECK(Up(S_TIME_DATE, "date and time", 4));
    WAIT_FOR(!(WaitScreens(0, 0) & S_CALIBRATION));
    CHECK(!(V(0) & S_CALIBRATION));
    {
	static unsigned char file[16384];
	long n = Get("geos.ini", file, sizeof(file) - 1);

	file[n > 0 ? n : 0] = 0;
	printf("penCalibrated in the .ini file: %d\n",
	       IniBool("penCalibrated"));
	CHECK(IniBool("penCalibrated") == 1);
	CHECK(IniBool("continueSetup") == 1);
    }
    /* OK of the date and time: the "Thank you" box */
    step(4);
    CHECK(WaitScreens(0, 1) != 0xffff);
    printf("notification up: %u\n", V(1));
    CHECK(V(1));
    Shot(5);
    Key(ENTER);

done:
    /* the startup gone, the UI went on: the clipboard file */
    WAIT_FOR(!Find("bstartup"));
    printf("bstartup gone: %u\n", !Find("bstartup"));
    CHECK(!Find("bstartup"));
    WAIT_FOR(HasClipboard());
    printf("UI went on (clipboard): %u\n", HasClipboard());
    CHECK(HasClipboard());
    printf("geode checks: %u, failed %u (first at bstest.goc line %u)\n",
	   st->BSTS_checks, st->BSTS_fails, st->BSTS_failLine);
    CHECK(!st->BSTS_fails);

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("bstest  "));
    CHECK(!Find("bstest  "));

    /* the .ini file on the host */
    printf("geos.ini: continueSetup %d, penCalibrated %d\n",
	   IniBool("continueSetup"), IniBool("penCalibrated"));
    CHECK(IniBool("continueSetup") == 0);
    CHECK(IniBool("penCalibrated") == 1);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
