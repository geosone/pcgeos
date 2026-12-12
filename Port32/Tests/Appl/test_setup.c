/*
 * test_setup.c -- the Graphical Setup (Appl/Preferences/Setup,
 * setup.app in SYSTEM/SYSAPPL of the test's tree) started the way the
 * system starts it: a geos.ini of its own with "[system] continueSetup
 * = true", the UI loads setup instead of going on with its startup
 * (Library/User/User/userMain.goc).  The keys the user would press go
 * to the input manager; the test driver sutest (Geode/sutest.goc)
 * reads which of setup's screens are up (Port32/ABI.md 13cq):
 *
 *   the introduction, ENTER; the video test, ENTER; the color test,
 *   ENTER; the mouse: none, ENTER, its screen, ENTER; the printer: none
 *   (the list's first entry, before epson9.geo's 146 devices from its
 *   device table), ENTER;
 *   the serial number typed, ENTER, shown, ENTER; the last screen (the
 *   system information file "sysinfo" written at the top), ENTER: the
 *   UI goes on (the clipboard file made), setup is gone,
 *   "[system] continueSetup" false in the .ini and in the file on the
 *   host; setup started again goes by itself.
 *
 * The real display is never switched (the video list is not opened),
 * no sound (GEOS_AUDIO=null), no printer, modem or serial port is
 * touched: the host's printers are off ("[spool] hostPrinters").
 *
 * SETUP_SHOT=<file with %d>: the screen (640x480) as a PPM at the steps
 * of SETUP_SHOT_AT (several separated by commas, "all").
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
#include <strings.h>

#define SU_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(spell) X(config) X(sutest) \
    X(compress)
#define SU_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
SU_EMBEDDED(SU_DECL)
SU_DECL(setup)
SU_DECL(hostmse)
SU_DECL(epson9)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as sutest.goc */
typedef struct {
    GeodeHandle	SUTS_process;
    word	SUTS_attached;
    word	SUTS_checks, SUTS_fails, SUTS_failLine;
    word	SUTS_failLines[32];
    word	SUTS_vals[16];
    char	SUTS_text[64];
} SUTState;
static int fails;

/* the screens, the bits of sutest.goc's Screens() */
enum {
    S_INTRO, S_VIDEO_TEST, S_COLOR_TEST, S_MOUSE_SELECT, S_NO_MOUSE,
    S_MOUSE_TEST, S_PRINTER_SELECT, S_PRINTER_PORT, S_PRINTER_TEST,
    S_SERIAL, S_SERIAL_GOOD, S_DONE, S_VIDEO_SELECT, S_UI_SELECT,
    S_UPGRADE_DONE
};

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
    const char *f = getenv("SETUP_SHOT"), *at = getenv("SETUP_SHOT_AT");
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

static SUTState *st;
static void (*step)(word);
static void (*Key)(word);
#define V(i)	(st->SUTS_vals[i])

/* the screens up (sutest's bits) once want is among them, no error box
 * up (else after some seconds what is up).  The screens stay up under
 * the next one, as the asm: ESC takes the user back to them. */
static word WaitScreen(int want)
{
    int i;

    for (i = 0; i < 400; i++) {
	step(1);
	if ((V(0) & (1u << want)) && !V(1))
	    return V(0);
	TimerSleep(3);
    }
    printf("  (screens 0x%x, error box %u)\n", V(0), V(1));
    return V(0);
}

static int Up(int want, const char *what, int shot)
{
    word m = WaitScreen(want);

    printf("%s: screens 0x%x\n", what, m);
    Shot(shot);
    return (m & (1u << want)) != 0;
}

int main(int argc, char **argv)
{
    static const char ini[] =
	"[system]\r\ncontinueSetup = true\r\n"
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"[screen 0]\r\ndriver = hostvid\r\n"
	"device = Host Display: 640x480\r\n"
	"[input]\r\nkeyboardOnly = false\r\n"
	"[motif options]\r\nclickSounds = false\r\n"
	/* (never the host's printers) */
	"[spool]\r\nhostPrinters = false\r\n";
    static const char serial[] = "1000-0022-0278-1056";
    GeodeLoadError e;
    char *slash;
    GeodeHandle ui, drv;
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    static unsigned char file[16384];
    long n;
    const char *p;

    (void) argc;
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
	strcpy(slash + 1, "SUTOP");
    } else
	strcpy(top, "SUTOP");
    ghal_fs_mkdir(top);
    {
	char path[300];

	Path(path, sizeof(path), "GEOS_ACT.IVE");
	remove(path);
	Path(path, sizeof(path), "sysinfo");
	remove(path);
    }
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/compress.geo", compress_geode, compress_geode_size);
    Put("SYSTEM/spool.geo", spool_geode, spool_geode_size);
    /* setup: a file of SYSTEM/SYSAPPL, as the UI looks for it */
    Put("SYSTEM/SYSAPPL", NULL, 0);
    Put("SYSTEM/SYSAPPL/setup.geo", setup_geode, setup_geode_size);
    Put("SYSTEM/MOUSE", NULL, 0);
    Put("SYSTEM/MOUSE/hostmse.geo", hostmse_geode, hostmse_geode_size);
    Put("SYSTEM/PRINTER", NULL, 0);
    Put("SYSTEM/PRINTER/epson9.geo", epson9_geode, epson9_geode_size);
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
    /* (no 1.X documents to upgrade) */
    Put("DOCUMENT", NULL, 0);
    ClearDir("DOCUMENT");
    Put("geos.ini", ini, sizeof(ini) - 1);
