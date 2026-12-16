/*
 * test_saver.c -- the screen saver library (Library/Saver, saver.geo)
 * and the way savers start (Port32/ABI.md 13co).  Booted with the Motif
 * specific UI on the host video driver and "[ui] screenBlanker = true":
 * the UI turns the input manager's screen saver on (LoadScreenBlanker);
 * "[ui] execOnStartup = lol" starts the Lights Out Launcher
 * (Appl/LOL), which starts the saver of "[Lights Out] specific",
 * SYSTEM/SAVERS/svtest.geo (Geode/svtest.goc), as the master saver.
 * The steps: the library's helpers (random numbers, vectors, the
 * encryption, the options), the saver installed with the input manager,
 * the screen saved (its window drawn in with the fades) and woken by
 * the pointer, the password: locked, a wrong password, the right one.
 * The ini file is the test tree's own (SVTOP); no host setting is
 * touched, no sound is played (GEOS_AUDIO=null).
 *
 * SAVER_SHOT=<file with %d>: the screen (640x480) as a PPM while saved
 * (step 4) and locked (step 9).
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

#define SV_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(ansic) X(math)
#define SV_FILES(X) X(saver) X(lol) X(svtest)
#define SV_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
SV_EMBEDDED(SV_DECL)
SV_FILES(SV_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as svtest.goc */
typedef struct {
    GeodeHandle	SVS_process;
    word	SVS_attached;
    word	SVS_checks, SVS_fails, SVS_failLine;
    word	SVS_failLines[32];
    word	SVS_vals[16];
    char	SVS_text[64];
    word	SVS_draws;
    word	SVS_unsets;
    word	SVS_pings;
} SVState;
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

static GeodeHandle Find(const char *name)
{
    return GeodeFind(name, GEODE_NAME_SIZE, 0, 0);
}

