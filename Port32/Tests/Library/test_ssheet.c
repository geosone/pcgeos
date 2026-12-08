/*
 * test_ssheet.c -- the spreadsheet library (Library/Spreadsheet): a
 * spreadsheet object with its rulers and the document's chart body in a
 * VM file as GeoCalc's document sets them up, run by the process geode
 * ssheetobj (Geode/ssheetobj.goc, which lists the steps; checked there).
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
			   chart_geode[], cell_geode[], parse_geode[],
			   ssmeta_geode[], ssheet_geode[], ssheetobj_geode[],
			   berkeley_fnt[], vidmem_geode[];
extern const unsigned long ui_geode_size, ruler_geode_size,
			   color_geode_size, styles_geode_size,
			   text_geode_size, spline_geode_size,
			   bitmap_geode_size, grobj_geode_size,
			   math_geode_size, chart_geode_size,
			   cell_geode_size, parse_geode_size,
			   ssmeta_geode_size, ssheet_geode_size,
			   ssheetobj_geode_size, berkeley_fnt_size,
			   vidmem_geode_size;

/* as ssheetobj.goc */
#define NUM_TRACE	160
typedef struct {
    GeodeHandle	SSOS_process;
    word	SSOS_attached;
    word	SSOS_checks, SSOS_fails, SSOS_failLine;
    word	SSOS_failLines[32];
    word	SSOS_vals[8];
    word	SSOS_numTrace;
    word	SSOS_trace[NUM_TRACE];
} SSOState;

#define STEPS	19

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
    SSOState *st;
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
    GeodeRegisterImage("cell", cell_geode, cell_geode_size);
    GeodeRegisterImage("parse", parse_geode, parse_geode_size);
    GeodeRegisterImage("ssmeta", ssmeta_geode, ssmeta_geode_size);
    GeodeRegisterImage("ssheet", ssheet_geode, ssheet_geode_size);
    GeodeRegisterImage("ssheetobj", ssheetobj_geode, ssheetobj_geode_size);
    /* the bitmaps to draw into */
    FileSetStandardPath(SP_VIDEO_DRIVERS);
    mdrv = GeodeUseDriver("vidmem.geo", VIDEO_PROTO_MAJOR,
			  VIDEO_PROTO_MINOR, &e);
    CHECK(mdrv != 0);
    GeodeSetDefaultDriver(GDDT_MEMORY_VIDEO, mdrv);
    FileSetStandardPath(SP_TOP);

    app = GeodeLoad("ssheetobj", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(app != 0);
    if (!app) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    CHECK(GeodeFind("ssheet  ", GEODE_NAME_SIZE, 0, 0) != 0);
    st = ProcGetLibraryEntry(app, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(app, 1);
    WAIT_FOR(st->SSOS_attached);
    CHECK(st->SSOS_attached == 1 && st->SSOS_process == app);

    for (i = 1; i <= STEPS; i++) {
	word f = st->SSOS_fails;

	step((word) i);
	printf("step %d:", i);
	for (j = 0; j < 8; j++)
	    printf(" %u", st->SSOS_vals[j]);
	printf("%s\n", st->SSOS_fails != f ? "  (failed)" : "");
	if (st->SSOS_numTrace) {
	    printf("  trace:");
	    for (j = 0; j < st->SSOS_numTrace && j < NUM_TRACE; j++)
		printf(" %x", st->SSOS_trace[j]);
	    printf("\n");
	}
	for (j = f; j < st->SSOS_fails && j < 32; j++)
	    printf("  failed: ssheetobj.goc line %u\n", st->SSOS_failLines[j]);
    }
    printf("geode checks: %u, failed %u (first at ssheetobj.goc line %u)\n",
	   st->SSOS_checks, st->SSOS_fails, st->SSOS_failLine);
    for (i = 0; i < st->SSOS_fails && i < 32; i++)
	printf("  failed: ssheetobj.goc line %u\n", st->SSOS_failLines[i]);
    CHECK(st->SSOS_checks >= 300 && !st->SSOS_fails);

    /* detach: the process goes, and with it the library */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(app, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!GeodeFind("ssheetob", GEODE_NAME_SIZE, 0, 0));
    CHECK(!GeodeFind("ssheetob", GEODE_NAME_SIZE, 0, 0));
    CHECK(!GeodeFind("ssheet  ", GEODE_NAME_SIZE, 0, 0));

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
