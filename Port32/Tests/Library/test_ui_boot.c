/*
 * test_ui_boot.c -- the UI booted as the kernel boots it (BootLoadUI)
 * from a GEOS top (GUBTOP, with Berkeley and Cooper Black, TrueType,
 * in USERDATA/FONT) with "[ui] specific = motif": the UI's process
 * starts the system on the host video driver hostvid ("[screen 0]"),
 * its own application and field, the system field, and the application
 * uiboot (Geode/uiboot.goc) of "[ui] execOnStartup", whose primary
 * window holds a display group with a document window.  Where the
 * display is X11, on a screen of its own (Xvfb).
 *
 * The steps:
 *   - booted: the specific UI motif, uiboot up and opened;
 *   1. uiboot's application an OLApplication, its primary an OLBaseWin
 *      on the screen;
 *   - the UI's process detached: uiboot goes, the UI ends its process
 *     and, used by no one, goes with the specific UI.
 */
#include "kernelC.h"
#include <Internal/videoDr.h>
#include <Internal/im.h>
#include <input.h>
#include <geosdriver.h>
#include <initfile.h>
#include <sysstats.h>
#include <system.h>
#include "ghal.h"
#include <sound.h>
#include <Internal/soundDrv.h>
#include "tsnddrv.h"
#include <print.h>		/* (PrinterMode: the "summons" variant) */
/* as spool.goh and Internal/spoolInt.h have them */
#define PQT_HIGH	0
#define SO_COLLATE	0x40
#define SO_SCALE	0x04		/* (the "printctrl" variant) */
#define PPT_FILE	4

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char ui_geode[], uiboot_geode[], motif_geode[],
			   hostvid_geode[], vidmem_geode[], berkeley_fnt[],
			   text_geode[], styles_geode[], sound_geode[], ruler_geode[],
			   color_geode[], spell_geode[],
			   stream_geode[], tsnddrv_geode[], truetype_geode[],
			   cooper_ttf[], bricks_bg[], kbd_geode[],
			   thwr_geode[], pen_geode[],
			   spool_geode[], pscript_geode[], epson9_geode[],
			   filestr_geode[], eps_geode[], compress_geode[],
			   math_geode[];
extern const unsigned long ui_geode_size, uiboot_geode_size,
			   motif_geode_size, hostvid_geode_size,
			   vidmem_geode_size, berkeley_fnt_size,
			   text_geode_size, styles_geode_size, sound_geode_size,
			   ruler_geode_size, color_geode_size, spell_geode_size,
			   stream_geode_size, tsnddrv_geode_size,
			   truetype_geode_size, cooper_ttf_size, bricks_bg_size,
			   kbd_geode_size, thwr_geode_size, pen_geode_size,
			   spool_geode_size, pscript_geode_size,
			   epson9_geode_size, filestr_geode_size,
			   eps_geode_size, compress_geode_size,
			   math_geode_size;

/* (math.h's, which this host program does not include: the token of
 * Currency With Commas, the first user's format's: the size of the
 * format array's header) */
#define UB_FORMAT_ID_CURRENCY_WITH_COMMAS	0x81e5
#define UB_FORMAT_ARRAY_HEADER_SIZE		8

/* as uiboot.goc */
typedef struct {
    GeodeHandle		UBS_process;
    word		UBS_attached;
    word		UBS_opened;
    word		UBS_checks, UBS_fails, UBS_failLine;
    word		UBS_failLines[8];
    WindowHandle	UBS_primaryWin;
    WindowHandle	UBS_groupWin;
    unsigned short	UBS_displayNotices;
    unsigned short	UBS_listNotices;
    unsigned short	UBS_lastNum;
    char		UBS_lastName[16];
    unsigned char	UBS_lastOverlapping;
    short		UBS_gw, UBS_gh;
    short		UBS_dl, UBS_dt, UBS_dw, UBS_dh;
    short		UBS_sys[6];
    optr		UBS_maxIcon, UBS_restoreIcon;
    optr		UBS_pin;
    short		UBS_pinned[4];
    short		UBS_long[4];
    unsigned short	UBS_itemApplies, UBS_itemApply[3];
    unsigned short	UBS_boolApplies, UBS_boolApply[3];
    unsigned short	UBS_radioApplies, UBS_radioSel;
    unsigned short	UBS_checkApplies, UBS_checkSel;
    unsigned short	UBS_sizeApplies, UBS_sizeSel;
    short		UBS_sizeButton[2];
    word		UBS_scrollApplies, UBS_scrollAction;
    dword		UBS_scrollValue;
    short		UBS_scrollBar[3];
    word		UBS_scrollDrag;
    short		UBS_view[4];
    short		UBS_slist[5];
    unsigned short	UBS_dlist[4];
    short		UBS_glyph[5];
    word		UBS_text[6];
    word		UBS_text2[8];
    word		UBS_text3[8];
    word		UBS_text4[6];
    word		UBS_gtext[20];
    char		UBS_name[12];
    short		UBS_scroll[4];
    word		UBS_gadget[4];
    word		UBS_dlg[4];
    word		UBS_std[5];
    char		UBS_stdText[32];
    word		UBS_count[3];
    char		UBS_countText[8];
    word		UBS_fsel[3];
    word		UBS_fselSel[6][2];
    char		UBS_fselName[6][36];
    char		UBS_fselPath[2][64];
    word		UBS_ctl[6];
    word		UBS_ctlAt[8][4];
    word		UBS_tgrp[3];
    word		UBS_docCtl[5];
    word		UBS_docDlg[9];
    word		UBS_docGrp[7];
    word		UBS_iacp[14];
    word		UBS_doc[14];
    word		UBS_docAs[7];
    word		UBS_docOb[8];
    word		UBS_fcn[16];
    word		UBS_low[8];
    word		UBS_snd[6];
    word		UBS_stub[24];
    word		UBS_ssc;
    word		UBS_txc;
    word		UBS_psc;
    word		UBS_fc;
    word		UBS_bc;
    word		UBS_tcc;
    word		UBS_tc;
    word		UBS_ruler;
    word		UBS_wander;
    word		UBS_tmouse;
    word		UBS_color;
    word		UBS_colorOuts;
    word		UBS_thc;
    word		UBS_src;
    word		UBS_spell;
    word		UBS_thes;
    word		UBS_kmr[12];
    /* the field changing size (step 397): 1 the primary's position
     * kept as a ratio, 2 its bounds and flags back in pixels after the
     * change, 4 where it was (to a pixel); 8 the document title as the
     * minimized primary's icon caption, 16 the window list entry's
     * (step 312); 32 sized as desired, as large again */
    word		UBS_fsc;
    word		UBS_gec;
    word		UBS_gpc;
    word		UBS_pages[4];
    word		UBS_gdc;
    word		UBS_gvc;
    dword		UBS_scale[5];
    word		UBS_gtc;
    word		UBS_emc;
    word		UBS_femc;
    word		UBS_taskbar;
    sword		UBS_tbBounds[4];
    word		UBS_bg;
    word		UBS_bgSize[2];
    sword		UBS_bgArea[3];
    word		UBS_discard;
    word		UBS_drag;
    sword		UBS_dragOrigin[2];
    sword		UBS_dragWin[4];
    word		UBS_textFocus;
    word		UBS_tabs;
    sword		UBS_tabSel[4];
    sword		UBS_tabUnsel[4];
    word		UBS_kbd;
    word		UBS_kbdChar;
    sword		UBS_kbdBounds[4];
    word		UBS_tview;
    sword		UBS_tviewOrg;
    word		UBS_pen;
    sword		UBS_penWin[4];
    word		UBS_inks;
    word		UBS_inkPoints, UBS_inkStrokes;
    sword		UBS_inkBounds[4];
    word		UBS_hwr;
    sword		UBS_hwrWin[4];
    char		UBS_hwrText[16];
    word		UBS_ink;
    sword		UBS_inkWin[4];
    word		UBS_inkPts, UBS_inkNStrokes;
    sword		UBS_inkBox[4];
    word		UBS_inkCtl;
    sword		UBS_mpWin[4];
    sword		UBS_mpPos[2];
    sword		UBS_inkSel[4];
    word		UBS_pzc;
    word		UBS_pzcVal[10];
    word		UBS_pzcExp[5];
    word		UBS_pzcApply;
    word		UBS_pzcRep[4];
    word		UBS_pzcChanges;
    word		UBS_pzcMax;
    word		UBS_ss;
    word		UBS_ssVal[16];
    word		UBS_ssMax;
    word		UBS_ssMargins[5];
    word		UBS_pc;
    word		UBS_pcDB[2];
    word		UBS_pcVerify, UBS_pcDocName, UBS_pcStart, UBS_pcJobs;
    word		UBS_pcProgress;
    word		UBS_pcJob[4];
    char		UBS_pcFile[48];
    word		UBS_pcDone;
    word		UBS_cp;
    word		UBS_cpJob[3];
    word		UBS_cpVal[16];
    /* the express menu object manager of the spooler (spoolEMOM, the
     * "spoolpanel" variant, 530 to 539): UBS_emom: 1 its trigger in
     * the field's express menu (an EMTrigger, usable, acking to an
     * EMObjectManager), 2 its moniker "Printer Status", 4 its action
     * the spooler's MSG_SPOOL_SHOW_PRINTER_CONTROL_PANEL with
     * HINT_TRIGGER_BRINGS_UP_WINDOW, 8 the panel up by it, 16 down
     * again, 32 a trigger in a second express menu that came (UBEMC),
     * 64 out of it when that menu went, 128 the manager detached: no
     * trigger in the field's menu, its records freed; UBS_emomVal: the
     * manager's object count and number of menus after 535, 537, 539 */
    word		UBS_emom;
    word		UBS_emomVal[6];
    /* the panel's bounds when the trigger brought it up (532), the
     * field's width and height */
    sword		UBS_emomPanel[6];
    /* the help controller (Library/User/Help, the "help" variant, 550
     * to 569): UBS_help: 1 a help file made (GeoWrite's way: three
     * pages, a link each), 2 normal help up on its TOC (the context,
     * file, title, text), 4 a link followed by the keys of the help
     * text, 8 gone back, 16 the features of both types of help and
     * their dialog's hints, 32 closed (no file, no history), 64 first
     * aid up on the TOC (the first aid list on the TOC), 128 its
     * chapter, 256 its article (the list on each), 512 the TOC chosen
     * in the list, 1024 a link followed and jumped back, 2048 closed;
     * UBS_helpVal: the pages stored, up, the first aid list's
     * selection, the features of normal help and of first aid; the
     * last context, title, text read */
    word		UBS_help;
    word		UBS_helpVal[5];
    char		UBS_helpCtx[22];
    char		UBS_helpTitle[32];
    char		UBS_helpText[48];
    /* (the "help" variant, 570 to 589) UBS_help2: 1 a compressed help
     * file made (the pages compressed as GeoWrite does, each smaller),
     * 2 normal help up on its TOC (the compression library loaded),
     * 4 a link followed, 8 closed (the library freed); the system's
     * help objects (UIApp's): 16 on the UI's help GCN list and usable,
     * 32 MSG_META_BRING_UP_HELP of a dialog with a help context (no
     * help controller of the application) up in SysHelpObject on the
     * context, 64 it dismissed when the application lost the full
     * screen, 128 system modal help up in SysModalHelpObject, 256 it
     * closed; UBS_help2Val: the pages' bytes uncompressed and
     * compressed */
    word		UBS_help2;
    word		UBS_help2Val[2];
    /* the float format controller of the math library (the "format"
     * variant, 600 to 611): UBS_fmt: 1 math loaded, the format array
     * made, the controller up; 2 the list read; 4 a format applied;
     * 8 the user's format dialog up; 16 a user's format made;
     * 32 edited; 64 deleted (the question answered); 128 the date
     * format chosen; UBS_fmtVal (UBFmtRead): 0 the list's items, 1 its
     * selection, 2 the selections the output was told of, 3 the user's
     * formats of the array, 4 the token applied, 5 the token of the
     * user's format, 6 the samples found (bit n: ubFmtExpect[n]), 7 the
     * user's dialog's samples found (the same), 8 the moniker asked for
     * of item 31; UBS_fmtStr: the numbers formatted: 0 with the format
     * applied, 1 with the user's format, 2 edited, 3 a long date, 4 a
     * short date, 5 a 24 hour time */
    word		UBS_fmt;
    word		UBS_fmtVal[10];
    char		UBS_fmtStr[6][32];
} UBState;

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
/* the spell library's data file name of the directory dir into
 * USERDATA\DICTS */
static void CopyDict(const char *dir, const char *name)
{
    static char buf[32768];
    char src[300], dst[300];
    ghal_file *in = NULL, *out = NULL;
    size_t n = 0, done = 0;

    snprintf(src, sizeof(src), "%s%c%s", dir, sep, name);
    snprintf(dst, sizeof(dst), "%s%cUSERDATA%cDICTS%c%s", top, sep, sep,
	     sep, name);
    CHECK(ghal_fs_open(src, GHAL_FS_READ, &in) == GHAL_OK);
    CHECK(ghal_fs_open(dst, GHAL_FS_WRITE | GHAL_FS_CREATE |
			    GHAL_FS_TRUNCATE, &out) == GHAL_OK);
    if (!in || !out)
	return;
    while (ghal_fs_read(in, buf, sizeof(buf), &n) == GHAL_OK && n) {
	ghal_fs_write(out, buf, n, &done);
	CHECK(done == n);
    }
    ghal_fs_close(in);
    ghal_fs_close(out);
}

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

/* Get: a file of the test's GEOS tree (NULL: not there) */
static char *Get(const char *rel, size_t *len)
{
    char path[300], *p, *buf;
    FILE *f;
    long n;

    snprintf(path, sizeof(path), "%s%c%s", top, sep, rel);
    for (p = path; *p; p++)
	if (*p == '/')
	    *p = sep;
    f = fopen(path, "rb");
    if (!f)
	return NULL;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = malloc((size_t) n + 1);
    *len = fread(buf, 1, (size_t) n, f);
    buf[*len] = 0;
    fclose(f);
    return buf;
}

