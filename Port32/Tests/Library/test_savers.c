/*
 * test_savers.c -- a screen saver of Appl/Saver (SYSTEM/SAVERS) on the
 * saver library (Library/Saver):
 *
 *   test_savers <saver> [<options module> [still [<ini>]]]
 *
 * (<ini>: more of the ini file, "/" for the line ends, e.g. the
 * saver's options: "[fades]/type = 16")
 *
 * Booted with the Motif specific UI on the host video driver and
 * "[ui] screenBlanker = true"; "[ui] execOnStartup = lol" starts the
 * Lights Out Launcher (Appl/LOL), which starts "[Lights Out] specific",
 * SYSTEM/SAVERS/<saver>.geo, as the master saver.  The driver
 * Geode/svdrv.goc then has the input manager save the screen: the
 * saver gets its window and draws (the screen differs from the one
 * before; it keeps changing, but for a "still" saver), the pointer
 * wakes it (its window goes), it quits.  The options module
 * (<module>.geo of SYSTEM/SAVERS) is loaded as Lights Out's PrefContainer
 * loads it, its tree built and its options loaded.  The geodes come
 * from the build (test_savers_list.h: every saver and module of the
 * build, made by CMake).  The ini file is the test tree's own
 * (SVSTOP); no sound is played (GEOS_AUDIO=null).
 *
 * SAVERS_SHOT=<file with %d>: the screen (640x480) as a PPM before (0)
 * and while saved (1, 2).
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

#define SVS_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(ansic) X(math) X(config) X(svdrv)
#define SVS_FILES(X) X(saver) X(lol)
#define SVS_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
SVS_EMBEDDED(SVS_DECL)
SVS_FILES(SVS_DECL)
/* the savers and modules of the build: X(name) each */
#include "test_savers_list.h"
SVS_SAVERS(SVS_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

static const struct {
    const char		*name;
    const unsigned char	*data;
    const unsigned long	*size;
} savers[] = {
#define SVS_ENTRY(n) {#n, n##_geode, &n##_geode_size},
    SVS_SAVERS(SVS_ENTRY)
};

/* as svdrv.goc */
typedef struct {
    GeodeHandle	SVDS_process;
    word	SVDS_attached;
    GeodeHandle	SVDS_saver;
    GeodeHandle	SVDS_module;
    char	SVDS_moduleName[16];
    word	SVDS_vals[16];
} SVDState;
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

/* a geode of the build into SYSTEM/SAVERS; FALSE if the build has none
 * of that name */
static int PutSaver(const char *name)
{
    char rel[100];
    unsigned i;

    for (i = 0; i < sizeof(savers) / sizeof(savers[0]); i++)
	if (!strcmp(savers[i].name, name)) {
	    snprintf(rel, sizeof(rel), "SYSTEM/SAVERS/%s.geo", name);
	    Put(rel, savers[i].data, *savers[i].size);
	    return 1;
	}
    return 0;
}

static GeodeHandle Find(const char *name)
{
    char n[GEODE_NAME_SIZE + 1];

    snprintf(n, sizeof(n), "%-8.8s", name);
    return GeodeFind(n, GEODE_NAME_SIZE, 0, 0);
}

#define W	640
#define H	480
static unsigned long screens[3][W / 4 * (H / 4)];

/* every fourth pixel of the screen into screens[i] */
static void Snap(int i)
{
    int x, y, n = 0;

    for (y = 0; y < H; y += 4)
	for (x = 0; x < W; x += 4)
	    screens[i][n++] = ghal_display_read_back(x, y) & 0xffffff;
}

static int Differ(int a, int b)
{
    int i, d = 0;

    for (i = 0; i < W / 4 * (H / 4); i++)
	d += screens[a][i] != screens[b][i];
    return d;
}

static void Shot(int step)
{
    const char *f = getenv("SAVERS_SHOT");
    char name[400];
    FILE *o;
    int x, y;

    if (!f)
	return;
    snprintf(name, sizeof(name), f, step);
    o = fopen(name, "wb");
    if (!o)
	return;
    fprintf(o, "P6\n%d %d\n255\n", W, H);
    for (y = 0; y < H; y++)
	for (x = 0; x < W; x++) {
	    unsigned long p = ghal_display_read_back(x, y);

	    fputc((int) (p >> 16) & 0xff, o);
	    fputc((int) (p >> 8) & 0xff, o);
	    fputc((int) p & 0xff, o);
	}
    fclose(o);
}

int main(int argc, char **argv)
{
    char ini[1024], extra[256];
    const char *saver, *module;
    int still;
    GeodeLoadError e;
    char *slash;
    GeodeHandle app, drv;
    SVDState *st;
    void (*step)(word);
    int i;

    setvbuf(stdout, NULL, _IONBF, 0);
    setenv("GEOS_AUDIO", "null", 1);
#ifdef __linux__
    setenv("GEOS_DISPLAY", "window", 1);
#endif
    if (argc < 2) {
	printf("usage: %s saver [module [still]]\n", argv[0]);
	return 2;
    }
    saver = argv[1];
    module = argc > 2 && strcmp(argv[2], "-") ? argv[2] : NULL;
    still = argc > 3 && !strcmp(argv[3], "still");
    extra[0] = 0;
    if (argc > 4) {
	char *p;

	snprintf(extra, sizeof(extra), "%s;", argv[4]);
	for (p = extra; *p; p++)
	    if (*p == '/')
		*p = '\n';
    }
    snprintf(ini, sizeof(ini),
	     "[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	     "execOnStartup = lol.geo\r\n"
	     "screenBlanker = true\r\nscreenBlankerTimeout = 10\r\n"
	     "backgroundcolor = 9\r\n"
	     "[screen 0]\r\ndriver = hostvid\r\n"
	     "device = Host Display: 640x480\r\n"
	     "[input]\r\nkeyboardOnly = false\r\n"
	     "[uiFeatures]\r\nexpressOptions = 4041\r\n"
	     "launchModel = 2\r\nlaunchLevel = 3\r\nwindowOptions = 2048\r\n"
	     "helpOptions = 0\r\n"
	     "[motif options]\r\ntaskBarEnabled = false\r\n"
	     "[Lights Out]\r\nspecific = %s.geo\r\nusenet = false\r\n%s",
	     saver, extra);

    /* the tree beside the program */
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "SVSTOP");
    } else
	strcpy(top, "SVSTOP");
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
    CHECK(PutSaver(saver));
    if (module)
	CHECK(PutSaver(module));
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/STATE", NULL, 0);
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    if (!strcmp(saver, "pith")) {
	/* Pith & Moan: its messages (two, a comment, blank lines) */
	static const char msgs[] =
	    "# comment\r\n\r\nFirst message,\r\nin two lines.\r\n\r\n"
	    "\r\nSecond message.\r\n\r\n";

	Put("USERDATA/GAME", NULL, 0);
	Put("USERDATA/GAME/MESSAGES.TXT", msgs, sizeof(msgs) - 1);
    }
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("geos.ini", ini, strlen(ini));
#define SVS_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    SVS_EMBEDDED(SVS_REG)
    if (fails)
	return 1;
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);

    /* the launcher started the saver, and went */
    WAIT_FOR(Find(saver));
    app = Find(saver);
    printf("%s started by the launcher: %u\n", saver, app != 0);
    CHECK(app != 0);
    if (!app)
	return 1;
    WAIT_FOR(!Find("lol"));
    CHECK(!Find("lol"));
    drv = GeodeLoad("svdrv", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("svdrv: GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->SVDS_attached);
#define POLL(s, cond) \
    do { step(s); for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->SVDS_vals[i])
    st->SVDS_saver = app;
    /* the saver may not have its parent window yet: repeat until the test
     * pattern is painted (without it, savers working on the screen change
     * nothing and the test waits out its timeouts) */
    POLL(0, V(0));
    printf("screen painted: %u\n", V(0));
    TimerSleep(30);
    Snap(0);
    Shot(0);

    /* saved: the saver's window, drawn in */
    step(1);
    POLL(2, V(0) && V(1));
    printf("saved: window %u, gstate %u\n", V(0), V(1));
    CHECK(V(0) && V(1));
    /* drawn in: wait for the first change (slow hosts start late), then
     * for the next one */
    for (i = 0; i < 100; i++) {
	TimerSleep(i ? 10 : 120);
	Snap(1);
	if (Differ(0, 1) > 0)
	    break;
    }
    Shot(1);
    for (i = 0; i < (still ? 1 : 100); i++) {
	TimerSleep(i ? 10 : 60);
	Snap(2);
	if (Differ(1, 2) > 0)
	    break;
    }
    Shot(2);
    {
	int drawn = Differ(0, 1), moving = Differ(1, 2);

	printf("drawn: %d of %d sampled pixels changed; then %d (%s)\n",
	       drawn, W / 4 * (H / 4), moving, still ? "still" : "moving");
	CHECK(drawn > 0);
	if (!still)
	    CHECK(moving > 0);
    }

    /* woken by the pointer */
    for (i = 0; i < 100; i++) {
	step(3);
	TimerSleep(5);
	step(4);
	if (V(0))
	    break;
    }
    printf("woken: window gone %u, saver still up %u\n", V(0), V(1));
    CHECK(V(0) && V(1));

    /* the options module */
    if (module) {
	snprintf(st->SVDS_moduleName, sizeof(st->SVDS_moduleName), "%s.geo",
		 module);
	step(6);
	printf("module %s: loaded %u (error %u), root %u, %u generic "
	       "objects\n", module, st->SVDS_module != 0, V(2), V(0), V(1));
	CHECK(st->SVDS_module != 0);
	/* (Maze's options are an empty interaction, as mazepref.ui) */
	CHECK(V(0) && V(1) > (strcmp(module, "mazepref") ? 1u : 0u));
	step(7);
    }

    /* the saver quits */
    step(5);
    WAIT_FOR(!Find(saver));
    printf("%s gone: %u\n", saver, !Find(saver));
    CHECK(!Find(saver));

    step(90);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
