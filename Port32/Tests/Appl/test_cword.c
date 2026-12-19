/*
 * test_cword.c -- Crossword (Appl/Games/CWord, cword.geo), started as the UI
 * starts an application (as test_sokoban.c): booted with the Motif specific
 * UI on the host video driver, "[ui] execOnStartup = cword".  The test
 * driver cwordtest (Geode/cwordtest.goc), a process of its own, gives the
 * Board the real sample puzzles of the product (Installed/ProductFiles) and
 * has it draw them into a bitmap, whole and inside a clip rectangle, which
 * is compared with what the engine says of each cell: the lines of the
 * cells, the holes, the selected square inverted, empty cells white, a
 * letter written (Port32/ABI.md 13dj).
 */
#define _GNU_SOURCE		/* (setenv) */
#include "kernelC.h"
#include <initfile.h>
#include <sysstats.h>
#include <system.h>
#include <iapp.h>
#include "ghal.h"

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
    X(cword) X(cwordtest) X(compress) X(wordmat) X(wmlib) X(glbisrv)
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

/* a string of the INI file ("" if there is none) */
static void ReadStr(const char *cat, const char *key, char *out, size_t size)
{
    MemHandle mh;
    word len;

    out[0] = 0;
    if (InitFileReadStringBlock(cat, key, &mh, 0, &len) == 0 && mh) {
	strncpy(out, (const char *) MemLock(mh), size - 1);
	out[size - 1] = 0;
	MemFree(mh);
    }
}

#define WAIT_FOR(cond) \
    do { int n_; for (n_ = 0; n_ < 500 && !(cond); n_++) TimerSleep(1); \
    } while (0)
