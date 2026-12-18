/*
 * test_text.c -- the text library (Library/Text): text objects of the
 * process geode textobj (Geode/textobj.goc), not on a screen.
 *
 * The steps (checked in the geode):
 *   1. the text of a resource read; appended to;
 *   2. the selection replaced, moved by changes before it;
 *   3. replaced by the user: modified, and no longer;
 *   4. deleted: empty, and no longer; a range read;
 *   5. the selection set and deleted;
 *   6. text from and to chunks and blocks;
 *   7. the maximum length;
 *   8. an object without a text, a new object, the instance data.
 *   9. the character attribute;
 *  10. the lines (the system is booted from a GEOS top, GTXTOP, for
 *      Berkeley of USERDATA/FONT): word wrap, justification, a
 *      carriage return, a tab.
 *  11. the sizes for the geometry.
 *  12. the filters.
 *  13. the character attribute runs.
 *  14. the paragraph attribute runs.
 *  15. a position shown (not on a screen: nothing to scroll).
 *  16. the notifications for the controllers.
 *  17. overstrike mode, smart quotes.
 *  18. scrolling a view on whole lines.
 *  19. a paragraph's border and background drawn.
 *  20. a tab's leader and line drawn.
 *  21. the clipboard: items registered, held, freed, kept.
 *  22. a large text object: its text in a huge array.
 *  23. copy, paste and cut of text; an application's clipboard object.
 *  24. the attribute runs of a copy, pasted; a large object's runs.
 *  25. the lines of a large object in its regions (draft mode).
 *  26. style sheets: a style defined, applied, described, redefined,
 *      deleted.
 *  27-36. undo: replacements, typing, a font change undone and redone;
 *      changes while suspended in one chain; ignored actions.
 *  37. lines kept together over the regions of a large object: the
 *      first and last lines of a paragraph, a paragraph kept together
 *      or with the next; column and section breaks.
 *  38. a graphic in the text: its character and run, the line's height
 *      and baseline, drawn between the characters, deleted.
 *  39-42. a graphic inserted undone and redone, its deletion undone.
 *  43. a graphic with a VM chain copied into a transfer format and
 *      pasted into another object.
 *  44. a gstring in the clipboard pasted as a graphic.
 *  45. numbers formatted for variable graphics (VisTextFormatNumber).
 *  46. types: names, a context and a hyperlink to it set, got,
 *      followed, moved by a replacement, cleared.
 *  47. types copied and pasted with their names.
 *  48-49. names defined, counted, renamed; a context set by its name's
 *      text; hyperlinks redirected; names deleted (with their uses).
 *  50. TextSearchInString and TextSearchInHugeArray: whole words, case,
 *      wildcards, backward, soft hyphens, a large object's text.
 *  51-52. the object's search (wrapping, backward, not found) and
 *      replace (in a range, all, the current one, keeping the case).
 *  53. the extended styles drawn: a background color, boxed and
 *      button text; a column break drawn in a large object.
 *  54. control characters drawn (TM_DRAW_CONTROL_CHARS).
 *  (55-60 are test_spell.c's.)
 *  61. the region at a point (MSG_VIS_TEXT_REGION_FROM_POINT,
 *      MSG_VIS_LARGE_TEXT_REGION_FROM_POINT): a small object, a large
 *      one with stacked draft regions; the position relative to it.
 *  62. saved to a DB item with styles and loaded into another object
 *      (MSG_VIS_TEXT_SAVE_TO_DB_ITEM_WITH_STYLES,
 *      MSG_VIS_TEXT_LOAD_FROM_DB_ITEM_WITH_STYLES): the style, the
 *      fonts, a graphic; the item's DOS16 bytes.
 *  63. a help file of the DOS16 product (DIRLS11.000 of
 *      Tools/build/product/bbxensem/Help, embedded): its element
 *      arrays read as Port32's structures in the DOS16 layout, a page
 *      loaded into a text object; attributes and runs written, their
 *      bytes compared with DOS16's (Port32/ABI.md 14.2).
 */
#include "kernelC.h"
#include "ghal.h"
#include <Internal/videoDr.h>
#include <driver.h>

#include <stdio.h>
#include <string.h>

extern const unsigned char ui_geode[], text_geode[], textobj_geode[],
			   styles_geode[], ruler_geode[], color_geode[],
			   berkeley_fnt[], vidmem_geode[], compress_geode[],
			   dirls11_hlp[];
extern const unsigned long vidmem_geode_size;
extern const unsigned long berkeley_fnt_size;
extern const unsigned long ui_geode_size, text_geode_size, styles_geode_size,
			   textobj_geode_size, ruler_geode_size, color_geode_size,
			   compress_geode_size, dirls11_hlp_size;

