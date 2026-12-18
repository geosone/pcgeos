/*
 * test_cword_pen.c -- the pen of Crossword (app.cword.pen): the boot and the
 * puzzle as test_cword.c has them, with a pen ([system] penBased) and a
 * handwriting library (thwr.geo: gestures by their shape, one character a
 * stroke), and the strokes through the input manager onto the cells of a
 * real puzzle (sample_c): a letter, the hint, the minus, the period, a mode
 * character and its replacement, the reset of the macro by the switch to the
 * keyboard (Port32/ABI.md 13dj).
 */
#define _GNU_SOURCE		/* (setenv) */
#include "kernelC.h"
#include <initfile.h>
#include <sysstats.h>
#include <system.h>
#include "ghal.h"
#include <Internal/im.h>
#include <input.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __DJGPP__
/* dosrun reads OUT.TXT after a hang too: commit each line so the progress
 * up to the hang is in the file (DOS writes the size at close/commit) */
#include <unistd.h>
#define printf(...) (printf(__VA_ARGS__), fsync(1))
#endif

#define TP_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(wav) X(sound) X(stream) \
    X(cword) X(cwordtest) X(compress) X(thwr) X(pen)
#define TP_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
TP_EMBEDDED(TP_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as cwordtest.goc */
typedef struct {
    GeodeHandle	CWTS_process;
    word	CWTS_attached;
    word	CWTS_checks, CWTS_fails, CWTS_failLine;
    word	CWTS_failLines[32];
    word	CWTS_vals[16];
    char	CWTS_name[48];
    word	CWTS_mode;
    word	CWTS_index;
    char	CWTS_text[80];
    word	CWTS_arg[4];
} CWTState;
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
/* the dialogs and the work of the threads behind them: longer */
#define WAIT_LONG(cond) \
    do { int n_; for (n_ = 0; n_ < 1500 && !(cond); n_++) TimerSleep(2); \
    } while (0)

#define EMPTY	0x20		/* the user letter of an empty cell */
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

/* the files of an earlier run gone from a directory of the top (the
 * runs share it): the state files */
static void ClearDir(const char *dirName)
{
    char path[300], name[260], file[600];
    ghal_dir *dir;
    ghal_fs_info info;

    snprintf(path, sizeof(path), "%s%c%s", top, sep, dirName);
    if (ghal_fs_opendir(path, &dir) != GHAL_OK)
	return;
    while (ghal_fs_readdir(dir, name, sizeof(name), &info) == GHAL_OK) {
	if (name[0] == '.')
	    continue;
	snprintf(file, sizeof(file), "%s%c%s", path, sep, name);
	(void) ghal_fs_delete(file);
    }
    ghal_fs_closedir(dir);
}

static GeodeHandle Find(const char *name)
{
    return GeodeFind(name, GEODE_NAME_SIZE, 0, 0);
}

static int ShotAt(const char *at, int step)
{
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
    const char *f = getenv("CWORD_SHOT"), *at = getenv("CWORD_SHOT_AT");
    char name[400];
    FILE *o;
    int x, y, w = 640, h = 480;

    if (!f || (at && !ShotAt(at, step)))
	return;
    TimerSleep(30);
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



extern const unsigned char sample_c_data[], crossw_r_data[], housewor_data[],
    minced_w_data[];
extern const unsigned long sample_c_data_size, crossw_r_data_size,
    housewor_data_size, minced_w_data_size;

/* a stroke of the pen from x, y through the points (dx, dy apart), through
 * the input manager (as test_ui_boot.c) */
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

/* a stroke of the pen from x, y through the points (dx, dy apart) */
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

/* a straight stroke of n points, dx and dy apart */
static void Line(word x, word y, sword dx, sword dy, int n)
{
    sword d[40][2];
    int i;

    for (i = 0; i < n && i < 40; i++) {
	d[i][0] = dx;
	d[i][1] = dy;
    }
    Stroke(x, y, (const sword (*)[2]) d, i);
}

/* a letter: it zigzags, 10 wide and 6 high (not a minus, not a period) */
static void Letter(word x, word y)
{
    static const sword zig[][2] = {
	{ 2, 6 }, { 2, -6 }, { 2, 6 }, { 2, -6 }, { 2, 0 }
    };

    Stroke((word) (x - 5), (word) (y - 3), zig, 5);
}

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = cword\r\n"
	"[screen 0]\r\ndriver = hostvid\r\n"
	"device = Host Display: 640x480\r\n"
	"[input]\r\nkeyboardOnly = false\r\n"
	"[uiFeatures]\r\nexpressOptions = 4041\r\n"
	"docControlOptions = 0\r\nlaunchOptions = 32768\r\n"
	"launchModel = 2\r\nlaunchLevel = 3\r\nwindowOptions = 2048\r\n"
	"helpOptions = 0\r\n"
	"[motif options]\r\ntaskBarEnabled = true\r\n"
	"taskBarPosition = 2\r\ntaskBarAutoHide = false\r\n"
	"taskBarMovable = false\r\nbuttonInvertDelay = 6\r\n"
	"activetitlebarcolor = 8\r\nclickSounds = false\r\n"
	"rightClickHelp = true\r\ngadgetRepeatDelay = 18\r\n"
	"scrollArrowSize = 12\r\nhelpbgColor = 254\r\nselectColor = 135\r\n"
	"[spool]\r\nhostPrinters = false\r\n";
    static const char pn[] = "[system]\r\npenBased = true\r\n"
			     "inkTimeout = 40\r\n";
    static const char hw[] = "[ui]\r\nhwr = thwr.geo\r\n";
    static char penIni[sizeof(ini) + sizeof(pn) + sizeof(hw)];
    GeodeLoadError e;
    char *slash;
    GeodeHandle ui, app, drv;
    CWTState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    word c0, r0, x, y;
    int i;

    setvbuf(stdout, NULL, _IONBF, 0);
    (void) argc;
#ifdef __linux__
    setenv("GEOS_DISPLAY", "window", 1);
#endif
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "CWRDPEN");
    } else
	strcpy(top, "CWRDPEN");
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
    }
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/compress.geo", compress_geode, compress_geode_size);
    Put("SYSTEM/spool.geo", spool_geode, spool_geode_size);
    Put("SYSTEM/thwr.geo", thwr_geode, thwr_geode_size);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/SPOOL", NULL, 0);
    Put("PRIVDATA/STATE", NULL, 0);
    ClearDir("PRIVDATA/STATE");
    ClearDir("PRIVDATA");
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("DOCUMENT/Crossword Puzzles", NULL, 0);
    ClearDir("DOCUMENT/Crossword Puzzles");
    /* (into the first [ui]: a second one is not read) */
    snprintf(penIni, sizeof(penIni), "%s%s%s", hw, ini + 6, pn);
    Put("geos.ini", penIni, strlen(penIni));
    Put("DOCUMENT/Crossword Puzzles/sample_c.000", sample_c_data,
	sample_c_data_size);