/* Count: how often s is in buf */
static int Count(const char *buf, size_t len, const char *s)
{
    size_t n = strlen(s), i;
    int c = 0;

    for (i = 0; i + n <= len; i++)
	if (!memcmp(buf + i, s, n))
	    c++;
    return c;
}

/* SpoolFiles: the spool files (spoolNNN.dat) left in PRIVDATA/SPOOL */
static int SpoolFiles(void)
{
    char path[300], name[260];
    ghal_dir *dir;
    ghal_fs_info info;
    int n = 0;

    snprintf(path, sizeof(path), "%s%cPRIVDATA%cSPOOL", top, sep, sep);
    if (ghal_fs_opendir(path, &dir) != GHAL_OK)
	return -1;
    while (ghal_fs_readdir(dir, name, sizeof(name), &info) == GHAL_OK)
	if ((name[0] == 's' || name[0] == 'S') &&
	    (name[1] == 'p' || name[1] == 'P'))
	    n++;
    ghal_fs_closedir(dir);
    return n;
}

/* Printed: the job printed to DOCUMENT/name (the spool file gone, the
 * output's PostScript trailer there) */
static int Printed(const char *name)
{
    char rel[80], *b;
    size_t n = 0;
    int ok;

    snprintf(rel, sizeof(rel), "DOCUMENT/%s", name);
    b = Get(rel, &n);
    ok = b && n > 12 && !memcmp(b + n - 12, "%%Trailer\r\n\x04", 12) &&
	 SpoolFiles() == 0;
    free(b);
    return ok;
}

/* PrintedFile: the PostScript a job of the "printctrl" variant printed
 * to DOCUMENT/<its file> (one page, its title) */
static void PrintedFile(const char *file)
{
    char rel[80];
    char *ps;
    size_t len = 0;

    snprintf(rel, sizeof(rel), "DOCUMENT/%s", file[0] == '/' ? file + 1 :
	     file);
    ps = Get(rel, &len);
    printf("%s: %lu bytes\n", rel, (unsigned long) len);
    CHECK(ps != NULL);
    if (!ps)
	return;
    CHECK(len > 1000 && !memcmp(ps, "%!PS-Adobe-3.0\r\n", 16));
    CHECK(Count(ps, len, "%%Title: UB Print\r\n") == 1);
    CHECK(Count(ps, len, "%%Page: ") == 1);
    free(ps);
}

/* SysNotify: an application of execOnStartupBG that is not there
 * (LoadApplicationWithErrorMessage): go on */
static int notifies;
static char notifyText[160];

static word Notify(word flags, const char *string1, const char *string2)
{
    notifies++;
    snprintf(notifyText, sizeof(notifyText), "%s %s",
	     string1 ? string1 : "", string2 ? string2 : "");
    return (flags & SNF_CONTINUE) ? SNF_CONTINUE : 0;
}

/* a click of the first button at x, y on the screen, through the input
 * manager (as a mouse driver would send it) */
static void ToIM(Message m, word cx, word dx, word bp)
{
    IMParams p;

    p.IMP_cx = cx;
    p.IMP_dx = dx;
    p.IMP_bp = bp;
    p.IMP_si = 0;
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(ImInfoInputProcess(), 0), m,
		 &p, sizeof(p), NULL, 0);
}

static void Click(word x, word y)
{
    static word now = 1000;

    ToIM(MSG_IM_PTR_CHANGE, x, y, PI_absX | PI_absY);
    TimerSleep(2);
    now += 1000;
    ToIM(MSG_IM_BUTTON_CHANGE, now, 0, BUTTON_0 | BI_PRESS);
    TimerSleep(2);
    now += 10;
    ToIM(MSG_IM_BUTTON_CHANGE, now, 0, BUTTON_0);
}

/* a stroke of the pen from x, y through the points (dx, dy apart),
 * through the input manager */
static void Stroke(word x, word y, const sword (*d)[2], int n)
{
    static word now = 30000;
    int i;

    ToIM(MSG_IM_PTR_CHANGE, x, y, PI_absX | PI_absY);
    TimerSleep(2);
    now += 1000;
    ToIM(MSG_IM_BUTTON_CHANGE, now, 0, BUTTON_0 | BI_PRESS);
    for (i = 0; i < n; i++) {
	TimerSleep(1);
	x = (word) (x + d[i][0]);
	y = (word) (y + d[i][1]);
	ToIM(MSG_IM_PTR_CHANGE, x, y, PI_absX | PI_absY);
    }
    TimerSleep(1);
    now += 100;
    ToIM(MSG_IM_BUTTON_CHANGE, now, 0, BUTTON_0);
}

static GeodeHandle Find(const char *name)
{
    return GeodeFind(name, GEODE_NAME_SIZE, 0, 0);
}

/* the sounds of step 300 at the test driver: the error beep's trombone
 * and its three voices on at 500 Hz, the note at 880 Hz */
static void Sounds(GeodeHandle drv, int from)
{
    TsndLog *log;
    DriverRegs r;
    int i, trombone = 0, beeps = 0, note = 0, t;

    memset(&r, 0, sizeof(r));
    CHECK(drv && !DriverCall(GeodeInfoDriver(drv), TSND_GET_LOG, &r));
    log = r.DR_farPtr;
    if (!log)
	return;
    for (t = 0; t < 120 && beeps < 3; t++) {
	TimerSleep(1);
	trombone = beeps = note = 0;
	for (i = from; i < log->TL_count; i++) {
	    const TsndEvent *ev = &log->TL_ev[i];

	    if (ev->TE_fn == DRE_SOUND_SET_ENVELOPE &&
		ev->TE_si == IP_TROMBONE)
		trombone++;
	    if (ev->TE_fn == DRE_SOUND_VOICE_ON && ev->TE_ax == 500)
		beeps++;
	    if (ev->TE_fn == DRE_SOUND_VOICE_ON && ev->TE_ax == 880)
		note++;
	}
    }
    for (i = from; getenv("UIBOOT_SNDLOG") && i < log->TL_count; i++)
	printf("  ev fn %#x ax %u bx %#x cx %u si %u tick %lu\n",
	       log->TL_ev[i].TE_fn, log->TL_ev[i].TE_ax, log->TL_ev[i].TE_bx,
	       log->TL_ev[i].TE_cx, log->TL_ev[i].TE_si,
	       (unsigned long) log->TL_ev[i].TE_tick);
    printf("sounds: %d driver events, trombone %d, 500 Hz %d, 880 Hz %d\n",
	   log->TL_count - from, trombone, beeps, note);
    CHECK(trombone >= 1 && beeps >= 3 && note == 1);
}

/* the sound of step 301: one no input beep (its 800 Hz) of a content's
 * unwanted press, none of the release */
static void NoInputBeep(GeodeHandle drv, void (*step)(word))
{
    DriverRegs r;
    TsndLog *log;
    int i, from, noInput = 0, t;

    memset(&r, 0, sizeof(r));
    CHECK(drv && !DriverCall(GeodeInfoDriver(drv), TSND_GET_LOG, &r));
    log = r.DR_farPtr;
    if (!log)
	return;
    /* the voices free again (step 300's sounds over) */
    for (t = 0, i = -1; t < 200 && i != (int) log->TL_count; t++) {
	i = log->TL_count;
	TimerSleep(10);
    }
    from = log->TL_count;
    step(301);
    for (t = 0; t < 120 && !noInput; t++) {
	TimerSleep(1);
	for (i = from; i < (int) log->TL_count; i++)
	    if (log->TL_ev[i].TE_fn == DRE_SOUND_VOICE_ON &&
		log->TL_ev[i].TE_ax == 800)
		noInput++;
    }
    TimerSleep(10);
    for (i = from, noInput = 0; i < (int) log->TL_count; i++)
	if (log->TL_ev[i].TE_fn == DRE_SOUND_VOICE_ON &&
	    log->TL_ev[i].TE_ax == 800)
	    noInput++;
    printf("no input beep: %d\n", noInput);
    CHECK(noInput == 1);
}

/*
 * UIBOOT_SHOT=file: the screen (as GEOS drew it, read back from the
 * display) written as a PPM after step UIBOOT_SHOT_AT (default the
 * last), a second later or UIBOOT_SHOT_TICKS (a flashing cursor is
 * on for 40 ticks, then off for 40; Port32/tools/uiboot-shot.sh)
 */
/* UIBOOT_SHOT_AT: a step, or several separated by commas ("all": every
 * step that has a shot); with several, UIBOOT_SHOT a name with %d for
 * the step */
