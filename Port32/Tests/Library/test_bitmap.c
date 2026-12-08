/*
 * test_bitmap.c -- the bitmap library (Library/Bitmap): VisBitmaps of the
 * process geode bitmapobj (Geode/bitmapobj.goc) in a VM file.
 *
 * The steps (checked in the geode):
 *   1. created: defaults, formats, resolution, from a gstring;
 *   2. drawn: MSG_VIS_DRAW, the mask, DrawBitmapToGState;
 *   3. the tools driven by the mouse, the pixels they leave;
 *   4. undo and redo of the last edit;
 *   5. selection, copy, paste, delete, select all;
 *   6. format, resolution, resize, contort;
 *   7. the backup thread;
 *   8. fatbits;
 *   9. the controller notifications;
 *  10. saved in the VM file and read again.
 */
#include "kernelC.h"
#include "ghal.h"
#include <Internal/videoDr.h>
#include <driver.h>

#include <stdio.h>
#include <string.h>

extern const unsigned char ui_geode[], bitmap_geode[], bitmapobj_geode[],
			   berkeley_fnt[], vidmem_geode[];
extern const unsigned long ui_geode_size, bitmap_geode_size,
			   bitmapobj_geode_size, berkeley_fnt_size,
			   vidmem_geode_size;

/* as bitmapobj.goc */
typedef struct {
    GeodeHandle	BOS_process;
    word	BOS_attached;
    word	BOS_checks, BOS_fails, BOS_failLine;
    word	BOS_failLines[16];
    word	BOS_vals[8];
} BOState;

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
    BOState *st;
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
    GeodeRegisterImage("bitmap", bitmap_geode, bitmap_geode_size);
    GeodeRegisterImage("bitmapobj", bitmapobj_geode, bitmapobj_geode_size);
    /* the bitmaps to draw into */
    FileSetStandardPath(SP_VIDEO_DRIVERS);
    mdrv = GeodeUseDriver("vidmem.geo", VIDEO_PROTO_MAJOR,
			  VIDEO_PROTO_MINOR, &e);
    CHECK(mdrv != 0);
    GeodeSetDefaultDriver(GDDT_MEMORY_VIDEO, mdrv);
    FileSetStandardPath(SP_TOP);

    app = GeodeLoad("bitmapobj", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(app != 0);
    if (!app) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    CHECK(GeodeFind("bitmap  ", GEODE_NAME_SIZE, 0, 0) != 0);
    st = ProcGetLibraryEntry(app, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(app, 1);
    WAIT_FOR(st->BOS_attached);
    CHECK(st->BOS_attached == 1 && st->BOS_process == app);

    for (i = 1; i <= 10; i++) {
	word f = st->BOS_fails;

	step((word) i);
	printf("step %d:", i);
	for (j = 0; j < 8; j++)
	    printf(" %u", st->BOS_vals[j]);
	printf("%s\n", st->BOS_fails != f ? "  (failed)" : "");
	for (j = f; j < st->BOS_fails && j < 16; j++)
	    printf("  failed: bitmapobj.goc line %u\n", st->BOS_failLines[j]);
    }
    printf("geode checks: %u, failed %u (first at bitmapobj.goc line %u)\n",
	   st->BOS_checks, st->BOS_fails, st->BOS_failLine);
    for (i = 0; i < st->BOS_fails && i < 16; i++)
	printf("  failed: bitmapobj.goc line %u\n", st->BOS_failLines[i]);
    CHECK(st->BOS_checks >= 190 && !st->BOS_fails);

    /* detach: the process goes, and with it the library */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(app, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!GeodeFind("bitmapob", GEODE_NAME_SIZE, 0, 0));
    CHECK(!GeodeFind("bitmapob", GEODE_NAME_SIZE, 0, 0));
    CHECK(!GeodeFind("bitmap  ", GEODE_NAME_SIZE, 0, 0));

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
