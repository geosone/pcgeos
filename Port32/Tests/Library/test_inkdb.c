/*
 * test_inkdb.c -- the ink database of the pen library (Library/Pen/File)
 * in a VM file, by the process geode inkdbobj (Geode/inkdbobj.goc).
 *
 * The steps (checked in the geode):
 *   1. a new ink DB: the head folder, the display info, the backgrounds,
 *      the page info;
 *   2. folders, sorted by title;
 *   3. notes, sorted by title; their dates and type;
 *   4. keywords: the notes found by one and by all of them;
 *   5. pages: ink from an ink object to another, text from a text
 *      object to another, blank pages;
 *   6. notes found by title and by the text of their pages;
 *   7. the monikers of folders and notes for a dynamic list;
 *   8. titles and keywords to and from text objects;
 *   9. notes and folders moved;
 *  10. a note and a folder deleted; the tree traversed depth first;
 *  11. the file closed and opened again; the DOS16 layout of the items.
 */
#include "kernelC.h"
#include "ghal.h"

#include <stdio.h>
#include <string.h>

extern const unsigned char ui_geode[], ruler_geode[], color_geode[],
			   styles_geode[], text_geode[], pen_geode[],
			   inkdbobj_geode[], berkeley_fnt[];
extern const unsigned long ui_geode_size, ruler_geode_size, color_geode_size,
			   styles_geode_size, text_geode_size, pen_geode_size,
			   inkdbobj_geode_size, berkeley_fnt_size;

/* as inkdbobj.goc */
typedef struct {
    GeodeHandle	IDS_process;
    word	IDS_attached;
    word	IDS_checks, IDS_fails, IDS_failLine;
    word	IDS_failLines[8];
} IDState;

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
    GeodeHandle app;
    GeodeLoadError e;
    IDState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    char *slash;
    int i;

    setvbuf(stdout, NULL, _IONBF, 0);
    (void) argc;
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "GIDTOP");
    } else
	strcpy(top, "GIDTOP");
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
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    kernelCurrentGeode = GEODE;
    GeodeRegisterImage("ui", ui_geode, ui_geode_size);
    GeodeRegisterImage("ruler", ruler_geode, ruler_geode_size);
    GeodeRegisterImage("color", color_geode, color_geode_size);
    GeodeRegisterImage("styles", styles_geode, styles_geode_size);
    GeodeRegisterImage("text", text_geode, text_geode_size);
    GeodeRegisterImage("pen", pen_geode, pen_geode_size);
    GeodeRegisterImage("inkdbobj", inkdbobj_geode, inkdbobj_geode_size);

    app = GeodeLoad("inkdbobj", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(app != 0);
    if (!app) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    CHECK(GeodeFind("pen     ", GEODE_NAME_SIZE, 0, 0) != 0);
    st = ProcGetLibraryEntry(app, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(app, 1);
    WAIT_FOR(st->IDS_attached);
    CHECK(st->IDS_attached == 1 && st->IDS_process == app);

    for (i = 1; i <= 11; i++) {
	word f = st->IDS_fails;

	step((word) i);
	printf("step %d:%s\n", i, st->IDS_fails != f ? "  (failed)" : "");
    }
    printf("geode checks: %u, failed %u (first at inkdbobj.goc line %u)\n",
	   st->IDS_checks, st->IDS_fails, st->IDS_failLine);
    for (i = 0; i < st->IDS_fails && i < 8; i++)
	printf("  failed: inkdbobj.goc line %u\n", st->IDS_failLines[i]);
    CHECK(st->IDS_checks >= 140 && !st->IDS_fails);

    /* detach: the process goes, and with it the libraries */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(app, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!GeodeFind("inkdbobj", GEODE_NAME_SIZE, 0, 0));
    CHECK(!GeodeFind("inkdbobj", GEODE_NAME_SIZE, 0, 0));
    CHECK(!GeodeFind("pen     ", GEODE_NAME_SIZE, 0, 0));
    CHECK(!GeodeFind("text    ", GEODE_NAME_SIZE, 0, 0));

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