static int ShotAt(const char *at, int step)
{
    if (!at)
	return step == 81;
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
    const char *f = getenv("UIBOOT_SHOT"), *at = getenv("UIBOOT_SHOT_AT");
    char name[400];
    FILE *o;
    int x, y, w = 640, h = 480;

    /* UIBOOT_SHOT_SIZE=<w>x<h>: more of the screen than 640x480 (the
     * task bar of the "taskbar" variant is at the screen's bottom) */
    if (getenv("UIBOOT_SHOT_SIZE") &&
	sscanf(getenv("UIBOOT_SHOT_SIZE"), "%dx%d", &w, &h) != 2)
	w = 640, h = 480;
    /* (step < 0: the reference mode, whatever the step) */
    if (!f || (step >= 0 && !ShotAt(at, step)))
	return;
    TimerSleep((word) (getenv("UIBOOT_SHOT_TICKS")
		       ? atoi(getenv("UIBOOT_SHOT_TICKS")) : 60));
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

int main(int argc, char **argv)
{
    /* a mouse, as it were (there is no mouse driver): not keyboard
     * only, so the system menu has its icons and menus can be pinned */
#define UB_INI_UI "[ui]\r\ngeneric = ui\r\nspecific = motif\r\n" \
	"execOnStartup = uiboot\r\n" \
	"execOnStartupBG = ubnosuch\r\n"
#define UB_INI_REST "[screen 0]\r\ndriver = hostvid\r\n" \
	"device = Host Display: 640x480\r\n" \
	"[input]\r\nkeyboardOnly = false\r\n" \
	"[sound]\r\nsynthDriver = tsnddrv.geo\r\n"
    /* (the UI does not load the spooler at its start, but in the
     * variants of the spool library: UserLoadSpooler) */
    static const char ini[] = UB_INI_UI "noSpooler = true\r\n" UB_INI_REST;
    static const char spoolIni[] = UB_INI_UI UB_INI_REST;
    GeodeLoadError e;
    char *slash;
    GeodeHandle ui, app;
    UBState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    int i;

    setvbuf(stdout, NULL, _IONBF, 0);
    /* "menuhdr": the menu bar in the header of a maximized window
     * (windowOptions: UIWO_COMBINE_HEADER_AND_MENU_IN_MAXIMIZED_WINDOWS
     * set), steps 319, 320 only */
    int menuHdr = argc > 1 && !strcmp(argv[1], "menuhdr");
    /* "spell" <dictionaries>: the spell check controller, steps 386 to
     * 389, on the German dictionary of the spell library (DE_DE.DCT) */
    int spell = argc > 2 && !strcmp(argv[1], "spell");
    /* "thes" <thesauri>: the thesaurus controller, steps 390 to 392, on
     * the German thesaurus (DE_DE.THS) */
    int thes = argc > 2 && !strcmp(argv[1], "thes");
    /* "taskbar": the task bar on ([motif options] taskBarEnabled, at
     * the bottom), steps 427 to 431 */
    int taskBar = argc > 1 && !strcmp(argv[1], "taskbar");
    /* "bg": a background picture on the field ([ui] background: Bricks
     * of the product, tiled), steps 432, 433 */
    int bg = argc > 1 && !strcmp(argv[1], "bg");
    /* "kbd": the floating keyboard on the keyboard driver (US, its
     * keys' characters), steps 444 to 446; not in the others: their
     * keys are made without scan codes, which a driver needs for the
     * shortcuts of a key (KS_PHYSICAL) */
    int kbdVar = argc > 1 && !strcmp(argv[1], "kbd");
    /* "pen": pen mode ([system] penBased; no handwriting library, the
     * default palm.geo is not there), strokes on a view whose presses
     * are ink, steps 450 to 452 */
    /* "hwr": the same with a handwriting library ([ui] hwr: thwr.geo of
     * the test), then ink and a gesture on a line of text, steps 453 to
     * 455 */
    /* "ink": pen mode with the ink object of the pen library in a view
     * (as Appl/SDK_C/SimpInk has it): strokes, the backspace gesture,
     * the eraser, undo, steps 456 to 461; the ink controller, the
     * selector, copy and the paste into an InkMPClass object dragged as
     * a bitmap, steps 462 to 467 */
    int hwr = argc > 1 && !strcmp(argv[1], "hwr");
    int inkVar = argc > 1 && !strcmp(argv[1], "ink");
    int pen = hwr || inkVar || (argc > 1 && !strcmp(argv[1], "pen"));
    /* "pzc": the PageSizeControl of the spool library (loaded by
     * uiboot then): the document's size from the GCN list, a size of
     * the list, landscape, a custom width, an envelope, a margin,
     * apply, a new document size, the largest page, steps 470 to 480 */
    int pzcVar = argc > 1 && !strcmp(argv[1], "pzc");
    /* "format": the float format controller of the math library (loaded
     * by uiboot then) with a format array of a document: its list,
     * Currency With Commas chosen and applied, a format of the user made
     * ("Mine", 3 decimals), edited (1 decimal) and deleted, the
     * pre-defined date and time formats, steps 600 to 611 */
    int fmtVar = argc > 1 && !strcmp(argv[1], "format");
    /* "summons": the print dialog of the spool library (SpoolSummons-
     * Class, in a copy of its PrintUI made by uiboot) with two printers
     * (PostScript to a file, an Epson): the printer list, the qualities
     * of each, the page range, copies and collating, the print mode,
     * the options dialog (SpoolChangeClass) with the paper's largest
     * width, printing to a file, the paper announced, the margins,
     * steps 490 to 499 */
    int ssVar = argc > 1 && !strcmp(argv[1], "summons");
    /* "printctrl": the PrintControl of the spool library (PrintControl-
     * Class, made by uiboot in its primary) with the printers of
     * "summons": its print dialog up (the output told), printing to a
     * file (verified by the application, its name asked for, the
     * progress dialog, the job to the spooler: the PostScript in the
     * file), a document larger than the paper (the SizeVerifyDialog:
     * scaled, then not printed), the application giving up, the
     * PrintControl not usable, steps 500 to 512 */
    int pcVar = argc > 1 && !strcmp(argv[1], "printctrl");
    /* "spoolpanel": the printer control panel of the spooler (loaded by
     * the UI at its start) with the printers of "summons" and three
     * jobs to a file that wait ([spool] noPrinting): the printer list
     * (the Epson, "Print to File", the one with jobs chosen), the jobs
     * in the queue's order, what the triggers may do with the one
     * selected, make next, make last, cancel (the queue as SpoolInfo
     * gives it), the Epson's empty queue, closed, steps 520 to 529; the
     * spooler's express menu object manager: its "Printer Status"
     * trigger in the field's express menu bringing the panel up, one in
     * a second express menu that comes and goes, the manager detached,
     * steps 530 to 540 */
    int cpVar = argc > 1 && !strcmp(argv[1], "spoolpanel");
    /* "help": the help controller (Library/User/Help) on a help file
     * made by uiboot the way GeoWrite makes one: normal help up for a
     * context, a link followed by keys, gone back, closed; first aid
     * through its chapter and article, the TOC chosen, jumped back,
     * closed; the hints of both, steps 550 to 569 */
    int helpVar = argc > 1 && !strcmp(argv[1], "help");
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "GUBTOP");
    } else
	strcpy(top, "GUBTOP");
    ghal_fs_mkdir(top);
    /* the test ends without a shutdown */
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
    }
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    /* the sound library on the test driver, which logs what it is told */
    Put("SYSTEM/SOUND", NULL, 0);
    Put("SYSTEM/stream.geo", stream_geode, stream_geode_size);
    Put("SYSTEM/sound.geo", sound_geode, sound_geode_size);
    Put("SYSTEM/SOUND/tsnddrv.geo", tsnddrv_geode, tsnddrv_geode_size);
    /* the keyboard driver (US) of the "kbd" variant */
    Put("SYSTEM/KBD", NULL, 0);
    Put("SYSTEM/KBD/kbd.geo", kbd_geode, kbd_geode_size);
    Put("SYSTEM/thwr.geo", thwr_geode, thwr_geode_size);
    /* the spooler of the "pzc" variant */
    Put("SYSTEM/spool.geo", spool_geode, spool_geode_size);
    /* the math library of the "format" variant */
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    /* the printer drivers of the "summons" variant */
    Put("SYSTEM/PRINTER", NULL, 0);
    Put("SYSTEM/PRINTER/pscript.geo", pscript_geode, pscript_geode_size);
    Put("SYSTEM/PRINTER/epson9.geo", epson9_geode, epson9_geode_size);
    /* the file port's stream driver of the "printctrl" variant */
    Put("SYSTEM/filestr.geo", filestr_geode, filestr_geode_size);
    /* (the PostScript driver's header and prolog: the EPS translator) */
    Put("SYSTEM/IMPEX", NULL, 0);
    Put("SYSTEM/IMPEX/eps.geo", eps_geode, eps_geode_size);
    /* the compression library of the "help" variant's compressed file
     * (found as compress.geo: Library/User/Help/helpLink.goc) */
    Put("SYSTEM/compress.geo", compress_geode, compress_geode_size);
    Put("PRIVDATA", NULL, 0);	/* the clipboard file */
    {
        char clip[300];

        /* no clipboard file of an earlier run: the runs share the
         * top, and what one leaves in it must not reach the next */
        snprintf(clip, sizeof(clip), "%s%cPRIVDATA%cClipboard", top, sep,
                 sep);
        (void) ghal_fs_delete(clip);
    }
    Put("PRIVDATA/SPOOL", NULL, 0);	/* (the spooler's files) */
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    /* an outline font for the font controller (step 341) */
    Put("USERDATA/FONT/TTF", NULL, 0);
    Put("USERDATA/FONT/TTF/cooper.ttf", cooper_ttf, cooper_ttf_size);
    Put("SYSTEM/FONT", NULL, 0);
    Put("SYSTEM/FONT/truetype.geo", truetype_geode, truetype_geode_size);
    /* for the file selector */
    /* the applications (the express menu's list: none) */
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("DOCUMENT/FSTEST", NULL, 0);
    Put("DOCUMENT/FSTEST/LETTERS", NULL, 0);
    Put("DOCUMENT/FSTEST/LETTERS/NOTE.TXT", "note\r\n", 6);
    Put("DOCUMENT/FSTEST/ALPHA.TXT", "alpha\r\n", 7);
    Put("DOCUMENT/FSTEST/BETA.TXT", "beta\r\n", 6);
    /* UIBOOT_REF=variant: the reference mode (see below) with the
     * product's font size, as Port32/tools/uiref-gen.py's application
     * shows it in the original GEOS */
    if (getenv("UIBOOT_REF")) {
	static char refIni[sizeof(ini) + 400];
	const char *fs = getenv("UIBOOT_FONTSIZE");

	if (!fs)
	    fs = "10";
	snprintf(refIni, sizeof(refIni), "%s[ui]\r\nfontid = berkeley\r\n"
		 "fontsize = %s\r\neditableTextFontID = berkeley\r\n"
		 "editableTextFontsize = %s\r\n"
		 "[motif options]\r\nbuttonInvertDelay = 6\r\n"
		 "activetitlebarcolor = 8\r\ngadgetRepeatDelay = 18\r\n"
		 "scrollArrowSize = 12\r\nselectColor = 135\r\n"
		 "[uiFeatures]\r\nwindowOptions = %s\r\n"
		 "expressOptions = 4041\r\nhelpOptions = 0\r\n",
		 ini, fs, fs,
		 /* (variant 14: the menus in the header when maximized) */
		 atoi(getenv("UIBOOT_REF")) == 14 ? "26720" : "2048");
	Put("geos.ini", refIni, strlen(refIni));
    } else if (spell || thes) {
	/* the spell library's German data */
	static const char sp[] = "[text]\r\ndictionary = DE_DE.DCT\r\n";
	static char spIni[sizeof(ini) + sizeof(sp)];

	snprintf(spIni, sizeof(spIni), "%s%s", ini, sp);
	Put("geos.ini", spIni, strlen(spIni));
	Put("USERDATA/DICTS", NULL, 0);
	CopyDict(argv[2], spell ? "DE_DE.DCT" : "DE_DE.THS");
    } else if (bg) {
	static const char bgk[] = "[ui]\r\nbackground = Bricks\r\n"
				  "backgroundattr = tile\r\n";
	static char bgIni[sizeof(ini) + sizeof(bgk)];

	/* (into the first [ui]: a second one is not read) */
	snprintf(bgIni, sizeof(bgIni), "%s%s", bgk, ini + 6);
	Put("geos.ini", bgIni, strlen(bgIni));
	/* (PUBDATA is USERDATA; the file by its GEOS name) */
	Put("USERDATA/BACKGRND", NULL, 0);
	Put("USERDATA/BACKGRND/Bricks", bricks_bg, bricks_bg_size);
    } else if (kbdVar) {
	static const char kb[] = "[keyboard]\r\ndriver = kbd.geo\r\n";
	static char kbIni[sizeof(ini) + sizeof(kb)];

	snprintf(kbIni, sizeof(kbIni), "%s%s", ini, kb);
	Put("geos.ini", kbIni, strlen(kbIni));
    } else if (pen) {
	static const char pn[] = "[system]\r\npenBased = true\r\n"
				 "inkTimeout = 40\r\n";
	static const char hw[] = "[ui]\r\nhwr = thwr.geo\r\n";
	static char pnIni[sizeof(ini) + sizeof(pn) + sizeof(hw)];

	/* (into the first [ui]: a second one is not read) */
	if (hwr)
	    snprintf(pnIni, sizeof(pnIni), "%s%s%s", hw, ini + 6, pn);
	else
	    snprintf(pnIni, sizeof(pnIni), "%s%s", ini, pn);
	Put("geos.ini", pnIni, strlen(pnIni));
    } else if (ssVar || pcVar || cpVar) {
	/* (no printers of the host; the timeout and print to file in the
	 * options dialog: SUIO_PRINT_TO_FILE | SUIO_TIMEOUT_RETRY; the
	 * control panel's jobs wait) */
	static const char sp[] =
	    "[spool]\r\nhostPrinters = false\r\nuiOptions = 24576\r\n"
	    "[printer]\r\nprinters = {\r\nPS File\r\nEpson\r\n}\r\n"
	    "count = 2\r\nnumPrinters = 2\r\ndefaultPrinter = 0\r\n"
	    "[PS File]\r\ndriver = pscript.geo\r\n"
	    "device = PostScript Compatible\r\nport = FILE\r\n"
	    "[Epson]\r\ndriver = epson9.geo\r\n"
	    "device = Epson FX-85 (Epson Mode)\r\nport = LPT1\r\n";
	static const char np[] = "[spool]\r\nnoPrinting = true\r\n";
	static char spIni[sizeof(ini) + sizeof(sp) + sizeof(np)];

	/* (into the first [spool]: a second one is not read) */
	snprintf(spIni, sizeof(spIni), "%s%s%s", spoolIni,
		 cpVar ? np : "", cpVar ? sp + 9 : sp);
	Put("geos.ini", spIni, strlen(spIni));
    } else if (helpVar) {
	Put("geos.ini", ini, sizeof(ini) - 1);
	/* (SP_HELP_FILES) */
	Put("USERDATA/HELP", NULL, 0);
    } else if (pzcVar) {
	/* (no printers of the host) */
	static const char sp[] = "[spool]\r\nhostPrinters = false\r\n";
	static char spIni[sizeof(ini) + sizeof(sp)];

	snprintf(spIni, sizeof(spIni), "%s%s", spoolIni, sp);
	Put("geos.ini", spIni, strlen(spIni));
    } else if (taskBar) {
	static const char tb[] = "[motif options]\r\ntaskBarEnabled = true\r\n"
				 "taskBarPosition = 2\r\n";
	static char tbIni[sizeof(ini) + sizeof(tb)];

	snprintf(tbIni, sizeof(tbIni), "%s%s", ini, tb);
	Put("geos.ini", tbIni, strlen(tbIni));
    } else if (menuHdr) {
	static const char hdr[] = "[uiFeatures]\r\nwindowOptions = 8224\r\n";
	static char hdrIni[sizeof(ini) + sizeof(hdr)];

	snprintf(hdrIni, sizeof(hdrIni), "%s%s", ini, hdr);
	Put("geos.ini", hdrIni, strlen(hdrIni));
    } else
	Put("geos.ini", ini, sizeof(ini) - 1);
    GeodeRegisterImage("ui", ui_geode, ui_geode_size);
    GeodeRegisterImage("uiboot", uiboot_geode, uiboot_geode_size);
    GeodeRegisterImage("styles", styles_geode, styles_geode_size);
    GeodeRegisterImage("text", text_geode, text_geode_size);
    GeodeRegisterImage("ruler", ruler_geode, ruler_geode_size);
    GeodeRegisterImage("color", color_geode, color_geode_size);
    GeodeRegisterImage("motif", motif_geode, motif_geode_size);
    GeodeRegisterImage("hostvid", hostvid_geode, hostvid_geode_size);
    GeodeRegisterImage("spell", spell_geode, spell_geode_size);
    GeodeRegisterImage("pen", pen_geode, pen_geode_size);

    /* booted, with the fonts of SP_FONT: uiboot of execOnStartup up */
    kernelSysNotifyHook = Notify;
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0 && ui == Find("ui      "));
    WAIT_FOR(Find("uiboot  "));
    app = Find("uiboot  ");
    CHECK(app != 0);
    CHECK(Find("motif   ") != 0);
    if (!app)
	return 1;
    /* the missing one of execOnStartupBG told, the startup gone on */
    WAIT_FOR(notifies);
    printf("notified %d: %s\n", notifies, notifyText);
    CHECK(notifies == 1 &&
	  strstr(notifyText, "Unable to load application") &&
	  strstr(notifyText, "\"ubnosuch\""));
    st = ProcGetLibraryEntry(app, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(app, 1);
    WAIT_FOR(st->UBS_opened);
    CHECK(st->UBS_attached == 1 && st->UBS_opened == 1);

    /* the reference mode: no test, the objects as they come up in
     * variant UIBOOT_REF (steps 101...), then the screen */
    if (getenv("UIBOOT_REF")) {
	step((word) (100 + atoi(getenv("UIBOOT_REF"))));
	TimerSleep(60);
	Shot(-1);
	return 0;
    }
    if (spell) {
	step(386);
	TimerSleep(60);
	Shot(386);
	step(387);
	TimerSleep(60);
	step(388);
	TimerSleep(60);
	step(389);
	TimerSleep(10);
	printf("spell check controller: %u\n", st->UBS_spell);
	CHECK(st->UBS_spell == 32767);
	printf("checks %u, fails %u (first at line %u)\n", st->UBS_checks,
	       st->UBS_fails, st->UBS_failLine);
	printf(fails ? "%d FAILED\n" : "all passed\n", fails);
	return fails != 0;
    }
    if (thes) {
	step(390);
	TimerSleep(60);
	Shot(390);
	step(391);
	TimerSleep(60);
	Shot(391);
	step(392);
	TimerSleep(10);
	printf("thesaurus controller: %u\n", st->UBS_thes);
	CHECK(st->UBS_thes == 8191);
	printf("checks %u, fails %u (first at line %u)\n", st->UBS_checks,
	       st->UBS_fails, st->UBS_failLine);
	printf(fails ? "%d FAILED\n" : "all passed\n", fails);
	return fails != 0;
    }
    if (bg) {
	int w, h, x, y, same = 1, varied = 0;
	unsigned long p0;

	step(432);
	TimerSleep(30);
	Shot(432);
	w = st->UBS_bgSize[0];
	h = st->UBS_bgSize[1];
	printf("background %u, %dx%d\n", st->UBS_bg, w, h);
	/* (the field below the primary, the screen's size as the host
	 * gives it: the picture's pixels repeat a tile further right,
	 * and are not all one color) */
	printf("field %dx%d, primary down to %d\n", st->UBS_bgArea[0],
	       st->UBS_bgArea[1], st->UBS_bgArea[2]);
	p0 = ghal_display_read_back(0, st->UBS_bgArea[2] + 2);
	CHECK(st->UBS_bgArea[1] - st->UBS_bgArea[2] > 8 &&
	      st->UBS_bgArea[0] >= 3 * w);
	for (y = st->UBS_bgArea[2] + 2;
	     w > 0 && h > 0 && y < st->UBS_bgArea[1]; y++)
	    for (x = 0; x < w && x + 2 * w < st->UBS_bgArea[0]; x++) {
		unsigned long p = ghal_display_read_back(x, y);

		if (p != p0)
		    varied = 1;
		if (p != ghal_display_read_back(x + w, y) ||
		    p != ghal_display_read_back(x + 2 * w, y))
		    same = 0;
	    }
	printf("tiles: repeated %d, varied %d\n", same, varied);
	CHECK(w > 0 && h > 0 && same && varied);
	step(433);
	printf("background %u\n", st->UBS_bg);
	CHECK(st->UBS_bg == 31);
	printf(fails ? "%d FAILED\n" : "all passed\n", fails);
	return fails != 0;
    }
    if (kbdVar) {
	/* the floating keyboard: up on a text object, a press types */
	step(444);
	step(445);
	TimerSleep(30);
	Shot(445);
	step(446);
	printf("floating keyboard: %u, typed 0x%02x (keyboard %d,%d-%d,%d)\n",
	       st->UBS_kbd, st->UBS_kbdChar, st->UBS_kbdBounds[0],
	       st->UBS_kbdBounds[1], st->UBS_kbdBounds[2],
	       st->UBS_kbdBounds[3]);
	CHECK(st->UBS_kbd == 63 && st->UBS_kbdChar == ' ');
	printf(fails ? "%d FAILED\n" : "all passed\n", fails);
	return fails != 0;
    }
    if (fmtVar) {
	word *v = st->UBS_fmtVal;
	char (*t)[32] = st->UBS_fmtStr;

#define FMT_SHOW(what) \
	printf("%s: 0x%x; items %u, selection %d, selected %u, user's %u, " \
	       "applied 0x%x, user's token 0x%x, samples 0x%x/0x%x, " \
	       "moniker %u, load 0x%x\n", what, st->UBS_fmt, v[0], \
	       (int) (short) v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], \
	       v[9])
	/* the controller up with Fixed: 31 formats, the samples */
	step(600);
	for (i = 0; i < 50; i++) {
	    TimerSleep(5);
	    step(601);
	    if ((st->UBS_fmt & 2) && v[1] == 1 && (v[6] & 3) == 3)
		break;
	}
	Shot(601);
	FMT_SHOW("fixed");
	CHECK(st->UBS_fmt == 3);
	CHECK(v[0] == 31 && v[1] == 1 && v[3] == 0);
	CHECK((v[6] & 3) == 3);
	/* Currency With Commas chosen and applied */
	step(602);
	for (i = 0; i < 50; i++) {
	    TimerSleep(5);
	    step(603);
	    if ((st->UBS_fmt & 4) && (v[6] & 12) == 12)
		break;
	}
	Shot(603);
	FMT_SHOW("currency");
	printf("applied: \"%s\"\n", t[0]);
	CHECK(v[1] == 5 && v[4] == UB_FORMAT_ID_CURRENCY_WITH_COMMAS);
	CHECK((v[6] & 12) == 12);
	CHECK(strcmp(t[0], "$1,234.57 ") == 0);
	/* a format of the user: its dialog, "Mine" with 3 decimals */
	step(604);
	TimerSleep(20);
	Shot(604);
	step(605);
	for (i = 0; i < 50; i++) {
	    TimerSleep(5);
	    step(606);
	    if ((st->UBS_fmt & 16) && v[1] == 31)
		break;
	}
	Shot(606);
	FMT_SHOW("made");
	printf("mine: \"%s\"\n", t[1]);
	CHECK((st->UBS_fmt & 24) == 24);
	CHECK(v[0] == 32 && v[1] == 31 && v[3] == 1);
	CHECK(v[5] == UB_FORMAT_ARRAY_HEADER_SIZE);
	CHECK(v[7] & 16);			/* the dialog's sample */
	CHECK(v[6] & 16);			/* the main box's */
	CHECK(v[8] >= 1);
	CHECK(strcmp(t[1], "$1,234.567 ") == 0);
	/* edited: 1 decimal */
	step(607);
	TimerSleep(20);
	step(608);
	for (i = 0; i < 50; i++) {
	    TimerSleep(5);
	    step(609);
	    if (!strcmp(t[2], "$1,234.6 ") && (v[6] & 32))
		break;
	}
	FMT_SHOW("edited");
	printf("edited: \"%s\"\n", t[2]);
	CHECK(st->UBS_fmt & 32);
	CHECK(v[0] == 32 && v[3] == 1 && (v[6] & 32));
	CHECK(strcmp(t[2], "$1,234.6 ") == 0);
	/* deleted: the question answered, General chosen */
	step(610);
	for (i = 0; i < 50 && !(st->UBS_fmt & 64); i++)
	    TimerSleep(5);
	TimerSleep(20);
	/* the dates and times, the long date chosen */
	step(611);
	Shot(611);
	FMT_SHOW("date");
	printf("dates: \"%s\" \"%s\" \"%s\"\n", t[3], t[4], t[5]);
	CHECK(st->UBS_fmt & 64);
	CHECK(v[0] == 31 && v[3] == 0);
	CHECK(st->UBS_fmt & 128);
	CHECK(strcmp(t[3], "Tuesday, January 2nd, 1990") == 0);
	CHECK(strcmp(t[4], "1/2/90") == 0);
	CHECK(strcmp(t[5], "18:00") == 0);
	printf(fails ? "%d FAILED\n" : "all passed\n", fails);
	return fails != 0;
    }
    if (pzcVar) {
	word *v = st->UBS_pzcVal, *x = st->UBS_pzcExp, *r = st->UBS_pzcRep;

#define PZC_SHOW(what) \
	printf("%s: type %u, list %d, orientation %u, %ux%u, margin %u; " \
	       "size %ux%u, layout 0x%x, margin %u\n", what, v[0], \
	       (int) (short) v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], \
	       v[9])
	/* made, Letter from the GCN list of the document size */
	step(470);
	for (i = 0; i < 50; i++) {
	    TimerSleep(5);
	    step(471);
	    if ((st->UBS_pzc & 2) && v[6] == 612)
		break;
	}
	Shot(471);
	printf("pzc: 0x%x; Letter is %u, A4 %u, envelope %u (%ux%u)\n",
	       st->UBS_pzc, x[0], x[1], x[2], x[3], x[4]);
	PZC_SHOW("letter");
	CHECK(st->UBS_pzc == 3);
	CHECK(v[0] == 0 && v[1] == x[0] && v[2] == 0 && v[3] == 612 &&
	      v[4] == 792 && v[5] == 36);
	CHECK(v[6] == 612 && v[7] == 792 && v[8] == 0 && v[9] == 36);
	/* A4 of the list */
	step(472);
	PZC_SHOW("A4");
	CHECK(v[1] == x[1] && v[3] == 595 && v[4] == 842 && v[6] == 595 &&
	      v[7] == 842 && v[8] == 0);
	/* landscape: width and height swapped */
	step(473);
	Shot(473);
	PZC_SHOW("landscape");
	CHECK(v[2] == 1 && v[3] == 842 && v[4] == 595 && v[6] == 842 &&
	      v[7] == 595 && v[8] == 8);
	/* a custom width narrower than high: portrait, no size of the
	 * list */
	step(474);
	PZC_SHOW("custom");
	CHECK(v[1] == 0xffff && v[2] == 0 && v[3] == 500 && v[6] == 500 &&
	      v[7] == 595 && v[8] == 0);
	/* an envelope: the default one */
	step(475);
	Shot(475);
	PZC_SHOW("envelope");
	CHECK(v[0] == 2 && v[1] == x[2] && (v[8] & 7) == 2);
	CHECK((v[6] == x[3] && v[7] == x[4]) || (v[6] == x[4] && v[7] == x[3]));
	/* a margin, applied: reported to the output */
	step(476);
	for (i = 0; i < 50 && !st->UBS_pzcApply; i++) {
	    TimerSleep(5);
	    step(471);
	}
	PZC_SHOW("margin");
	printf("applied %u: %ux%u, layout 0x%x, margin %u\n", st->UBS_pzcApply,
	       r[0], r[1], r[2], r[3]);
	CHECK(st->UBS_pzcApply == 1 && r[0] == v[6] && r[1] == v[7] &&
	      r[2] == v[8] && r[3] == 72 && v[5] == 72 && v[9] == 72);
	/* the document's size changes: Legal */
	step(477);
	for (i = 0; i < 50; i++) {
	    TimerSleep(5);
	    step(478);
	    if (v[7] == 1008)
		break;
	}
	PZC_SHOW("legal");
	CHECK(v[0] == 0 && v[3] == 612 && v[4] == 1008 && v[6] == 612 &&
	      v[7] == 1008 && v[8] == 0 && v[5] == 18 && v[9] == 18);
	/* the largest page narrower: the width's maximum */
	step(479);
	printf("maximum width %u, UI changes %u\n", st->UBS_pzcMax,
	       st->UBS_pzcChanges);
	CHECK(st->UBS_pzcMax == 400);
	CHECK(st->UBS_pzcChanges >= 6);
	step(480);
	printf(fails ? "%d FAILED\n" : "all passed\n", fails);
	return fails != 0;
    }
    if (pcVar) {
	word *j = st->UBS_pcJob;

#define PC_SHOW(what) \
	printf("%s: 0x%x, print box %u/%u, verify %u, name %u, start %u, " \
	       "jobs %u, progress 0x%x, job %u pages %u copies options " \
	       "0x%x port %u, file %s, done %u, spool files %d\n", what, \
	       st->UBS_pc, st->UBS_pcDB[0], st->UBS_pcDB[1], \
	       st->UBS_pcVerify, st->UBS_pcDocName, st->UBS_pcStart, \
	       st->UBS_pcJobs, st->UBS_pcProgress, j[0], j[1], j[2], j[3], \
	       st->UBS_pcFile, st->UBS_pcDone, SpoolFiles())
#define PC_POLL(s, cond) \
	for (i = 0; i < 200 && !(cond); i++) { \
	    TimerSleep(5); \
	    step(s); \
	}
	/* the PrintControl in the primary, its print dialog up */
	step(500);
	PC_POLL(501, (st->UBS_pc & 3) == 3 && st->UBS_pcDB[0] >= 1);
	Shot(501);
	PC_SHOW("up");
	CHECK((st->UBS_pc & 3) == 3 && st->UBS_pcDB[0] >= 1);
	/* to a file: verified, named, drawn (the progress dialog), the
	 * job to the spooler, printed */
	step(502);
	PC_POLL(503, (st->UBS_pc & 4) && st->UBS_pcJobs == 1 &&
		Printed("UBPRINT.PS"));
	PC_SHOW("printed");
	CHECK((st->UBS_pc & 4) && st->UBS_pcDB[1] >= 1);
	CHECK(st->UBS_pcVerify == 1 && st->UBS_pcDocName == 1 &&
	      st->UBS_pcStart == 1 && st->UBS_pcJobs == 1);
	CHECK(st->UBS_pcProgress == 7 && (st->UBS_pc & 64));
	/* the job's parameters, from SpoolInfo when the job was created
	 * (before its queue was made: Port32/ABI.md section 13ba) */
	CHECK(j[0] == 1 && j[1] == 1 && j[3] == PPT_FILE &&
	      !(j[2] & SO_SCALE));
	PrintedFile("UBPRINT.PS");
	/* larger than the paper: the SizeVerifyDialog; scaled */
	step(504);
	PC_POLL(501, st->UBS_pc & 2);
	step(502);
	PC_POLL(506, st->UBS_pc & 8);
	Shot(506);
	PC_SHOW("too large");
	CHECK(st->UBS_pc & 8);
	CHECK(st->UBS_pcStart == 2 && st->UBS_pcJobs == 1);
	step(507);
	PC_POLL(503, st->UBS_pcJobs == 2 && Printed("UBSCALE.PS"));
	PC_SHOW("scaled");
	CHECK(st->UBS_pcJobs == 2);
	CHECK(j[0] == 1 && (j[2] & SO_SCALE) && j[3] == PPT_FILE);
	PrintedFile("UBSCALE.PS");
	/* scaled: the same page smaller */
	{
	    size_t n1 = 0, n2 = 0;
	    char *b1 = Get("DOCUMENT/UBPRINT.PS", &n1);
	    char *b2 = Get("DOCUMENT/UBSCALE.PS", &n2);

	    /* (the page's transformation: 1:1, scaled down to the paper) */
	    CHECK(b1 && b2 && Count(b1, n1, "[1 0 0 1 106 146] SPT") == 1 &&
		  Count(b2, n2, "[0.192 0 0 0.192 18 108] SPT") == 1 &&
		  Count(b2, n2, "%%BoundingBox: 0 0 3000 3000") == 1);
	    free(b1);
	    free(b2);
	}
	/* again, not printed: the spool file deleted, no job */
	step(504);
	PC_POLL(501, st->UBS_pc & 2);
	step(502);
	PC_POLL(506, st->UBS_pc & 8);
	step(508);
	PC_POLL(509, st->UBS_pc & 32);
	TimerSleep(10);
	PC_SHOW("not printed");
	CHECK((st->UBS_pc & 48) == 48 && st->UBS_pcStart == 3 &&
	      st->UBS_pcJobs == 2);
	CHECK(SpoolFiles() == 0);
	{
	    size_t n;
	    char *b = Get("DOCUMENT/UBCANCEL.PS", &n);

	    CHECK(b == NULL);
	    free(b);
	}
	/* the application gives up while drawing */
	step(510);
	PC_POLL(501, st->UBS_pc & 2);
	step(502);
	PC_POLL(511, st->UBS_pc & 32);
	TimerSleep(10);
	PC_SHOW("given up");
	CHECK((st->UBS_pc & 32) && st->UBS_pcStart == 4 &&
	      st->UBS_pcJobs == 2 && SpoolFiles() == 0);
	/* the PrintControl not usable: the dialog gone */
	step(512);
	PC_SHOW("not usable");
	CHECK(st->UBS_pc & 128);
	printf(fails ? "%d FAILED\n" : "all passed\n", fails);
	return fails != 0;
    }
    if (helpVar) {
#define HELP_SHOW(what) \
	printf("%s: 0x%x, pages %u, up %u, list %u, features 0x%x 0x%x, " \
	       "context \"%s\", title \"%s\", text \"%s\"\n", what, \
	       st->UBS_help, st->UBS_helpVal[0], st->UBS_helpVal[1], \
	       st->UBS_helpVal[2], st->UBS_helpVal[3], st->UBS_helpVal[4], \
	       st->UBS_helpCtx, st->UBS_helpTitle, st->UBS_helpText)
#define HELP_POLL(n, bit) \
	for (i = 0; i < 100 && !(st->UBS_help & (bit)); i++) { \
	    TimerSleep(5); \
	    step(n); \
	}
	/* the file, the controllers, normal help for the TOC */
	step(550);
	HELP_SHOW("made");
	CHECK(st->UBS_help & 1);
	CHECK(st->UBS_help & 16);
	HELP_POLL(551, 2);
	TimerSleep(30);
	Shot(551);
	HELP_SHOW("up");
	CHECK(st->UBS_help & 2);
	/* the link (Tab, Enter) to the chapter */
	step(552);
	HELP_POLL(553, 4);
	HELP_SHOW("link");
	CHECK(st->UBS_help & 4);
	/* gone back */
	step(554);
	HELP_POLL(555, 8);
	HELP_SHOW("back");
	CHECK(st->UBS_help & 8);
	/* closed */
	step(556);
	HELP_POLL(557, 32);
	HELP_SHOW("closed");
	CHECK(st->UBS_help & 32);
	/* first aid: the TOC, the chapter, the article */
	step(558);
	HELP_POLL(559, 64);
	TimerSleep(30);
	Shot(559);
	HELP_SHOW("first aid");
	CHECK(st->UBS_help & 64);
	step(560);
	HELP_POLL(561, 128);
	HELP_SHOW("chapter");
	CHECK(st->UBS_help & 128);
	step(562);
	HELP_POLL(563, 256);
	HELP_SHOW("article");
	CHECK(st->UBS_help & 256);
	/* the TOC chosen in the list */
	step(564);
	HELP_POLL(565, 512);
	HELP_SHOW("TOC chosen");
	CHECK(st->UBS_help & 512);
	/* to the chapter and jumped back */
	step(566);
	HELP_POLL(567, 1024);
	HELP_SHOW("jumped back");
	CHECK(st->UBS_help & 1024);
	step(568);
	HELP_POLL(569, 2048);
	HELP_SHOW("closed");
	CHECK(st->UBS_help & 2048);
#define HELP2_SHOW(what) \
	printf("%s: 0x%x, bytes %u compressed %u, up %u, context \"%s\", " \
	       "title \"%s\", text \"%s\"\n", what, st->UBS_help2, \
	       st->UBS_help2Val[0], st->UBS_help2Val[1], st->UBS_helpVal[1], \
	       st->UBS_helpCtx, st->UBS_helpTitle, st->UBS_helpText)
#define HELP2_POLL(n, bit) \
	for (i = 0; i < 100 && !(st->UBS_help2 & (bit)); i++) { \
	    TimerSleep(5); \
	    step(n); \
	}
	/* a compressed help file: its TOC, a link, closed */
	step(570);
	HELP2_SHOW("compressed");
	CHECK(st->UBS_help2 & 1);
	HELP2_POLL(571, 2);
	HELP2_SHOW("compressed up");
	CHECK(st->UBS_help2 & 2);
	step(572);
	HELP2_POLL(573, 4);
	HELP2_SHOW("compressed link");
	CHECK(st->UBS_help2 & 4);
	step(574);
	HELP2_POLL(575, 8);
	HELP2_SHOW("compressed closed");
	CHECK(st->UBS_help2 & 8);
	/* the system's help objects */
	step(576);
	HELP2_SHOW("system help objects");
	CHECK(st->UBS_help2 & 16);
	/* MSG_META_BRING_UP_HELP of a dialog: system help */
	step(577);
	HELP2_POLL(578, 32);
	TimerSleep(30);
	Shot(578);
	HELP2_SHOW("system help");
	CHECK(st->UBS_help2 & 32);
	/* the full screen lost: system help dismissed */
	step(579);
	HELP2_POLL(580, 64);
	HELP2_SHOW("full screen lost");
	CHECK(st->UBS_help2 & 64);
	/* system modal help */
	step(581);
	HELP2_POLL(582, 128);
	TimerSleep(30);
	Shot(582);
	HELP2_SHOW("system modal help");
	CHECK(st->UBS_help2 & 128);
	step(583);
	HELP2_POLL(584, 256);
	HELP2_SHOW("system modal closed");
	CHECK(st->UBS_help2 & 256);
	printf(fails ? "%d FAILED\n" : "all passed\n", fails);
	return fails != 0;
    }
    if (cpVar) {
	word *v = st->UBS_cpVal, *j = st->UBS_cpJob;

#define CP_SHOW(what) \
	printf("%s: 0x%x, up %u, printers %u (%u), entries %u: %u %u %u " \
	       "%u, selected %u, triggers 0x%x, queue %u: %u %u %u, " \
	       "gstrings %u %u\n", what, st->UBS_cp, v[0], v[1], v[2], \
	       v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], v[11], \
	       v[12], v[13], v[14], v[15])