/* the dialogs and the work of the threads behind them: longer */
#define WAIT_LONG(cond) \
    do { int n_; for (n_ = 0; n_ < 1500 && !(cond); n_++) TimerSleep(2); \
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

/* a file in a directory of USERDATA: the Word Matcher made its list there */
static int MadeWordList(void)
{
    char path[300], name[260], sub[600], name2[260];
    ghal_dir *dir, *dir2;
    ghal_fs_info info, info2;
    int found = 0;

    snprintf(path, sizeof(path), "%s%cUSERDATA", top, sep);
    if (ghal_fs_opendir(path, &dir) != GHAL_OK)
	return 0;
    while (!found && ghal_fs_readdir(dir, name, sizeof(name), &info) == GHAL_OK) {
	if (name[0] == '.' || !(info.attrs & GHAL_FS_ATTR_DIR))
	    continue;
	snprintf(sub, sizeof(sub), "%s%c%s", path, sep, name);
	if (ghal_fs_opendir(sub, &dir2) != GHAL_OK)
	    continue;
	while (ghal_fs_readdir(dir2, name2, sizeof(name2), &info2) == GHAL_OK)
	    if (name2[0] != '.' && !(info2.attrs & GHAL_FS_ATTR_DIR))
		found = 1;
	ghal_fs_closedir(dir2);
    }
    ghal_fs_closedir(dir);
    return found;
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
    GeodeLoadError e;
    char *slash;
    GeodeHandle ui, app, drv;
    CWTState *st;
    void (*step)(word);
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    int i;
    const unsigned char *const data[4] = { sample_c_data, crossw_r_data,
					   housewor_data, minced_w_data };
    static const struct { const char *name; int rows, cols; } samples[4] = {
	{ "sample_c.000", 13, 13 }, { "crossw_r.000", 11, 11 },
	{ "housewor.000", 21, 21 }, { "minced_w.000", 21, 21 }
    };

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
	strcpy(slash + 1, "CWRDTOP");
    } else
	strcpy(top, "CWRDTOP");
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
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/SPOOL", NULL, 0);
    Put("PRIVDATA/STATE", NULL, 0);
    ClearDir("PRIVDATA/STATE");
    ClearDir("PRIVDATA");		/* the user document of Crossword */
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("USERDATA/Word Matcher", NULL, 0);	/* the word list of the Word Matcher */
    Put("WORLD", NULL, 0);
    ClearDir("WORLD");		/* (no server of an earlier run of the test) */
    /* (the servers of the IACP launches: real files of their tokens) */
    Put("WORLD/wordmat.geo", wordmat_geode, wordmat_geode_size);
    Put("WORLD/glbisrv.geo", glbisrv_geode, glbisrv_geode_size);
    Put("DOCUMENT", NULL, 0);
    Put("DOCUMENT/Crossword Puzzles", NULL, 0);
    ClearDir("DOCUMENT/Crossword Puzzles");
    Put("geos.ini", ini, sizeof(ini) - 1);
    /* the real sample puzzles of the product */
    Put("DOCUMENT/Crossword Puzzles/sample_c.000", sample_c_data,
	sample_c_data_size);
    Put("DOCUMENT/Crossword Puzzles/crossw_r.000", crossw_r_data,
	crossw_r_data_size);
    Put("DOCUMENT/Crossword Puzzles/housewor.000", housewor_data,
	housewor_data_size);
    Put("DOCUMENT/Crossword Puzzles/minced_w.000", minced_w_data,
	minced_w_data_size);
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

    step(1);
    CHECK(V(0));
    /* the process's open has the Board (the keyboard's draw options) and the
     * quick tips box up (no INI key yet): "Let's Play" has no last puzzle,
     * so the puzzle box comes up, with the user document made; there is
     * nothing in progress: it shows the new puzzles */
    WAIT_LONG((step(2), V(0)));
    CHECK(V(0) && V(2) == 1);
    step(3);
    WAIT_LONG((step(4), V(0) && V(1) == 1));
    printf("puzzle box: user document open %u, mode %u (1: new puzzles)\n",
	   V(0), V(1));
    CHECK(V(0) && V(1) == 1);
    for (i = 0; i < 4; i++) {
	/* the puzzle through the real file box: the selector lists it by its
	 * long name, "Play Puzzle" gives it to the engine and the Board */
	if (i > 0) {
	    step(40);
	    WAIT_LONG((step(4), V(0)));
	    CHECK(V(0));
	}
	strncpy(st->CWTS_name, (const char *) data[i] + 4, sizeof(st->CWTS_name));
	st->CWTS_mode = 1;
	step(50);
	printf("%s: selected %u, read back %u\n", st->CWTS_name, V(2), V(3));
	CHECK(V(2) && V(3));
	WAIT_LONG((step(5), V(0)));
	printf("  played: open %u name %u board %u dialog up %u last error %u\n", V(1), V(2), V(3), V(4), V(5));
	printf("    path disk %#x \"%s\"\n", V(6), st->CWTS_text);
	CHECK(V(0));
	step(10 + i);
	printf("%s: %u rows, %u columns, cells of %u, board %u points, "
	       "lower right %u, at %d,%d, draw options %#x\n", samples[i].name,
	       V(0), V(1), V(2), V(3), V(4), (int) (short) V(5), (int) (short) V(6),
	       V(7));
	CHECK(V(0) == samples[i].rows && V(1) == samples[i].cols &&
	      V(2) == 23 && V(3) == V(1) * 23 + 3 && V(4) == V(3));
	Shot(10 + i);
	/* the ClueLists have the lines of the clues */
	step(33);
	printf("  clue lists: %u lines across, %u down; %u across clues (%u split, "
	       "%u whole)\n", V(0), V(1), V(2), V(3), V(4));
	printf("    line width %u and %u\n", V(5), V(6));
	CHECK(V(0) > 0 && V(1) > 0);
	/* drawn whole: every cell as the engine says, with its lines */
	step(20);
	printf("  drawn: %u cells, %u holes, %u with lines, %u bad, %u empty "
	       "and white\n", V(0), V(1), V(2), V(3), V(4));
	printf("    bad: lines %u, holes %u, selected %u, empty %u\n", V(6), V(7),
	       V(8), V(9));
	CHECK(V(0) > 0 && V(2) == V(0) && V(3) == 0);
	/* the selection moves by the grid (next, previous, hole, edge, clue) and
	 * the board drawn with it is right again */
	step(30);
	printf("  selection: moves done %u, hole %u, edge %u\n", V(0), V(3), V(4));
	CHECK(V(0));
	step(20);
	CHECK(V(0) > 0 && V(2) == V(0) && V(3) == 0);
	/* drawn in a clip rectangle: the cells inside only */
	step(21);
	printf("  clipped: %u cells, %u with lines, %u bad, corner clear %u\n",
	       V(0), V(2), V(3), V(5));
	CHECK(V(0) > 0 && V(2) == V(0) && V(3) == 0 && V(5));
	/* the keyboard: letters, arrows, delete, hints */
	step(31);
	CHECK(V(0));
	step(34);
	if (i == 3) {
	    /* a letter in a cell of the last puzzle: the cell is written */
	    step(22);
	    printf("letter: %u dark points before, %u after\n", V(0), V(1));
	    CHECK(V(2) && V(1) > V(0));
	    step(34);
	}
	/* the whole puzzle typed (it is saved when the next one is played) */
	st->CWTS_index = i;
	step(32);
	printf("  typed %u cells, the puzzle is %u (0 right), with one wrong %u\n",
	       V(0), V(1), V(2));
	printf("  not as solved: %u cells, last user/solution %#x\n", V(3), V(4));
    }
    /* the checks: Check Puzzle, Clear Wrong Squares, Find Empty Square, Clear
     * Puzzle, Check Word; then the puzzle right: the end of the game */
    step(80);
    printf("check puzzle: marked %u, wrong squares %u of %u, cleared %u\n", V(0),
	   V(1), V(2), V(3));
    CHECK(V(0) && V(1) == 1 && V(3));
    step(81);
    printf("find empty: selected %u, wanted %u, left after clear %u\n", V(1),
	   V(2), V(3));
    CHECK(V(0) && !V(3));
    step(82);
    printf("check word: %u wrong squares\n", V(0));
    CHECK(V(0) == 1 && V(1));
    step(83);
    step(84);
    /* the last one is completed: it goes from the puzzles in progress to the
     * completed ones, the puzzle box comes up and shows it so */
    step(70);
    WAIT_LONG((step(4), V(0)));
    CHECK(V(0));
    step(71);
    printf("completed: found %u, listed so %u, not in progress %u, not new %u\n",
	   V(0), V(1), V(2), V(3));
    /* the first puzzle again: it is in progress, its letters and its
     * selection come back from the user document */
    strncpy(st->CWTS_name, (const char *) data[0] + 4, sizeof(st->CWTS_name));
    st->CWTS_mode = 0;
    step(50);
    CHECK(V(2) && V(3));
    WAIT_LONG((step(5), V(0)));
    CHECK(V(0));
    step(10);
    step(35);
    printf("from the user document: %u cells, %u not as typed, selection %u "
	   "saved %u\n", V(0), V(1), V(3), V(4));
    CHECK(V(0) && !V(1) && V(2));

    /* the IACP launches: the Word Matcher (a file of its token in WORLD, the
     * real application) is started by the launch; the Web Browser with no
     * URL in the INI file is not launched at all, with one it gets it */
    {
	word v = 0, got = 0;
	char s[80];
	GeodeHandle wm = 0, wm2;

	/* the real Word Matcher (a file of the token in WORLD, started by the
	 * launch as it is: it opens its application and its word list) */
	CHECK(!Find("wordmat "));
	step(110);
	for (i = 0; i < 3000 && !wm; i++) {
	    TimerSleep(5);
	    wm = Find("wordmat ");
	}
	for (i = 0; i < 600 && wm && !GeodeGetAppObject(wm); i++)
	    TimerSleep(5);
	printf("word matcher: launched %u, application object %u\n", !!wm,
	       wm ? !!GeodeGetAppObject(wm) : 0);
	CHECK(wm && GeodeGetAppObject(wm));
	/* the word list the application made: a file in its data directory
	 * (\"Word Matcher\", whatever the host calls it: a DOS name on dos32) */
	for (i = 0; i < 200 && !MadeWordList(); i++)
	    TimerSleep(5);
	CHECK(i < 200);
	/* asked once more it is the same application (a single geode) */
	step(110);
	TimerSleep(60);
	wm2 = Find("wordmat ");
	CHECK(wm2 == wm);
	step(111);
	TimerSleep(120);
	CHECK(InitFileReadInteger("cwiacpweb", "launched", &v) != 0);
	InitFileWriteString("cword", "url", "http://cword.test/puzzles");
	step(111);
	got = 0;
	for (i = 0; i < 400 && !got; i++) {
	    TimerSleep(5);
	    got = InitFileReadInteger("cwiacpweb", "launched", &v) == 0 && v;
	}
	s[0] = 0;
	ReadStr("cwiacpweb", "url", s, sizeof(s));
	printf("web browser: launched %u, url \"%s\"\n", got, s);
	CHECK(got && !strcmp(s, "http://cword.test/puzzles"));
	s[0] = 0;
	ReadStr("cwiacpweb", "from", s, sizeof(s));
	CHECK(!strncmp(s, "cword", 5));
	CHECK(InitFileReadInteger("cwiacpweb", "type", &v) == 0 &&
	      v == IADT_URL);
    }

    step(112);
    WAIT_FOR(!Find("wordmat ") && !Find("glbisrv "));
    CHECK(!Find("wordmat ") && !Find("glbisrv "));
    /* quit: the game goes and the UI with it */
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