#define SU_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    SU_EMBEDDED(SU_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("setup   "));
    printf("setup loaded by the UI: %u\n", Find("setup   ") != 0);
    CHECK(Find("setup   "));
    if (!Find("setup   "))
	return 1;
    drv = GeodeLoad("sutest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    Key = (void (*)(word)) ProcGetLibraryEntry(drv, 2);
    WAIT_FOR(st->SUTS_attached);

    /* the UI waits: no clipboard file yet */
    CHECK(Get("PRIVDATA/Clipboard", file, 1) < 0);

    CHECK(Up(S_INTRO, "introduction", 1));
    Key(ENTER);
    CHECK(Up(S_VIDEO_TEST, "video test", 2));
    Key(ENTER);
    /* (the host display has colors: the color test) */
    CHECK(Up(S_COLOR_TEST, "color test", 3));
    Key(ENTER);
    CHECK(Up(S_MOUSE_SELECT, "mouse list", 4));
    printf("mouse list: selection %u, %u entries, Host Pointer at %u\n",
	   V(2), V(5), V(6));
    /* (the host mouse driver's device listed, ABI.md 7.2) */
    CHECK(V(6) != 0xffff);
    if (V(2) != 0) {
	/* (none chosen: the list's first entry) */
	step(4);
    }
    Key(ENTER);
    CHECK(Up(S_NO_MOUSE, "no mouse", 5));
    Key(ENTER);
    CHECK(Up(S_PRINTER_SELECT, "printer list", 6));
    printf("printer list: selection %u of %u\n", V(3), V(4));
    CHECK(V(3) == 0);
    CHECK(V(4) == 1 + 146);
    Key(ENTER);
    CHECK(Up(S_SERIAL, "serial number", 7));
    for (p = serial; *p; p++)
	Key((word) (byte) *p);
    Key(ENTER);
    CHECK(Up(S_SERIAL_GOOD, "serial number good", 8));
    Key(ENTER);
    CHECK(Up(S_DONE, "done", 9));
    /* the system information file (the last screen's start) */
    n = Get("sysinfo", file, sizeof(file) - 1);
    file[n > 0 ? n : 0] = 0;
    printf("sysinfo: %ld bytes%s\n", n,
	   n > 0 && strstr((char *) file, "System Information") ?
	   ", header" : "");
    CHECK(n > 0 && strstr((char *) file, "Ensemble System Information") &&
	  strstr((char *) file, "Kernel release: ") &&
	  strstr((char *) file, "DRIVES:"));
    Key(ENTER);

    /* setup gone, the UI went on: the clipboard file */
    WAIT_FOR(!Find("setup   "));
    printf("setup gone: %u\n", !Find("setup   "));
    CHECK(!Find("setup   "));
    WAIT_FOR(HasClipboard());
    printf("UI went on (clipboard): %u\n",
	   HasClipboard());
    CHECK(HasClipboard());
    step(2);
    printf("continueSetup now %u\n", V(0));
    CHECK(V(0) == 0);

    /* the next start: setup goes by itself */
    step(3);
    printf("setup again: loaded %u, gone by itself %u\n", V(0), V(1));
    CHECK(V(0) && V(1));

    printf("geode checks: %u, failed %u (first at sutest.goc line %u)\n",
	   st->SUTS_checks, st->SUTS_fails, st->SUTS_failLine);
    CHECK(!st->SUTS_fails);

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("sutest  "));
    CHECK(!Find("sutest  "));

    /* the .ini file on the host */
    n = Get("geos.ini", file, sizeof(file) - 1);
    file[n > 0 ? n : 0] = 0;
    p = n > 0 ? strstr((char *) file, "continueSetup") : NULL;
    if (p)
	p = strchr(p, '=');
    while (p && (*p == '=' || *p == ' '))
	p++;
    printf("geos.ini: continueSetup = %.5s, serialnumber %s\n",
	   p ? p : "(none)",
	   n > 0 && strstr((char *) file, serial) ? "written" : "missing");
    CHECK(p && !strncmp(p, "false", 5));
    CHECK(n > 0 && strstr((char *) file, serial));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