#define TP_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    TP_EMBEDDED(TP_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("cword   "));
    app = Find("cword   ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("cwordtest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->CWTS_attached);
#define V(i)	(st->CWTS_vals[i])
#define CELL(c, r)	(st->CWTS_arg[0] = (c), st->CWTS_arg[1] = (r), step(101))

    step(1);
    CHECK(V(0));
    /* the pen's open: the Board in the pen's system (0), the tips box up */
    WAIT_LONG((step(2), V(0)));
    printf("open: system %u (0 pen)\n", V(2));
    CHECK(V(0) && V(2) == 0);
    step(3);
    WAIT_LONG((step(4), V(0) && V(1) == 1));
    CHECK(V(0));
    {
	/* the long name of the sample as test_cword.c has it */
	strncpy(st->CWTS_name, (const char *) sample_c_data + 4,
		sizeof(st->CWTS_name));
    }
    st->CWTS_mode = 1;
    step(50);
    CHECK(V(2) && V(3));
    WAIT_LONG((step(5), V(0)));
    CHECK(V(0));
    step(100);
    printf("puzzle: system %u, draw options %#x, highlights %#x, cells %u, "
	   "%ux%u\n", V(0), V(1), V(2), V(3), V(4), V(5));
    CHECK(V(0) == 0 && V(3) == 23);
    step(102);
    c0 = V(0);
    r0 = V(1);
    printf("run of free cells at col %u row %u\n", c0, r0);
    CHECK(c0 != 0xffff);
    if (c0 == 0xffff)
	return 1;
    Shot(1);

    /* a letter: one stroke is "a" (thwr), into the cell of its center */
    CELL(c0, r0);
    x = V(0);
    y = V(1);
    printf("cell 0 at %u,%u: flags %#x user %#x\n", x, y, V(2), V(3));
    CHECK(V(3) == EMPTY);
    Letter(x, y);
    WAIT_LONG((CELL(c0, r0), V(3) != EMPTY));
    printf("letter: user %#x selected %u\n", V(3), V(4));
    CHECK((V(3) | 0x20) == 'a');
    Shot(2);

    /* the hint: a stroke up, "?", into the cell of its middle */
    CELL(c0 + 1, r0);
    x = V(0);
    y = V(1);
    Line(x, (word) (y + 15), 0, -1, 30);
    WAIT_LONG((CELL(c0 + 1, r0), V(3) != EMPTY));
    printf("hint: user %#x solution %#x\n", V(3), V(8));
    CHECK(V(3) == V(8));

    /* the minus: the cell is cleared */
    CELL(c0, r0);
    x = V(0);
    y = V(1);
    Line((word) (x - 5), y, 2, 0, 5);
    WAIT_LONG((CELL(c0, r0), V(3) == EMPTY));
    printf("minus: user %#x\n", V(3));
    CHECK(V(3) == EMPTY);

    /* the period: the cell is the selected one */
    CELL(c0 + 3, r0);
    x = V(0);
    y = V(1);
    CHECK(!V(4));
    /* (a dot is no 3 by 3 in the ink of the pen, its brush is in the bounds:
     * the period comes as the Board's gesture of a character) */
    st->CWTS_arg[0] = x;
    st->CWTS_arg[1] = y;
    step(105);
    WAIT_LONG((CELL(c0 + 3, r0), V(4)));
    printf("period: selected %u\n", V(4));
    CHECK(V(4));

    /* a mode character (a stroke down): drawn in its cell, the macro is in
     * progress; the next one (diagonal) replaces it with a letter */
    CELL(c0 + 2, r0);
    x = V(0);
    y = V(1);
    Line(x, (word) (y - 15), 0, 1, 30);
    WAIT_LONG((CELL(c0 + 2, r0), V(6)));
    printf("mode char: %#x, last cell %u, user %#x\n", V(6), V(5), V(3));
    CHECK(V(6) == 'M' && V(5) && V(3) == EMPTY);
    Shot(3);
    Line((word) (x - 15), (word) (y - 15), 1, 1, 30);
    WAIT_LONG((CELL(c0 + 2, r0), V(3) != EMPTY));
    printf("replaced: user %#x mode char %#x\n", V(3), V(6));
    CHECK((V(3) | 0x20) == 'b' && V(6) == 0);

    /* a gesture that is nothing to Crossword changes nothing */
    CELL(c0 + 1, r0);
    i = V(3);
    Line((word) (x - 15), (word) (y + 15), 1, -1, 30);
    TimerSleep(120);
    CELL(c0 + 1, r0);
    CHECK((int) V(3) == i);

    /* the macro reset: a mode character, then the switch to the keyboard
     * ends it (the cell is as it was: empty); and back to the pen */
    CELL(c0, r0);
    x = V(0);
    y = V(1);
    Line(x, (word) (y - 15), 0, 1, 30);
    WAIT_LONG((CELL(c0, r0), V(6)));
    CHECK(V(6) == 'M');
    st->CWTS_arg[0] = 0;
    step(104);
    printf("keyboard: system %u, draw options %#x, highlights %#x\n", V(0),
	   V(1), V(2));
    CHECK(V(0) == 1);
    CELL(c0, r0);
    printf("macro reset: mode char %#x user %#x\n", V(6), V(3));
    CHECK(V(6) == 0 && V(3) == EMPTY);
    st->CWTS_arg[0] = 1;
    step(104);
    printf("pen again: system %u\n", V(0));
    CHECK(V(0) == 0);

    /* quit */
    step(90);
    WAIT_FOR(!Find("cword   "));
    CHECK(!Find("cword   "));
    printf("geode checks: %u, failed %u (first at cwordtest.goc line %u)\n",
	   st->CWTS_checks, st->CWTS_fails, st->CWTS_failLine);
    for (i = 0; i < st->CWTS_fails && i < 32; i++)
	printf("  failed: cwordtest.goc line %u\n", st->CWTS_failLines[i]);
    CHECK(!st->CWTS_fails);

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("cwordtest "));
    CHECK(!Find("cwordtest "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
