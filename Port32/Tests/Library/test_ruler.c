/*
 * test_ruler.c -- the ruler library (Library/Ruler): rulers of the
 * process geode rulerobj (Geode/rulerobj.goc) drawn into bitmaps.
 *
 * The steps (checked in the geode):
 *   1. a horizontal inch ruler: the base line, the ticks, the numbers;
 *   2. at scale 0.5: only the 1" and 1/2" ticks;
 *   3. the origin moved; ignored;
 *   4. a vertical inch ruler;
 *   5. a centimeter ruler; the scaling routines;
 *   6. the grid;
 *   7. guides;
 *   8. constraints; a mouse position ruled;
 *   9. the text ruler: margins and tabs drawn;
 *  10. its mouse: the events to the target text;
 *  11. the rounding to ruler marks.
 */
#include "kernelC.h"
#include "ghal.h"
#include <Internal/videoDr.h>
#include <driver.h>

#include <stdio.h>
#include <string.h>

extern const unsigned char ui_geode[], ruler_geode[], color_geode[],
			   rulerobj_geode[],
			   styles_geode[], text_geode[], berkeley_fnt[],
			   vidmem_geode[];
extern const unsigned long ui_geode_size, ruler_geode_size, color_geode_size,
			   rulerobj_geode_size, styles_geode_size,
			   text_geode_size, berkeley_fnt_size,
			   vidmem_geode_size;

/* as rulerobj.goc */
typedef struct {
    GeodeHandle	ROS_process;
    word	ROS_attached;
    word	ROS_checks, ROS_fails, ROS_failLine;
    word	ROS_failLines[8];
    word	ROS_pixels[8];
} ROState;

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
    ROState *st;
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
	strcpy(slash + 1, "GRLTOP");
    } else
	strcpy(top, "GRLTOP");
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
    GeodeRegisterImage("rulerobj", rulerobj_geode, rulerobj_geode_size);
    /* the bitmaps to draw into */
    FileSetStandardPath(SP_VIDEO_DRIVERS);
    mdrv = GeodeUseDriver("vidmem.geo", VIDEO_PROTO_MAJOR,
			  VIDEO_PROTO_MINOR, &e);
    CHECK(mdrv != 0);
    GeodeSetDefaultDriver(GDDT_MEMORY_VIDEO, mdrv);
    FileSetStandardPath(SP_TOP);

    app = GeodeLoad("rulerobj", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(app != 0);
    if (!app) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    CHECK(GeodeFind("ruler   ", GEODE_NAME_SIZE, 0, 0) != 0);
    st = ProcGetLibraryEntry(app, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(app, 1);
    WAIT_FOR(st->ROS_attached);
    CHECK(st->ROS_attached == 1 && st->ROS_process == app);

    for (i = 1; i <= 11; i++) {
	word f = st->ROS_fails;

	step((word) i);
	printf("step %d:", i);
	for (j = 0; j < 8; j++)
	    printf(" %u", st->ROS_pixels[j]);
	printf("%s\n", st->ROS_fails != f ? "  (failed)" : "");
    }
    printf("geode checks: %u, failed %u (first at rulerobj.goc line %u)\n",
	   st->ROS_checks, st->ROS_fails, st->ROS_failLine);
    for (i = 0; i < st->ROS_fails && i < 8; i++)
	printf("  failed: rulerobj.goc line %u\n", st->ROS_failLines[i]);
    CHECK(st->ROS_checks >= 120 && !st->ROS_fails);

    /* detach: the process goes, and with it the libraries */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(app, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!GeodeFind("rulerobj", GEODE_NAME_SIZE, 0, 0));
    CHECK(!GeodeFind("rulerobj", GEODE_NAME_SIZE, 0, 0));
    CHECK(!GeodeFind("ruler   ", GEODE_NAME_SIZE, 0, 0));
    CHECK(!GeodeFind("text    ", GEODE_NAME_SIZE, 0, 0));

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