/* as textobj.goc */
typedef struct {
    GeodeHandle	TOS_process;
    word	TOS_attached;
    word	TOS_checks, TOS_fails, TOS_failLine;
    word	TOS_failLines[8];
    word	TOS_modified, TOS_notModified;
    word	TOS_empty, TOS_notEmpty;
    char	TOS_text[40];
    word	TOS_line[16];
    word	TOS_geo[6];
    word	TOS_filter[2];
    word	TOS_shown;
    word	TOS_generated;
    word	TOS_types, TOS_send;
    MemHandle	TOS_countBlock;
    word	TOS_border[5];
    word	TOS_tab[2];
    word	TOS_clip;
    word	TOS_large[3];
    MemHandle	TOS_selectBlock;
    word	TOS_paste[2];
    word	TOS_runs[2];
    word	TOS_regions[6];
    char	TOS_styleDesc[80];
    word	TOS_styles[4];
    word	TOS_undo[8];
    word	TOS_keep[8];
    word	TOS_graphic[8];
    word	TOS_xfer[6];
    word	TOS_type[8];
    word	TOS_names[6];
    word	TOS_search[8];
    word	TOS_notFound;
    word	TOS_ext[8];
    word	TOS_ctrl[4];
    word	TOS_rfp[8];
    word	TOS_dbs[8];
    word	TOS_dos16[8];
    char	TOS_dos16Text[40];
} TOState;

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
    static const char *const text[] = {
	"Hello, world!", "bye, world!?", "!!?bye!!", "abcdefgh", "bh",
	"in aa blockin", "aXYde", "aXYde", "aXYde", "Hi Hi Hi",
	"Hi Hi Hi Hi Hi", "a12b-cE -.F14y#", "a12b-cE -.F14y#",
	"a12b-cE -.F14y#", "a12b-cE -.F14y#", "a12b-cE -.F14y#",
	"a12b-cE -.F14y#", "a12b-cE -.F14y#", "a12b-cE -.F14y#",
	"a12b-cE -.F14y#", "a12b-cE -.F14y#", "a12b-cE -.F14y#",
	"a12b-cE -.F14y#", "a12b-cE -.F14y#", "a12b-cE -.F14y#",
	"a12b-cE -.F14y#", "a12b-cE -.F14y#", "a12b-cE -.F14y#",
	"a12b-cE -.F14y#", "a12b-cE -.F14y#", "a12b-cE -.F14y#",
	"a12b-cE -.F14y#", "a12b-cE -.F14y#", "a12b-cE -.F14y#",
	"a12b-cE -.F14y#", "a12b-cE -.F14y#", "a12b-cE -.F14y#",
	"a12b-cE -.F14y#", "a12b-cE -.F14y#", "a12b-cE -.F14y#",
	"a12b-cE -.F14y#", "a12b-cE -.F14y#", "a12b-cE -.F14y#",
	"a12b-cE -.F14y#",
	"a12b-cE -.F14y#", "a12b-cE -.F14y#", "a12b-cE -.F14y#",
	"a12b-cE -.F14y#", "a12b-cE -.F14y#", "a12b-cE -.F14y#",
	"a12b-cE -.F14y#", "a12b-cE -.F14y#", "a12b-cE -.F14y#",
	"a12b-cE -.F14y#"
    };
    GeodeHandle app, mdrv;
    GeodeLoadError e;
    TOState *st;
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
	strcpy(slash + 1, "GTXTOP");
    } else
	strcpy(top, "GTXTOP");
    ghal_fs_mkdir(top);
    Put("PRIVDATA", NULL, 0);	/* the clipboard file */
    {
        char clip[300];

        /* no clipboard file of an earlier run: the runs share the
         * top, and what one leaves in it must not reach the next */
        snprintf(clip, sizeof(clip), "%s%cPRIVDATA%cClipboard", top, sep,
                 sep);
        (void) ghal_fs_delete(clip);
    }
    {
	/* each run starts with an empty clipboard: the file a previous
	 * run left behind only grows, until its VM header is full */
	char clip[300];

	snprintf(clip, sizeof(clip), "%s%cPRIVDATA%cClipboard", top, sep,
		 sep);
	(void) remove(clip);
    }
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    /* (step 63) a help file of the DOS16 product */
    Put("dirls11", dirls11_hlp, dirls11_hlp_size);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    kernelCurrentGeode = GEODE;
    GeodeRegisterImage("ui", ui_geode, ui_geode_size);
    GeodeRegisterImage("ruler", ruler_geode, ruler_geode_size);
    GeodeRegisterImage("color", color_geode, color_geode_size);
    GeodeRegisterImage("styles", styles_geode, styles_geode_size);
    GeodeRegisterImage("text", text_geode, text_geode_size);
    GeodeRegisterImage("textobj", textobj_geode, textobj_geode_size);
    GeodeRegisterImage("compress", compress_geode, compress_geode_size);
    /* bitmaps to draw into (step 19) */
    FileSetStandardPath(SP_VIDEO_DRIVERS);
    mdrv = GeodeUseDriver("vidmem.geo", VIDEO_PROTO_MAJOR,
			  VIDEO_PROTO_MINOR, &e);
    CHECK(mdrv != 0);
    GeodeSetDefaultDriver(GDDT_MEMORY_VIDEO, mdrv);
    FileSetStandardPath(SP_TOP);

    app = GeodeLoad("textobj", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(app != 0);
    if (!app) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    CHECK(GeodeFind("text    ", GEODE_NAME_SIZE, 0, 0) != 0);
    st = ProcGetLibraryEntry(app, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(app, 1);
    WAIT_FOR(st->TOS_attached);
    CHECK(st->TOS_attached == 1 && st->TOS_process == app);

    for (i = 1; i <= 54; i++) {
	step((word) i);
	if (strcmp(st->TOS_text, text[i - 1]))
	    printf("step %d: \"%s\"\n", i, st->TOS_text);
	CHECK(!strcmp(st->TOS_text, text[i - 1]));
    }
    for (i = 61; i <= 63; i++) {
	step((word) i);
	CHECK(!strcmp(st->TOS_text, text[53]));
    }
    printf("region from point: small %u; large %u regions, %u of %u "
	   "points, right edge %u, large message %u\n", st->TOS_rfp[0],
	   st->TOS_rfp[1], st->TOS_rfp[2], 3 * st->TOS_rfp[1] - 2,
	   st->TOS_rfp[3], st->TOS_rfp[4]);
    printf("db with styles: %u transfer style, flags %x, %u graphic "
	   "branch; loaded text %u, %u style, style %u, graphic %u high; "
	   "DOS16 bytes %u\n", st->TOS_dbs[0], st->TOS_dbs[1],
	   st->TOS_dbs[2], st->TOS_dbs[3], st->TOS_dbs[4], st->TOS_dbs[5],
	   st->TOS_dbs[6], st->TOS_dbs[7]);
    printf("DOS16 help file: compress %u, %u char attrs (copy %s), para "
	   "attr %u bytes, page %u of %u bytes, \"%s\", token %u, font %x "
	   "%u\n", st->TOS_dos16[0], st->TOS_dos16[1] & 0xff,
	   (st->TOS_dos16[1] & 0x100) ? "same" : "differs", st->TOS_dos16[2],
	   st->TOS_dos16[4], st->TOS_dos16[3], st->TOS_dos16Text,
	   st->TOS_dos16[5], st->TOS_dos16[6], st->TOS_dos16[7]);
    CHECK(st->TOS_dos16[0] == 2 && st->TOS_dos16[1] == (0x100 | 11) &&
	  st->TOS_dos16[4] == 210 && st->TOS_dos16[5] == 4);
    printf("lines:");
    for (i = 0; i < 16; i++)
	printf(" %u", st->TOS_line[i]);
    printf("\n");
    printf("geometry: line %u, average %u, min %u, simple min %u; "
	   "height at 100: %u, cached %u\n",
	   st->TOS_geo[0], st->TOS_geo[1], st->TOS_geo[2], st->TOS_geo[3],
	   st->TOS_geo[4], st->TOS_geo[5]);
    printf("modified %u, not modified %u, empty %u, not empty %u\n",
	   st->TOS_modified, st->TOS_notModified, st->TOS_empty,
	   st->TOS_notEmpty);
    /* (an attribute change marks the text user modified, as the asm's
     * ReflectChange: once in step 9, once in step 11; a paste is the
     * user's change: once in step 23) */
    CHECK(st->TOS_modified == 6 && st->TOS_empty == 1);

    printf("border: height %u, baseline %u, left at %u, pixels %x %x\n",
	   st->TOS_border[0], st->TOS_border[1], st->TOS_border[2],
	   st->TOS_border[3], st->TOS_border[4]);
    printf("large: %u, after delete %u, got %u\n", st->TOS_large[0],
	   st->TOS_large[1], st->TOS_large[2]);
    printf("paste: copied %u, pasted %u\n", st->TOS_paste[0],
	   st->TOS_paste[1]);
    printf("runs: char %u, para %u\n", st->TOS_runs[0], st->TOS_runs[1]);
    printf("regions: %u, first %u lines %u high, lines %u; then %u, %u\n",
	   st->TOS_regions[0], st->TOS_regions[1], st->TOS_regions[2],
	   st->TOS_regions[3], st->TOS_regions[4], st->TOS_regions[5]);
    printf("styles: %u, other's style %u, redefined font %x, after delete "
	   "%u; \"%s\"\n", st->TOS_styles[0], st->TOS_styles[1],
	   st->TOS_styles[2], st->TOS_styles[3], st->TOS_styleDesc);
    printf("undo: replaced %u, typed %u, font %x, suspended %u\n",
	   st->TOS_undo[0], st->TOS_undo[1], st->TOS_undo[2],
	   st->TOS_undo[3]);
    printf("keep: %u per region, long %u lines; first lines %u, last "
	   "lines %u, together %u, with next %u; sections: %u regions, "
	   "second %u lines\n", st->TOS_keep[0], st->TOS_keep[1],
	   st->TOS_keep[2], st->TOS_keep[3], st->TOS_keep[4],
	   st->TOS_keep[5], st->TOS_keep[6], st->TOS_keep[7]);
    printf("graphic: line height %u, baseline %u; drawn at %u, %u wide "
	   "(\"a\" %u); height after delete %u; undone %u, redone %u\n",
	   st->TOS_graphic[0], st->TOS_graphic[1], st->TOS_graphic[2],
	   st->TOS_graphic[3], st->TOS_graphic[4], st->TOS_graphic[5],
	   st->TOS_graphic[6], st->TOS_graphic[7]);
    printf("graphic transfer: pasted %u, height %u; gstring pasted %u, "
	   "%u by %u\n", st->TOS_xfer[0], st->TOS_xfer[1], st->TOS_xfer[2],
	   st->TOS_xfer[3], st->TOS_xfer[4]);
    printf("numbers formatted: %u of 10\n", st->TOS_xfer[5]);
    printf("types: name by index %u, hyperlink %u, followed to %u-%u, "
	   "moved %u, cleared %u\n", st->TOS_type[0], st->TOS_type[1],
	   st->TOS_type[2], st->TOS_type[3], st->TOS_type[4],
	   st->TOS_type[5]);
    printf("types pasted: other file's context %u, hyperlink %u\n",
	   st->TOS_type[6], st->TOS_type[7]);
    printf("names: files listed %u, context by text %u, redirected %u, "
	   "deleted %u; moniker type %u, %u wide\n", st->TOS_names[0],
	   st->TOS_names[1], st->TOS_names[2], st->TOS_names[3],
	   st->TOS_names[4], st->TOS_names[5]);
    printf("search: in strings %u, in the object %u, not found replies "
	   "%u\n", st->TOS_search[0], st->TOS_search[1], st->TOS_search[2]);
    printf("extended styles: runs %u (%u %u %u, shadow at %u), button "
	   "frame %x; column break %u of 100 pixels, above %u\n",
	   st->TOS_ext[0], st->TOS_ext[1], st->TOS_ext[2], st->TOS_ext[3],
	   st->TOS_ext[4], st->TOS_ext[5], st->TOS_ext[6], st->TOS_ext[7]);
    printf("control characters: black %u, shown %u in %u places (line "
	   "%u high)\n", st->TOS_ctrl[0], st->TOS_ctrl[1], st->TOS_ctrl[2],
	   st->TOS_ctrl[3]);
    printf("tab: leader %x, line %x\n", st->TOS_tab[0], st->TOS_tab[1]);
    printf("notify: generated %u, types %x, send %x\n", st->TOS_generated, st->TOS_types, st->TOS_send);
    printf("geode checks: %u, failed %u (first at textobj.goc line %u)\n",
	   st->TOS_checks, st->TOS_fails, st->TOS_failLine);
    for (i = 0; i < st->TOS_fails && i < 8; i++)
	printf("  failed: textobj.goc line %u\n", st->TOS_failLines[i]);
    CHECK(st->TOS_checks >= 100 && !st->TOS_fails);

    /* detach: the process goes, and with it the libraries */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(app, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!GeodeFind("textobj ", GEODE_NAME_SIZE, 0, 0));
    WAIT_FOR(!GeodeFind("text    ", GEODE_NAME_SIZE, 0, 0));
    WAIT_FOR(!GeodeFind("ui      ", GEODE_NAME_SIZE, 0, 0));
    CHECK(!GeodeFind("textobj ", GEODE_NAME_SIZE, 0, 0));
    CHECK(!GeodeFind("text    ", GEODE_NAME_SIZE, 0, 0));
    CHECK(!GeodeFind("ui      ", GEODE_NAME_SIZE, 0, 0));

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