#define CP_POLL(cond) \
	for (i = 0; i < 100 && !(cond); i++) { \
	    TimerSleep(5); \
	    step(521); \
	}
	/* up: "Print to File" chosen (the Epson has no jobs), its three
	 * jobs, the first selected: it is printing, it can only be
	 * canceled */
	step(520);
	CHECK(st->UBS_cp & 1);
	CP_POLL(v[0] && v[3] == 3 && v[8] == j[0] && v[9] == 4);
	Shot(521);
	CP_SHOW("up");
	CHECK(st->UBS_cp & 2);
	CHECK(v[0] == 1 && v[1] == 2 && v[2] == 1);
	CHECK(v[3] == 3 && v[4] == j[0] && v[5] == j[1] && v[6] == j[2]);
	CHECK(v[8] == j[0] && v[9] == 4);
	CHECK(v[10] == 3 && v[11] == j[0] && v[12] == j[1] && v[13] == j[2]);
	CHECK(v[14] == 1 && v[15] == 1);
	/* the next one: it can go last */
	step(522);
	CP_POLL(v[8] == j[1] && v[9] == 6);
	CP_SHOW("next");
	CHECK(v[8] == j[1] && v[9] == 6);
	/* the last one: it can go next */
	step(523);
	CP_POLL(v[8] == j[2] && v[9] == 5);
	CP_SHOW("last");
	CHECK(v[8] == j[2] && v[9] == 5);
	/* made the next: the list rebuilt in the new order */
	step(524);
	CP_POLL(v[5] == j[2] && v[12] == j[2]);
	CP_SHOW("made next");
	CHECK(v[3] == 3 && v[4] == j[0] && v[5] == j[2] && v[6] == j[1]);
	CHECK(v[10] == 3 && v[11] == j[0] && v[12] == j[2] && v[13] == j[1]);
	/* made the last again */
	step(525);
	CP_POLL(v[6] == j[2] && v[13] == j[2]);
	CP_SHOW("made last");
	CHECK(v[3] == 3 && v[4] == j[0] && v[5] == j[1] && v[6] == j[2]);
	CHECK(v[10] == 3 && v[11] == j[0] && v[12] == j[1] && v[13] == j[2]);
	/* the second canceled */
	step(526);
	CP_POLL(v[3] == 2 && v[10] == 2);
	CP_SHOW("canceled");
	CHECK(v[3] == 2 && v[4] == j[0] && v[5] == j[2]);
	CHECK(v[10] == 2 && v[11] == j[0] && v[12] == j[2]);
	/* the Epson: no documents (the entry "None"), nothing to do */
	step(527);
	CP_POLL(v[2] == 0 && v[3] == 1 && v[4] == 0xffff && v[9] == 0);
	Shot(527);
	CP_SHOW("Epson");
	CHECK(v[2] == 0 && v[3] == 1 && v[4] == 0xffff && v[9] == 0);
	CHECK(v[10] == 2);
	/* closed */
	step(528);
	for (i = 0; i < 100 && (st->UBS_cp & 12) != 12; i++) {
	    TimerSleep(5);
	    step(529);
	}
	CP_SHOW("closed");
	CHECK((st->UBS_cp & 12) == 12);
	/* the spooler's express menu object manager (spoolEMOM) */
