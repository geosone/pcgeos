/*
 * test_chart.c -- the chart library (Library/Chart): a ChartBody (a
 * spreadsheet document's GrObjBody) with its attribute manager in a VM
 * file and charts made from chart data blocks, run by the process geode
 * chartobj (Geode/chartobj.goc, which lists the steps; checked there).
 */
#include "kernelC.h"
#include "ghal.h"
#include <Internal/videoDr.h>
#include <driver.h>

#include <stdio.h>
#include <string.h>

extern const unsigned char ui_geode[], ruler_geode[], color_geode[],
			   styles_geode[], text_geode[], spline_geode[],
			   bitmap_geode[], grobj_geode[], math_geode[],
			   chart_geode[], chartobj_geode[], berkeley_fnt[],
			   vidmem_geode[];
extern const unsigned long ui_geode_size, ruler_geode_size,
			   color_geode_size, styles_geode_size,
			   text_geode_size, spline_geode_size,
			   bitmap_geode_size, grobj_geode_size,
			   math_geode_size, chart_geode_size,
			   chartobj_geode_size, berkeley_fnt_size,
			   vidmem_geode_size;

/* as chartobj.goc */
#define NUM_TRACE	160
typedef struct {
    GeodeHandle	CHTS_process;
    word	CHTS_attached;
    word	CHTS_checks, CHTS_fails, CHTS_failLine;
    word	CHTS_failLines[32];
    word	CHTS_vals[8];
    word	CHTS_numTrace;
    word	CHTS_trace[NUM_TRACE];
} CHTState;

#define STEPS	13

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

/* a directory (no data) or a file of the GEOS top */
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

int main(int argc, char **argv)
{
    GeodeHandle app, mdrv;
    GeodeLoadError e;
    CHTState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    char *slash;
    int i, j;

    setvbuf(stdout, NULL, _IONBF, 0);
    (void) argc;
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "GSPTOP");
    } else
	strcpy(top, "GSPTOP");
    ghal_fs_mkdir(top);
    Put("PRIVDATA", NULL, 0);
    {
        char clip[300];

        /* no clipboard file of an earlier run: the runs share the
         * top, and what one leaves in it must not reach the next */
        snprintf(clip, sizeof(clip), "%s%cPRIVDATA%cClipboard", top, sep,
                 sep);
        (void) ghal_fs_delete(clip);
    }
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    kernelCurrentGeode = GEODE;
    GeodeRegisterImage("ui", ui_geode, ui_geode_size);
    GeodeRegisterImage("ruler", ruler_geode, ruler_geode_size);
    GeodeRegisterImage("color", color_geode, color_geode_size);
    GeodeRegisterImage("styles", styles_geode, styles_geode_size);
    GeodeRegisterImage("text", text_geode, text_geode_size);
    GeodeRegisterImage("spline", spline_geode, spline_geode_size);
    GeodeRegisterImage("bitmap", bitmap_geode, bitmap_geode_size);
    GeodeRegisterImage("grobj", grobj_geode, grobj_geode_size);
    GeodeRegisterImage("math", math_geode, math_geode_size);
    GeodeRegisterImage("chart", chart_geode, chart_geode_size);
    GeodeRegisterImage("chartobj", chartobj_geode, chartobj_geode_size);
    /* the bitmaps to draw into */
    FileSetStandardPath(SP_VIDEO_DRIVERS);
    mdrv = GeodeUseDriver("vidmem.geo", VIDEO_PROTO_MAJOR,
			  VIDEO_PROTO_MINOR, &e);
    CHECK(mdrv != 0);
    GeodeSetDefaultDriver(GDDT_MEMORY_VIDEO, mdrv);
    FileSetStandardPath(SP_TOP);

    app = GeodeLoad("chartobj", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(app != 0);
    if (!app) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    CHECK(GeodeFind("chart   ", GEODE_NAME_SIZE, 0, 0) != 0);
    st = ProcGetLibraryEntry(app, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(app, 1);
    WAIT_FOR(st->CHTS_attached);
    CHECK(st->CHTS_attached == 1 && st->CHTS_process == app);

    for (i = 1; i <= STEPS; i++) {
	word f = st->CHTS_fails;

	step((word) i);
	printf("step %d:", i);
	for (j = 0; j < 8; j++)
	    printf(" %u", st->CHTS_vals[j]);
	printf("%s\n", st->CHTS_fails != f ? "  (failed)" : "");
	if (st->CHTS_numTrace) {
	    printf("  trace:");
	    for (j = 0; j < st->CHTS_numTrace && j < NUM_TRACE; j++)
		printf(" %x", st->CHTS_trace[j]);
	    printf("\n");
	}
	for (j = f; j < st->CHTS_fails && j < 32; j++)
	    printf("  failed: chartobj.goc line %u\n", st->CHTS_failLines[j]);
    }
    printf("geode checks: %u, failed %u (first at chartobj.goc line %u)\n",
	   st->CHTS_checks, st->CHTS_fails, st->CHTS_failLine);
    for (i = 0; i < st->CHTS_fails && i < 32; i++)
	printf("  failed: chartobj.goc line %u\n", st->CHTS_failLines[i]);
    CHECK(st->CHTS_checks >= 150 && !st->CHTS_fails);

    /* detach: the process goes, and with it the library */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(app, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!GeodeFind("chartobj", GEODE_NAME_SIZE, 0, 0));
    CHECK(!GeodeFind("chartobj", GEODE_NAME_SIZE, 0, 0));
    CHECK(!GeodeFind("chart   ", GEODE_NAME_SIZE, 0, 0));

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