static void Shot(int step)
{
    const char *f = getenv("SAVER_SHOT");
    char name[400];
    FILE *o;
    int x, y, w = 640, h = 480;

    if (!f)
	return;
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

/* the screen's pixel at x, y: 1 white, 0 black, 2 other */
static int Pixel(int x, int y)
{
    unsigned long p = ghal_display_read_back(x, y) & 0xffffff;

    return p == 0xffffff ? 1 : p == 0 ? 0 : 2;
}

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = lol.geo\r\n"
	"screenBlanker = true\r\nscreenBlankerTimeout = 1\r\n"
	"[screen 0]\r\ndriver = hostvid\r\n"
	"device = Host Display: 640x480\r\n"
	"[input]\r\nkeyboardOnly = false\r\n"
	"[uiFeatures]\r\nexpressOptions = 4041\r\n"
	"launchModel = 2\r\nlaunchLevel = 3\r\nwindowOptions = 2048\r\n"
	"helpOptions = 0\r\n"
	"[motif options]\r\ntaskBarEnabled = false\r\n"
	"[Lights Out]\r\nspecific = svtest.geo\r\nusenet = false\r\n"
	"[svtest]\r\nbyte = 200\r\nmode = 2\r\n";
    GeodeLoadError e;
    char *slash;
    GeodeHandle app;
    SVState *st;
    void (*step)(word);
    int i;

    setvbuf(stdout, NULL, _IONBF, 0);
    setenv("GEOS_AUDIO", "null", 1);
#ifdef __linux__
    setenv("GEOS_DISPLAY", "window", 1);
#endif
    (void) argc;
    /* the tree beside the program */
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "SVTOP");
    } else
	strcpy(top, "SVTOP");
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
    Put("SYSTEM/MOUSE", NULL, 0);
    Put("SYSTEM/SAVERS", NULL, 0);
    Put("SYSTEM/SYSAPPL", NULL, 0);
    Put("SYSTEM/saver.geo", saver_geode, saver_geode_size);
    Put("SYSTEM/SYSAPPL/lol.geo", lol_geode, lol_geode_size);
    Put("SYSTEM/SAVERS/svtest.geo", svtest_geode, svtest_geode_size);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/STATE", NULL, 0);
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("geos.ini", ini, strlen(ini));
#define SV_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    SV_EMBEDDED(SV_REG)
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);

    /* the launcher started the saver, and went */
    WAIT_FOR(Find("svtest  "));
    app = Find("svtest  ");
    CHECK(app != 0);
    if (!app) {
	printf("svtest not up\n");
	return 1;
    }
    st = ProcGetLibraryEntry(app, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(app, 1);
    WAIT_FOR(st->SVS_attached);
    WAIT_FOR(!Find("lol     "));
    printf("started by the launcher: svtest up, launcher gone %d\n",
	   !Find("lol     "));
    CHECK(!Find("lol     "));
    TimerSleep(30);
#define POLL(s, cond) \
    do { step(s); for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->SVS_vals[i])

    /* 1. the library's helpers */
    step(1);
    printf("random: same %u, below %u, first %u %u, max 0 gives %u\n",
	   V(0), V(1), V(2), V(3), V(4));
    printf("vector: %u bounces, inside %u; stochastic ok %u\n", V(5), V(6),
	   V(7));
    printf("crypt \"geos\": %s, changed %u, back %u\n", st->SVS_text, V(8),
	   V(9));
    printf("options: byte %u word %u mode %u\n", V(10), V(11), V(12));

    /* 2. the master saver, installed */
    step(2);
    printf("master: id %u, parent window %u, bounds %u x %u, can't lock "
	   "%u, wakeup %#x, delay %u min, pings %u\n", V(0), V(1), V(2),
	   V(3), V(4), V(5), V(6), V(7));

    /* 3. saved: the window drawn in */
    step(3);
    POLL(4, V(0) && V(1) && V(2) && st->SVS_draws);
    TimerSleep(60);
    step(4);
    printf("saved: window %u, gstate %u, draws %u; pixels faded %d "
	   "wiped %d elsewhere %d\n", V(0), V(1), V(2), Pixel(35, 35),
	   Pixel(95, 35), Pixel(400, 400));
    CHECK(V(0) && V(1) && V(2));
    CHECK(Pixel(35, 35) == 1);
    CHECK(Pixel(95, 35) == 1);
    CHECK(Pixel(400, 400) == 0);
    Shot(4);

    /* 5. woken by the pointer */
    step(5);
    POLL(6, V(0));
    printf("woken: window gone %u, unsets %u\n", V(0), V(1));
    CHECK(V(0));

    /* 7. a password; Security Lock */
    step(7);
    printf("password loaded: length %u, can't lock %u\n", V(0), V(1));
    POLL(8, V(0) && V(1));
    printf("locked save: window %u, lock %u\n", V(0), V(1));
    CHECK(V(0) && V(1));
    TimerSleep(30);
    step(5);
    POLL(9, V(0) && V(1) && V(2));
    TimerSleep(30);
    step(9);
    printf("woken locked: dialog %u, block %u, drawing in its view %u, "
	   "draws %u\n", V(0), V(1), V(2), V(3));
    CHECK(V(0) && V(1) && V(2));
    Shot(9);
    step(10);
    printf("wrong password: locked %u, error shown %u, text left %u\n",
	   V(0), V(1), V(2));
    step(11);
    printf("right password: locked %u, lock %u, window %u\n", V(0), V(1),
	   V(2));

    printf("geode checks: %u, failed %u (first at svtest.goc line %u)\n",
	   st->SVS_checks, st->SVS_fails, st->SVS_failLine);
    for (i = 0; i < st->SVS_fails && i < 32; i++)
	printf("  failed: svtest.goc line %u\n", st->SVS_failLines[i]);
    CHECK(!st->SVS_fails);

    /* 90. quit: the saver goes */
    step(90);
    WAIT_FOR(!Find("svtest  "));
    CHECK(!Find("svtest  "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