#define EMOM_SHOW(what) \
	printf("%s: 0x%x, objects/menus %u/%u %u/%u %u/%u\n", what, \
	       st->UBS_emom, st->UBS_emomVal[0], st->UBS_emomVal[1], \
	       st->UBS_emomVal[2], st->UBS_emomVal[3], st->UBS_emomVal[4], \
	       st->UBS_emomVal[5])
#define EMOM_POLL(n, cond) \
	for (i = 0; i < 100 && !(cond); i++) { \
	    TimerSleep(5); \
	    step(n); \
	}
	/* its "Printer Status" trigger in the field's express menu, an
	 * EMTrigger set up by the spooler */
	EMOM_POLL(530, (st->UBS_emom & 7) == 7);
	EMOM_SHOW("trigger");
	CHECK((st->UBS_emom & 7) == 7);
	/* pressed: the panel up; closed again */
	step(531);
	EMOM_POLL(532, st->UBS_emom & 8);
	Shot(532);
	EMOM_POLL(533, st->UBS_emom & 16);
	EMOM_SHOW("panel");
	printf("panel at %d,%d-%d,%d in %dx%d\n", st->UBS_emomPanel[0],
	       st->UBS_emomPanel[1], st->UBS_emomPanel[2],
	       st->UBS_emomPanel[3], st->UBS_emomPanel[4],
	       st->UBS_emomPanel[5]);
	/* centred (the field is the screen's size: 1024x768 under
	 * geos-xserver.sh, of which the screenshots show 640x480) */
	CHECK(abs(st->UBS_emomPanel[0] + st->UBS_emomPanel[2] -
		  st->UBS_emomPanel[4]) <= 2 &&
	      abs(st->UBS_emomPanel[1] + st->UBS_emomPanel[3] -
		  st->UBS_emomPanel[5]) <= 2);
	CHECK((st->UBS_emom & 24) == 24);
	/* a second express menu: a trigger there too */
	step(534);
	EMOM_POLL(535, st->UBS_emom & 32);
	EMOM_SHOW("second menu");
	CHECK(st->UBS_emom & 32);
	CHECK(st->UBS_emomVal[0] == 2 && st->UBS_emomVal[1] == 2);
	/* that menu goes: the trigger out of it, one menu left */
	step(536);
	EMOM_POLL(537, st->UBS_emom & 64);
	EMOM_SHOW("menu gone");
	CHECK(st->UBS_emom & 64);
	CHECK(st->UBS_emomVal[2] == 1 && st->UBS_emomVal[3] == 1);
	step(538);
	/* the manager detached: its trigger destroyed (it acks), its
	 * records freed */
	step(539);
	EMOM_POLL(540, st->UBS_emom & 128);
	EMOM_SHOW("detached");
	CHECK(st->UBS_emom & 128);
	CHECK(st->UBS_emomVal[4] == 0 && st->UBS_emomVal[5] == 0);
	printf(fails ? "%d FAILED\n" : "all passed\n", fails);
	return fails != 0;
    }
    if (ssVar) {
	word *v = st->UBS_ssVal, *m = st->UBS_ssMargins;

#define SS_SHOW(what) \
	printf("%s: printer %u, list %d, mode %u, quality %d (enabled %u), " \
	       "pages %u-%u, copies %u, to file %u, collate %u, options " \
	       "0x%x, triggers %u/%u, file entry %d, paper %u\n", what, v[0], \
	       (int) (short) v[1], v[2], (int) (short) v[3], v[4], v[5], \
	       v[6], v[7], v[8], v[9], v[10], v[11], v[12], \
	       (int) (short) v[13], v[14])
	/* up, the default printer chosen (PostScript: high quality only) */
	step(490);
	for (i = 0; i < 50; i++) {
	    TimerSleep(5);
	    step(491);
	    if ((st->UBS_ss & 2) && v[0] == 0)
		break;
	}
	Shot(491);
	SS_SHOW("up");
	CHECK((st->UBS_ss & 3) == 3);
	CHECK(v[0] == 0 && v[1] == 0 && v[2] == PM_GRAPHICS_HI_RES &&
	      v[3] == PQT_HIGH && v[4] == 1);
	/* (its port is a file: printing to a file, the trigger for it) */
	CHECK(v[5] == 1 && v[6] == 5 && v[7] == 1 && v[9] == 0);
	CHECK(v[8] == 1 && v[11] == 0 && v[12] == 1 && v[13] == 1);
	/* the Epson: all three qualities, to the printer */
	step(492);
	SS_SHOW("epson");
	CHECK(v[0] == 1 && v[1] == 1 && v[4] == 7 && v[2] == PM_GRAPHICS_HI_RES);
	CHECK(v[8] == 0 && v[11] == 1 && v[12] == 0);
	/* pages 2 to 4, three copies collated */
	step(493);
	SS_SHOW("pages");
	CHECK(v[5] == 2 && v[6] == 4 && v[7] == 3 && v[9] == 1 &&
	      (v[10] & SO_COLLATE));
	/* low quality, then text (draft) */
	step(494);
	SS_SHOW("text");
	printf("low quality: mode %u\n", v[15]);
	CHECK(v[15] == PM_GRAPHICS_LOW_RES && v[2] == PM_TEXT_DRAFT);
	/* the options dialog: the paper no wider than the Epson's */
	step(495);
	for (i = 0; i < 50 && !(st->UBS_ss & 4); i++) {
	    TimerSleep(5);
	    step(491);
	}
	for (i = 0; i < 50 && !st->UBS_ssMax; i++) {
	    TimerSleep(5);
	    step(491);
	}
	Shot(495);
	printf("options dialog: 0x%x, largest width %u\n", st->UBS_ss,
	       st->UBS_ssMax);
	CHECK((st->UBS_ss & 4) && st->UBS_ssMax != 0);
	/* PostScript again, to a file, applied */
	step(496);
	SS_SHOW("to file");
	CHECK(v[0] == 0 && v[8] == 1 && v[11] == 0 && v[12] == 1 &&
	      v[13] == 1 && v[14] == 1);
	/* its margins */
	step(497);
	printf("margins %u: %u %u %u %u\n", m[4], m[0], m[1], m[2], m[3]);
	CHECK(m[4] == 0);
	/* down */
	step(498);
	for (i = 0; i < 50 && !(st->UBS_ss & 8); i++) {
	    TimerSleep(5);
	    step(499);
	}
	printf("down: 0x%x\n", st->UBS_ss);
	CHECK(st->UBS_ss & 8);
	printf(fails ? "%d FAILED\n" : "all passed\n", fails);
	return fails != 0;
    }
    if (inkVar) {
	/* two strokes into the ink object (sent as ink after the pen was
	 * up for inkTimeout), the second one away and back, the eraser
	 * across the second one (cut in two) and back */
	static const sword zig[][2] = {
	    { 8, 4 }, { 8, 4 }, { 8, 4 }, { 8, -4 }, { 8, -4 }, { 8, -4 }
	};
	static const sword line[][2] = {
	    { 0, 6 }, { 0, 6 }, { 0, 6 }, { 0, 6 }, { 0, 6 }, { 0, 6 },
	    { 0, 6 }, { 0, 6 }
	};
	static const sword across[][2] = {
	    { 10, 0 }, { 10, 0 }, { 10, 0 }, { 10, 0 }
	};
	/* (the selector from 10,5 to 75,45; the paste dragged by 20,10) */
	static const sword sel[][2] = {
	    { 13, 8 }, { 13, 8 }, { 13, 8 }, { 13, 8 }, { 13, 8 }
	};
	static const sword drag[][2] = {
	    { 4, 2 }, { 4, 2 }, { 4, 2 }, { 4, 2 }, { 4, 2 }
	};
	sword *w = st->UBS_inkWin;
	sword *b = st->UBS_inkBox;
	word pts;

	step(456);
	TimerSleep(30);
	printf("ink object: %u, view window %d,%d-%d,%d\n", st->UBS_ink, w[0],
	       w[1], w[2], w[3]);
	CHECK(st->UBS_ink == 1);
	Stroke((word) (w[0] + 20), (word) (w[1] + 20), zig,
	       (int) (sizeof(zig) / sizeof(zig[0])));
	TimerSleep(60);
	Stroke((word) (w[0] + 120), (word) (w[1] + 10), line,
	       (int) (sizeof(line) / sizeof(line[0])));
	for (i = 0; i < 50; i++) {
	    TimerSleep(10);
	    step(457);
	    if (st->UBS_inkNStrokes == 2)
		break;
	}
	Shot(457);
	printf("ink: %u points, %u strokes, %d,%d-%d,%d\n", st->UBS_inkPts,
	       st->UBS_inkNStrokes, b[0], b[1], b[2], b[3]);
	/* (the input manager leaves out the points on a straight line) */
	CHECK(st->UBS_inkNStrokes == 2 && st->UBS_inkPts >= 4);
	pts = st->UBS_inkPts;
	CHECK(b[0] == 20 && b[1] == 10 && b[2] == 120 && b[3] == 58);
	step(458);
	printf("ink after delete and undo: %u points, %u strokes\n",
	       st->UBS_inkPts, st->UBS_inkNStrokes);
	TimerSleep(10);
	Stroke((word) (w[0] + 100), (word) (w[1] + 34), across,
	       (int) (sizeof(across) / sizeof(across[0])));
	for (i = 0; i < 50; i++) {
	    TimerSleep(10);
	    step(459);
	    if (st->UBS_inkNStrokes == 3)
		break;
	}
	Shot(459);
	printf("ink erased: %u points, %u strokes\n", st->UBS_inkPts,
	       st->UBS_inkNStrokes);
	CHECK(st->UBS_inkNStrokes == 3);
	step(460);
	printf("ink after undo: %u points, %u strokes\n", st->UBS_inkPts,
	       st->UBS_inkNStrokes);
	CHECK(st->UBS_inkPts == pts && st->UBS_inkNStrokes == 2);
	/* the ink controller: the target's tool (the eraser) shown in
	 * its list, the selector applied there to the controlled ink */
	step(462);
	for (i = 0; i < 50 && !(st->UBS_inkCtl & 2); i++) {
	    TimerSleep(5);
	    step(463);
	}
	for (i = 0; i < 50 && (st->UBS_inkCtl & 12) != 12; i++) {
	    TimerSleep(5);
	    step(464);
	}
	printf("ink controller: 0x%x\n", st->UBS_inkCtl);
	CHECK((st->UBS_inkCtl & 15) == 15);
	/* the selector around the first stroke: a selection, marching */
	Stroke((word) (w[0] + 10), (word) (w[1] + 5), sel,
	       (int) (sizeof(sel) / sizeof(sel[0])));
	TimerSleep(20);
	step(465);
	Shot(465);
	printf("selection %d,%d-%d,%d: 0x%x\n", st->UBS_inkSel[0],
	       st->UBS_inkSel[1], st->UBS_inkSel[2], st->UBS_inkSel[3],
	       st->UBS_inkCtl);
	CHECK((st->UBS_inkCtl & 48) == 48);
	CHECK(st->UBS_inkSel[0] == 10 && st->UBS_inkSel[1] == 5 &&
	      st->UBS_inkSel[2] == 75 && st->UBS_inkSel[3] == 45);
	/* copied, pasted into the other object as a bitmap to drag */
	step(466);
	TimerSleep(10);
	Shot(466);
	printf("pasted: 0x%x, bitmap at %d,%d\n", st->UBS_inkCtl,
	       st->UBS_mpPos[0], st->UBS_mpPos[1]);
	CHECK((st->UBS_inkCtl & 192) == 192);
	/* the bitmap dragged by 20, 10 and let go: the strokes there */
	Stroke((word) (st->UBS_mpWin[0] + st->UBS_mpPos[0] + 3),
	       (word) (st->UBS_mpWin[1] + st->UBS_mpPos[1] + 3), drag,
	       (int) (sizeof(drag) / sizeof(drag[0])));
	for (i = 0; i < 50 && !(st->UBS_inkCtl & 256); i++) {
	    TimerSleep(5);
	    step(467);
	}
	Shot(467);
	printf("dragged: 0x%x, %u points, %u strokes, %d,%d-%d,%d\n",
	       st->UBS_inkCtl, st->UBS_inkPts, st->UBS_inkNStrokes, b[0], b[1],
	       b[2], b[3]);
	CHECK(st->UBS_inkCtl & 256);
	CHECK(st->UBS_inkNStrokes == 1 && st->UBS_inkPts >= 2);
	CHECK(b[0] == st->UBS_mpPos[0] + 20 && b[1] == st->UBS_mpPos[1] + 10);
	step(461);
	printf("ink: %u\n", st->UBS_ink);
	CHECK(st->UBS_ink == 127);
	printf(fails ? "%d FAILED\n" : "all passed\n", fails);
	return fails != 0;
    }
    if (pen) {
	/* two strokes, each sent as ink after the pen was up long
	 * enough (inkTimeout 40 ticks); the first one on the screen
	 * while it is drawn */
	static const sword zig[][2] = {
	    { 8, 4 }, { 8, 4 }, { 8, 4 }, { 8, -4 }, { 8, -4 }, { 8, -4 },
	    { 8, 4 }, { 8, 4 }
	};
	static const sword line[][2] = {
	    { 0, 6 }, { 0, 6 }, { 0, 6 }, { 0, 6 }, { 0, 6 }
	};
	sword *w = st->UBS_penWin;

	step(450);
	TimerSleep(30);
	printf("pen mode %u, ink window %d,%d-%d,%d\n", st->UBS_pen, w[0],
	       w[1], w[2], w[3]);
	CHECK(st->UBS_pen == 3);
	Stroke((word) (w[0] + 20), (word) (w[1] + 20), zig,
	       (int) (sizeof(zig) / sizeof(zig[0])));
	TimerSleep(10);
	Shot(450);
	for (i = 0; i < 50 && !st->UBS_inks; i++)
	    TimerSleep(10);
	step(451);
	printf("ink %u: %u points, %u strokes, %d,%d-%d,%d\n", st->UBS_inks,
	       st->UBS_inkPoints, st->UBS_inkStrokes, st->UBS_inkBounds[0],
	       st->UBS_inkBounds[1], st->UBS_inkBounds[2],
	       st->UBS_inkBounds[3]);
	Stroke((word) (w[0] + 120), (word) (w[1] + 10), line,
	       (int) (sizeof(line) / sizeof(line[0])));
	for (i = 0; i < 50 && st->UBS_inks < 2; i++)
	    TimerSleep(10);
	TimerSleep(10);
	Shot(451);
	step(452);
	printf("pen: %u (ink %u: %u points)\n", st->UBS_pen, st->UBS_inks,
	       st->UBS_inkPoints);
	CHECK(st->UBS_pen == 127);
	if (hwr) {
	    /* a stroke on the text is written as "a" (thwr: a character
	     * a stroke), one more as another "a"; a stroke from right to
	     * left is the backspace gesture */
	    static const sword right[][2] = {
		{ 8, 3 }, { 8, -3 }, { 8, 3 }, { 8, -3 }, { 8, 3 }
	    };
	    static const sword left[][2] = {
		{ -10, 0 }, { -10, 0 }, { -10, 0 }, { -10, 0 }, { -10, 0 }
	    };
	    static const char *const want[] = { "a", "aa", "a" };
	    sword *h = st->UBS_hwrWin;
	    word y;
	    int k;

	    step(453);
	    TimerSleep(30);
	    printf("hwr text at %d,%d-%d,%d\n", h[0], h[1], h[2], h[3]);
	    CHECK(st->UBS_hwr == 1);
	    y = (word) ((h[1] + h[3]) / 2);
	    for (k = 0; k < 3; k++) {
		if (k < 2)
		    Stroke((word) (h[0] + 20 + 50 * k), y, right,
			   (int) (sizeof(right) / sizeof(right[0])));
		else
		    Stroke((word) (h[0] + 150), y, left,
			   (int) (sizeof(left) / sizeof(left[0])));
		for (i = 0; i < 50; i++) {
		    TimerSleep(10);
		    step(454);
		    if (!strcmp(st->UBS_hwrText, want[k]))
			break;
		}
		printf("hwr %d: \"%s\"\n", k, st->UBS_hwrText);
		CHECK(!strcmp(st->UBS_hwrText, want[k]));
	    }
	    Shot(454);
	    step(455);
	    CHECK(st->UBS_hwr == 3);
	}
	printf(fails ? "%d FAILED\n" : "all passed\n", fails);
	return fails != 0;
    }
    if (taskBar) {
	for (i = 427; i <= 431; i++) {
	    step(i);
	    TimerSleep(30);
	    Shot(i);
	}
	printf("task bar: %u (at %d,%d..%d,%d)\n", st->UBS_taskbar,
	       st->UBS_tbBounds[0], st->UBS_tbBounds[1], st->UBS_tbBounds[2],
	       st->UBS_tbBounds[3]);
	CHECK(st->UBS_taskbar == 511);
	printf(fails ? "%d FAILED\n" : "all passed\n", fails);
	return fails != 0;
    }
    if (menuHdr) {
	step(319);
	TimerSleep(10);
	Shot(319);
	step(320);
	printf("menus in the header: %u (bar at %d,%d, header %d,%d, "
	       "restored at %d)\n", st->UBS_stub[20], (sword) st->UBS_stub[21],
	       (sword) st->UBS_stub[22], (sword) st->UBS_stub[23],
	       (sword) st->UBS_stub[17], (sword) st->UBS_stub[19]);
	CHECK(st->UBS_stub[20] == 15);
	printf(fails ? "%d FAILED\n" : "all passed\n", fails);
	return fails != 0;
    }
    step(1);
    Shot(1);
    CHECK(st->UBS_primaryWin != 0);
    printf("group %dx%d, doc1 at %d,%d %dx%d; notices %u, lists %u\n",
	   st->UBS_gw, st->UBS_gh, st->UBS_dl, st->UBS_dt, st->UBS_dw,
	   st->UBS_dh, st->UBS_displayNotices, st->UBS_listNotices);
    /* overlapping, selected, tiled, full sized, Ctrl+F6, not usable;
     * the separators in a menu, the File menu's Exit; the primary's
     * system menu, maximized and restored by its icons; the File menu
     * pinned, opened by its button, closed by its system menu; a menu
     * taller than the screen scrolled by its scrollers and to its focus;
     * the generic item and boolean groups; Motif's radio group and
     * check boxes; a popup list; a scrollbar; a view; a scrolling list; a dynamic list; a glyph and
     * a separator; ... ; the sliders */
    for (i = 2; i <= 100; i++) {
	/* (IACP: the messages of step 92 and the shutdown of step 93
	 * arrive on other threads) */
	if (i == 93)
	    WAIT_FOR(st->UBS_iacp[5] == 3 && st->UBS_iacp[8] == 9 &&
		     st->UBS_iacp[9] == 1);
	if (i == 94)
	    WAIT_FOR(st->UBS_iacp[10] == 3 && st->UBS_iacp[11] == 3);
	/* (50: the relayout after the append is an event of the UI thread,
	 * on which the step runs: asked again until it is settled) */
	if (i == 50) {
	    int k;

	    for (k = 0; k < 400 && !st->UBS_gtext[18]; k++) {
		TimerSleep(5);
		step(i);
	    }
	} else
	    step(i);
	Shot(i);
    }
    /* (101 to 113 are the reference mode's) */
    for (i = 200; i <= 209; i++) {
	if (i == 209)
	    /* (the close of step 208 goes on on the application's
	     * thread; step 210 counts the documents) */
	    WAIT_FOR((step(210), st->UBS_low[6] == 0));
	step(i);
	Shot(i);
    }
    /* the standard sounds, through sound.geo the UI loaded */
    {
	GeodeHandle drv = Find("tsnddrv ");
	DriverRegs r;
	int from = 0;

	CHECK(Find("sound   ") != 0 && drv != 0);
	memset(&r, 0, sizeof(r));
	if (drv && !DriverCall(GeodeInfoDriver(drv), TSND_GET_LOG, &r))
	    from = ((TsndLog *) r.DR_farPtr)->TL_count;
	step(300);
	Sounds(drv, from);
	NoInputBeep(drv, step);
	/* a visual object's classed event TO_SYS_FOCUS reaches the
	 * application at the system's focus */
	step(302);
	WAIT_FOR(st->UBS_stub[0]);
	printf("classed event to the system: %u\n", st->UBS_stub[0]);
	CHECK(st->UBS_stub[0] == 1);
	/* the application lowered to the bottom loses the focus; a click
	 * into its primary brings it back to the top with the focus */
	step(303);
	CHECK(st->UBS_stub[1]);
	Click(st->UBS_stub[2], st->UBS_stub[3]);
	WAIT_FOR((step(304), st->UBS_stub[4]));
	printf("click: the field's focus %#x lowered, %#x after the click "
	       "at %u,%u\n", st->UBS_stub[5], st->UBS_stub[6],
	       st->UBS_stub[2], st->UBS_stub[3]);
	CHECK(st->UBS_stub[4]);
	/* the next window: the tool box, the primary, the tool box */
	step(305);
	printf("next window: %u %u %u\n", st->UBS_stub[8], st->UBS_stub[9],
	       st->UBS_stub[10]);
	CHECK(st->UBS_stub[8] == 2 && st->UBS_stub[9] == 1 &&
	      st->UBS_stub[10] == 2);
	/* the system menu's accelerators, a menu in stay up mode released */
	step(306);
	step(307);
	TimerSleep(5);
	step(308);
	TimerSleep(5);
	step(309);
	printf("system menu keys: menu up %u maximized %u, Alt+F5 restored "
	       "and menu gone %u, Alt+F10 maximized %u\n", st->UBS_stub[11],
	       st->UBS_stub[12], st->UBS_stub[13], st->UBS_stub[14]);
	CHECK(st->UBS_stub[11] && st->UBS_stub[12] && st->UBS_stub[13] == 3 &&
	      st->UBS_stub[14]);
	/* a dialog's command activates its trigger */
	step(310);
	printf("activate command: trigger actions %u, response %u\n",
	       st->UBS_stub[15], st->UBS_stub[7]);
	CHECK(st->UBS_stub[15] == 1 && st->UBS_stub[7] == 6 /* IC_YES */);
	/* a slider with its GenValue's delayed drag notification */
	step(311);
	printf("delayed slider: %u\n", st->UBS_stub[6]);
	CHECK(st->UBS_stub[6] == 3);
	/* chosen as a task: the minimized primary comes back */
	step(312);
	TimerSleep(5);
	step(313);
	printf("task selected: %u\n", st->UBS_stub[5]);
	CHECK(st->UBS_stub[5] == 3);
	/* the display of a document */
	step(314);
	TimerSleep(5);
	step(315);
	printf("display with a document: %u\n", st->UBS_stub[16]);
	CHECK(st->UBS_stub[16] == 15);
	/* the default action activates a button with the focus */
	step(316);
	TimerSleep(5);
	step(317);
	printf("default action to the focus: %u\n", st->UBS_stub[18]);
	CHECK(st->UBS_stub[18] == 15);
	/* the application's new moniker reaches its primaries' icons */
	step(321);
	printf("icon caption: %u\n", st->UBS_stub[9]);
	CHECK(st->UBS_stub[9] == 3);
	/* a click into a modal dialog reaches its button */
	step(322);
	TimerSleep(60);
	step(323);
	Click(st->UBS_stub[10], st->UBS_stub[11]);
	TimerSleep(20);
	step(324);
	printf("modal click at %u,%u: %u\n", st->UBS_stub[10],
	       st->UBS_stub[11], st->UBS_stub[13]);
	CHECK(st->UBS_stub[13] == 3);
	/* a sub menu changing usable updates its menu's separators */
	step(325);
	printf("sub menu separators: %u\n", st->UBS_stub[14]);
	CHECK(st->UBS_stub[14] == 7);
	/* a trigger with a default moniker: the level icon */
	step(326);
	printf("default moniker: %u\n", st->UBS_stub[17]);
	CHECK(st->UBS_stub[17] == 7);
	/* a primary's help trigger and File menu made by the build */
	step(327);
	TimerSleep(30);
	step(328);
	printf("primary help and file menu: %u\n", st->UBS_stub[18]);
	CHECK(st->UBS_stub[18] == 31);
	/* the style sheet controller of the text library: notified by
	 * its target, it defines a style and applies it */
	step(329);
	TimerSleep(30);
	step(330);
	TimerSleep(30);
	step(331);
	TimerSleep(30);
	step(332);
	printf("style sheet controller: %u\n", st->UBS_ssc);
	CHECK(st->UBS_ssc == 511);
	/* the text style, justification and margin controllers: they
	 * show the selection, change it and show the change */
	step(333);
	TimerSleep(30);
	step(334);
	TimerSleep(30);
	step(335);
	TimerSleep(30);
	step(336);
	printf("text controllers: %u\n", st->UBS_txc);
	CHECK(st->UBS_txc == 4095);
	/* the point size controller: numbered entries, a size from the
	 * list, larger */
	step(337);
	TimerSleep(30);
	step(338);
	TimerSleep(30);
	step(339);
	TimerSleep(30);
	step(340);
	printf("point size controller: %u\n", st->UBS_psc);
	CHECK(st->UBS_psc == 63);
	/* the font controller: the font lists, a font from the short
	 * list shown in the lists and the sample */
	step(341);
	TimerSleep(30);
	step(342);
	TimerSleep(30);
	step(343);
	step(344);
	printf("font controller: %u\n", st->UBS_fc);
	CHECK(st->UBS_fc == 63);
	/* the border controller: a simple border, a shadow */
	step(345);
	TimerSleep(30);
	step(346);
	TimerSleep(30);
	step(347);
	TimerSleep(30);
	step(348);
	printf("border controller: %u\n", st->UBS_bc);
	CHECK(st->UBS_bc == 255);
	/* the text count controller: counted when it comes up and again */
	step(349);
	TimerSleep(30);
	step(350);
	TimerSleep(30);
	step(351);
	step(352);
	printf("text count controller: %u\n", st->UBS_tcc);
	CHECK(st->UBS_tcc == 63);
	/* the tab controller: a tab applied, all tabs cleared */
	step(353);
	TimerSleep(30);
	step(354);
	TimerSleep(30);
	step(355);
	TimerSleep(30);
	step(356);
	printf("tab controller: %u\n", st->UBS_tc);
	CHECK(st->UBS_tc == 255);
	/* the ruler controllers with a ruler: its state shown, changed */
	step(357);
	TimerSleep(30);
	step(358);
	TimerSleep(30);
	step(359);
	step(360);
	/* the text ruler controller with a text ruler */
	step(361);
	TimerSleep(30);
	step(362);
	TimerSleep(30);
	step(363);
	TimerSleep(30);
	step(364);
	printf("ruler controllers: %u\n", st->UBS_ruler);
	CHECK(st->UBS_ruler == 16383);
	/* a quick transfer wandering into the view */
	step(365);
	TimerSleep(30);
	step(366);
	printf("wandering grab: %u\n", st->UBS_wander);
	CHECK(st->UBS_wander == 15);
	/* the text's mouse: selection types, a quick move */
	step(367);
	step(368);
	TimerSleep(30);
	step(369);
	printf("text mouse: %u\n", st->UBS_tmouse);
	CHECK(st->UBS_tmouse == 255);
	/* the color selector: a color updated, a list color and a red
	 * applied */
	step(370);
	TimerSleep(30);
	step(371);
	TimerSleep(30);
	step(372);
	TimerSleep(30);
	step(373);
	/* the text's color controller with a text that has the target */
	step(374);
	TimerSleep(30);
	step(375);
	TimerSleep(30);
	step(376);
	printf("color selector: %u (colors at the output %u)\n",
	       st->UBS_color, st->UBS_colorOuts);
	CHECK(st->UBS_color == 127);
	/* the text help controller: a context added and set */
	step(377);
	TimerSleep(30);
	step(378);
	TimerSleep(30);
	step(379);
	TimerSleep(30);
	step(380);
	printf("text help controller: %u\n", st->UBS_thc);
	CHECK(st->UBS_thc == 255);
	/* the search and replace controller: find, replace all, a
	 * wildcard */
	step(381);
	TimerSleep(30);
	step(382);
	TimerSleep(30);
	step(383);
	TimerSleep(30);
	step(384);
	TimerSleep(30);
	step(385);
	printf("search and replace controller: %u\n", st->UBS_src);
	CHECK(st->UBS_src == 127);
	/* the system menu's Move and Size by the keyboard; a move ended by
	 * a click (the input monitor) */
	step(393);
	step(394);
	step(395);
	Click(st->UBS_kmr[8] + 30, st->UBS_kmr[9] + 20);
	TimerSleep(20);
	step(396);
	printf("keyboard move %u (by %d,%d), size %u (by %d,%d), move ended "
	       "by a click %u (by %d,%d)\n", st->UBS_kmr[0],
	       (short) st->UBS_kmr[4], (short) st->UBS_kmr[5], st->UBS_kmr[1],
	       (short) st->UBS_kmr[6], (short) st->UBS_kmr[7], st->UBS_kmr[2],
	       (short) st->UBS_kmr[10], (short) st->UBS_kmr[11]);
	CHECK(st->UBS_kmr[0] == 15 && st->UBS_kmr[1] == 31 &&
	      st->UBS_kmr[2] == 7);
	step(397);
	printf("field size change %u (off by %d,%d, size by %d,%d)\n",
	       st->UBS_fsc, (short) st->UBS_kmr[10], (short) st->UBS_kmr[11],
	       (short) st->UBS_kmr[8], (short) st->UBS_kmr[9]);
	CHECK(st->UBS_fsc == 63);
	/* the edit controller of the UI */
	step(398);
	step(399);
	Shot(399);
	step(400);
	step(401);
	printf("edit controller: %u\n", st->UBS_gec);
	CHECK(st->UBS_gec == 127);
	/* the page controller of the UI */
	step(402);
	Shot(402);
	step(403);
	Shot(403);
	step(404);
	printf("page controller: %u (next %u, previous %u, last went to "
	       "page %u, %u go to page requests)\n", st->UBS_gpc, st->UBS_pages[0], st->UBS_pages[1],
	       st->UBS_pages[2], st->UBS_pages[3]);
	CHECK(st->UBS_gpc == 63);
	/* the display controller of the UI */
	step(405);
	Shot(405);
	step(406);
	step(407);
	printf("display controller: %u\n", st->UBS_gdc);
	CHECK(st->UBS_gdc == 255);
	/* the view controller of the UI, a view it scales */
	for (i = 408; i <= 413; i++) {
	    step(i);
	    Shot(i);
	}
	printf("view controller: %u, scales %#lx %#lx %#lx %#lx %#lx\n",
	       st->UBS_gvc, (unsigned long) st->UBS_scale[0],
	       (unsigned long) st->UBS_scale[1],
	       (unsigned long) st->UBS_scale[2],
	       (unsigned long) st->UBS_scale[3],
	       (unsigned long) st->UBS_scale[4]);
	CHECK(st->UBS_gvc == 7);
	CHECK(st->UBS_scale[0] == 0x20000 && st->UBS_scale[1] == 0x30000 &&
	      st->UBS_scale[2] == 0x1c000 && st->UBS_scale[3] == 0x18000 &&
	      st->UBS_scale[4] == 0x10000);
	/* the tool manager of the UI */
	for (i = 414; i <= 418; i++) {
	    step(i);
	    Shot(i);
	}
	printf("tool manager: %u\n", st->UBS_gtc);
	CHECK(st->UBS_gtc == 1023);
	/* the express menu of the UI */
	for (i = 419; i <= 422; i++) {
	    step(i);
	    Shot(i);
	}
	printf("express menu: %u\n", st->UBS_emc);
	CHECK(st->UBS_emc == 511);
	/* the field's express menu */
	for (i = 423; i <= 426; i++) {
	    step(i);
	    Shot(i);
	}
	printf("field express menu: %u\n", st->UBS_femc);
	CHECK(st->UBS_femc == 1023);
	/* a dialog discarded when closed (once the input queue is
	 * through), loaded again */
	step(434);
	Shot(434);
	step(435);
	TimerSleep(20);
	step(436);
	TimerSleep(20);
	step(437);
	printf("discarded dialog: %u\n", st->UBS_discard);
	CHECK(st->UBS_discard == 63);
	/* drag scrolling below a view, repeated, to its drag bounds */
	step(438);
	TimerSleep(10);
	{
	    word x = (word) (st->UBS_dragWin[0] + 20);

	    ToIM(MSG_IM_PTR_CHANGE, x, (word) (st->UBS_dragWin[1] + 10),
		 PI_absX | PI_absY);
	    TimerSleep(5);
	    ToIM(MSG_IM_BUTTON_CHANGE, 60000, 0, BUTTON_0 | BI_PRESS);
	    TimerSleep(5);
	    ToIM(MSG_IM_PTR_CHANGE, x, (word) (st->UBS_dragWin[3] + 30),
		 PI_absX | PI_absY);
	    TimerSleep(90);
	    Shot(439);
	    step(439);
	    ToIM(MSG_IM_BUTTON_CHANGE, 61000, 0, BUTTON_0);
	    TimerSleep(10);
	}
	step(440);
	printf("drag scrolling: %u (origin %d,%d)\n", st->UBS_drag,
	       st->UBS_dragOrigin[0], st->UBS_dragOrigin[1]);
	CHECK(st->UBS_drag == 63);
	/* the focus left on a text object when a trigger is pressed */
	step(441);
	printf("text focus: %u\n", st->UBS_textFocus);
	CHECK(st->UBS_textFocus == 7);
	/* tabs: the selected one open below, the others closed by a
	 * white line; black right edges */
	step(442);
	TimerSleep(30);
	Shot(442);
	{
	    const sword *s = st->UBS_tabSel, *u = st->UBS_tabUnsel;
	    unsigned long wh = ghal_display_read_back(s[0] + 3, s[1]);
	    unsigned long bg = ghal_display_read_back(u[0] + 3, u[1]);
	    unsigned long bk = ghal_display_read_back(s[2] - 1, s[1] + 5);

	    printf("tabs: %u, selected %d,%d-%d,%d\n", st->UBS_tabs,
		   s[0], s[1], s[2], s[3]);
	    CHECK(st->UBS_tabs == 15);
	    CHECK(wh != bg && bk != wh && bk != bg);
	    CHECK(ghal_display_read_back(u[0] + 3, u[1] + 2) == wh);
	    CHECK(ghal_display_read_back(u[0] + 5, u[3] - 1) == wh);
	    CHECK(ghal_display_read_back(s[0] + 5, s[3] - 1) == bg);
	    CHECK(ghal_display_read_back(u[2] - 1, u[1] + 5) == bk);
	}
	step(443);
	printf("dynamic popup list: %u\n", st->UBS_tabs);
	CHECK(st->UBS_tabs == 31);
	/* texts in views of their own: from the start, and one that
	 * did not fit (by the queue); scrolled to the end of more text */
	step(447);
	TimerSleep(20);
	step(448);
	TimerSleep(20);
	Shot(448);
	step(449);
	printf("texts in views: %u (origin %d)\n", st->UBS_tview,
	       st->UBS_tviewOrg);
	CHECK(st->UBS_tview == 255);
	printf("standard sounds: counts %u %u %u %u\n", st->UBS_snd[0],
	       st->UBS_snd[1], st->UBS_snd[2], st->UBS_snd[3]);
    }
    printf("system menu button at %d,%d %dx%d, title bar %d..%d\n",
	   st->UBS_sys[0], st->UBS_sys[1], st->UBS_sys[2], st->UBS_sys[3],
	   st->UBS_sys[4], st->UBS_sys[5]);
    printf("long menu %d..%d, down scroller at %d, scrolled to %d\n",
	   st->UBS_long[0], st->UBS_long[1], st->UBS_long[2],
	   st->UBS_long[3]);
    printf("radio applied %u times (last %u), check boxes %u (%u)\n",
	   st->UBS_radioApplies, st->UBS_radioSel, st->UBS_checkApplies,
	   st->UBS_checkSel);
    printf("popup list button %dx%d, applied %u times (last %u)\n",
	   st->UBS_sizeButton[0], st->UBS_sizeButton[1],
	   st->UBS_sizeApplies, st->UBS_sizeSel);
    printf("scrollbar %dx%d (scroll area %d), applied %u times, "
	   "dragged to %u\n", st->UBS_scrollBar[0], st->UBS_scrollBar[1],
	   st->UBS_scrollBar[2], st->UBS_scrollApplies, st->UBS_scrollDrag);
    printf("view %dx%d, its page %dx%d\n", st->UBS_view[2], st->UBS_view[3],
	   st->UBS_view[0], st->UBS_view[1]);
    printf("scrolling list: items %d high, %d shown in %dx%d, paged to "
	   "top item %d\n", st->UBS_slist[0], st->UBS_slist[1],
	   st->UBS_slist[2], st->UBS_slist[3], st->UBS_slist[4]);
    printf("dynamic list: %u monikers asked for, %u items, scrolled to "
	   "top item %u (first item %u)\n", st->UBS_dlist[0],
	   st->UBS_dlist[1], st->UBS_dlist[2], st->UBS_dlist[3]);
    printf("glyph %dx%d, with a longer text %d wide; separator %dx%d\n",
	   st->UBS_glyph[0], st->UBS_glyph[1], st->UBS_glyph[4],
	   st->UBS_glyph[2], st->UBS_glyph[3]);
    printf("text: lines %u, height %u, attrs %#x, line 2 at %u; then %u; view x was %u\n",
	   st->UBS_text[0], st->UBS_text[1], st->UBS_text[2],
	   st->UBS_text[3], st->UBS_text[4], st->UBS_text[5]);
    printf("text focus: sel flags %#x, flags %#x, cursor %d,%d; at 5: %d,%d; "
	   "typed: %d,%d\n",
	   st->UBS_text2[0], st->UBS_text2[1], (short) st->UBS_text2[2],
	   (short) st->UBS_text2[3], (short) st->UBS_text2[4],
	   (short) st->UBS_text2[5], (short) st->UBS_text2[6],
	   (short) st->UBS_text2[7]);
    printf("text keys: line 2 at %u, selected %u-%u, End %u, word %u, "
	   "down %u, height with Enter %u, end %u\n",
	   st->UBS_text3[0], st->UBS_text3[1], st->UBS_text3[2],
	   st->UBS_text3[3], st->UBS_text3[4], st->UBS_text3[5],
	   st->UBS_text3[6], st->UBS_text3[7]);
    printf("text mouse: press at %u (x %d), dragged to %u, back to %u; "
	   "word %u-%u\n",
	   st->UBS_text4[0], (short) st->UBS_text4[1], st->UBS_text4[2],
	   st->UBS_text4[3], st->UBS_text4[4], st->UBS_text4[5]);
    printf("GenText: state %#x %#x, %ux%u at %u in its composite; note "
	   "%ux%u (text %u), grown %u (text %u)\n",
	   st->UBS_gtext[0], st->UBS_gtext[1], st->UBS_gtext[2],
	   st->UBS_gtext[3], st->UBS_gtext[4], st->UBS_gtext[5],
	   st->UBS_gtext[6], st->UBS_gtext[7], st->UBS_gtext[14],
	   st->UBS_gtext[15]);
    printf("GenText: note opt flags %#x, parent %#x, asked %u times\n",
	   st->UBS_gtext[16], st->UBS_gtext[17], st->UBS_gtext[19]);
    printf("GenText: focus %#x, typed \"%s\", status %u (%#x), applied %u "
	   "(%#x), disabled %#x\n",
	   st->UBS_gtext[12], st->UBS_name, st->UBS_gtext[10],
	   st->UBS_gtext[11], st->UBS_gtext[8], st->UBS_gtext[9],
	   st->UBS_gtext[13]);
    printf("GenText: one line scrolled to %d (cursor at %d), Home %d (%d)\n",
	   st->UBS_scroll[0], st->UBS_scroll[1], st->UBS_scroll[2],
	   st->UBS_scroll[3]);
    printf("GenGadget: drawn %u, %ux%u, font %#x\n", st->UBS_gadget[0],
	   st->UBS_gadget[1], st->UBS_gadget[2], st->UBS_gadget[3]);
    printf("UserDoDialog: response %u, open %u, held %u then %u\n",
	   st->UBS_dlg[0], st->UBS_dlg[1], st->UBS_dlg[2], st->UBS_dlg[3]);
    printf("Standard dialog: response %u, open %u, children %u, focus %u; "
	   "sent %#x, \"%s\"\n", st->UBS_std[0], st->UBS_std[1],
	   st->UBS_std[2], st->UBS_std[3], st->UBS_std[4], st->UBS_stdText);
    printf("Spin gadget: applied %u times, last %u (flags %#x), shows \"%s\"\n",
	   st->UBS_count[0], st->UBS_count[1], st->UBS_count[2],
	   st->UBS_countText);
    printf("File selector: %u notifications (entry %u, flags %#x)\n",
	   st->UBS_fsel[0], st->UBS_fsel[1], st->UBS_fsel[2]);
    for (i = 0; i < 6; i++)
	printf("  selection %d: entry %u, flags %#x, \"%s\"\n", i,
	       st->UBS_fselSel[i][0], st->UBS_fselSel[i][1],
	       st->UBS_fselName[i]);
    printf("  paths \"%s\", \"%s\"\n", st->UBS_fselPath[0],
	   st->UBS_fselPath[1]);
    printf("Controller: %u updates (features %#x, tools %#x, data %u), "
	   "%u at the output (%#x)\n", st->UBS_ctl[0], st->UBS_ctl[1],
	   st->UBS_ctl[2], st->UBS_ctl[3], st->UBS_ctl[4], st->UBS_ctl[5]);
    for (i = 0; i < 8; i++)
	printf("  check %d: features %#x, interactable %#x, enabled %#x, "
	       "children %#x\n", i, st->UBS_ctlAt[i][0], st->UBS_ctlAt[i][1],
	       st->UBS_ctlAt[i][2], st->UBS_ctlAt[i][3]);
    printf("Tool group: children %#x, enabled %#x, highlighted %#x\n",
	   st->UBS_tgrp[0], st->UBS_tgrp[1], st->UBS_tgrp[2]);
    printf("Document control: %d children, usable %#x; enabled %#x, with "
	   "a document %#x, a dirty one %#x\n", st->UBS_docCtl[0],
	   st->UBS_docCtl[1], st->UBS_docCtl[2], st->UBS_docCtl[3],
	   st->UBS_docCtl[4]);
    printf("Document control's dialogs: tasks");
    for (i = 0; i < 9; i++)
	printf(" %u", st->UBS_docDlg[i]);
    printf("\n");
    printf("Document group: attrs %#x, protocol %u, default name on "
	   "disk %u, found %u; file id %#x %#x, of none %#x\n",
	   st->UBS_docGrp[0], st->UBS_docGrp[1], st->UBS_docGrp[2],
	   st->UBS_docGrp[3], st->UBS_docGrp[4], st->UBS_docGrp[5],
	   st->UBS_docGrp[6]);
    printf("IACP:");
    for (i = 0; i < 14; i++)
	printf(" %u", st->UBS_iacp[i]);
    printf("\n");
    printf("Document:");
    for (i = 0; i < 14; i++)
	printf(" %#x", st->UBS_doc[i]);
    printf("\n");
    printf("Save as:");
    for (i = 0; i < 7; i++)
	printf(" %#x", st->UBS_docAs[i]);
    printf("\n");
    printf("Copy, move, type:");
    for (i = 0; i < 8; i++)
	printf(" %#x", st->UBS_docOb[i]);
    printf("\n");
    printf("Low disk:");
    for (i = 0; i < 8; i++)
	printf(" %u", st->UBS_low[i]);
    printf("\n");
    printf("File change:");
    for (i = 0; i < 16; i++)
	printf(" %u", st->UBS_fcn[i]);
    printf("\n");
    printf("File menu pinned at %d,%d %dx%d\n", st->UBS_pinned[0],
	   st->UBS_pinned[1], st->UBS_pinned[2], st->UBS_pinned[3]);

    printf("geode checks: %u, failed %u (first at uiboot.goc line %u)\n",
	   st->UBS_checks, st->UBS_fails, st->UBS_failLine);
    for (i = 0; i < st->UBS_fails && i < 8; i++)
	printf("  failed: uiboot.goc line %u\n", st->UBS_failLines[i]);
    CHECK(st->UBS_checks >= 90 && !st->UBS_fails);

    /* the UI detached: uiboot goes, the UI's process ends */
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(ui, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("uiboot  ") && !Find("ui      "));
    CHECK(!Find("uiboot  "));
    CHECK(!Find("ui      ") && !Find("motif   "));
    CHECK(!Find("sound   "));

    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
