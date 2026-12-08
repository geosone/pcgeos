/*
 * test_spline.c -- the spline library (Library/Spline): splines of the
 * process geode splineobj (Geode/splineobj.goc) in a VM file.
 *
 * The steps (checked in the geode):
 *   1. created and initialized; the line and area attributes;
 *   2. points set: the points array, the vis bounds, hit detection;
 *   3. drawn into bitmaps: lines, areas, curves, markers;
 *   4. polygon, star, open/close, reverse, first point, ranges,
 *      controls, smoothness;
 *   5. the transfer format;
 *   6. copy, split, join, lengths;
 *   7. the mouse: create, select, drag, undo, delete;
 *   8. Blend;
 *   9. saved in the VM file and read again.
 */
#include "kernelC.h"
#include "ghal.h"
#include <Internal/videoDr.h>
#include <driver.h>

#include <stdio.h>
#include <string.h>

extern const unsigned char ui_geode[], spline_geode[], splineobj_geode[],
			   berkeley_fnt[], vidmem_geode[];
extern const unsigned long ui_geode_size, spline_geode_size,
			   splineobj_geode_size, berkeley_fnt_size,
			   vidmem_geode_size;

/* as splineobj.goc */
typedef struct {
    GeodeHandle	SOS_process;
    word	SOS_attached;
    word	SOS_checks, SOS_fails, SOS_failLine;
    word	SOS_failLines[16];
    word	SOS_vals[8];
} SOState;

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
    SOState *st;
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
    GeodeRegisterImage("spline", spline_geode, spline_geode_size);
    GeodeRegisterImage("splineobj", splineobj_geode, splineobj_geode_size);
    /* the bitmaps to draw into */
    FileSetStandardPath(SP_VIDEO_DRIVERS);
    mdrv = GeodeUseDriver("vidmem.geo", VIDEO_PROTO_MAJOR,
			  VIDEO_PROTO_MINOR, &e);
    CHECK(mdrv != 0);
    GeodeSetDefaultDriver(GDDT_MEMORY_VIDEO, mdrv);
    FileSetStandardPath(SP_TOP);

    app = GeodeLoad("splineobj", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(app != 0);
    if (!app) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    CHECK(GeodeFind("spline  ", GEODE_NAME_SIZE, 0, 0) != 0);
    st = ProcGetLibraryEntry(app, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(app, 1);
    WAIT_FOR(st->SOS_attached);
    CHECK(st->SOS_attached == 1 && st->SOS_process == app);

    for (i = 1; i <= 9; i++) {
	word f = st->SOS_fails;

	step((word) i);
	printf("step %d:", i);
	for (j = 0; j < 8; j++)
	    printf(" %u", st->SOS_vals[j]);
	printf("%s\n", st->SOS_fails != f ? "  (failed)" : "");
	for (j = f; j < st->SOS_fails && j < 16; j++)
	    printf("  failed: splineobj.goc line %u\n", st->SOS_failLines[j]);
    }
    printf("geode checks: %u, failed %u (first at splineobj.goc line %u)\n",
	   st->SOS_checks, st->SOS_fails, st->SOS_failLine);
    for (i = 0; i < st->SOS_fails && i < 16; i++)
	printf("  failed: splineobj.goc line %u\n", st->SOS_failLines[i]);
    CHECK(st->SOS_checks >= 150 && !st->SOS_fails);

    /* detach: the process goes, and with it the library */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(app, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!GeodeFind("splineob", GEODE_NAME_SIZE, 0, 0));
    CHECK(!GeodeFind("splineob", GEODE_NAME_SIZE, 0, 0));
    CHECK(!GeodeFind("spline  ", GEODE_NAME_SIZE, 0, 0));

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
