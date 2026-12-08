/*
 * test_impex.c -- the impex library (Library/Impex) with the Ascii
 * translation library (Library/Trans/Text/Ascii).  The UI is booted
 * from a GEOS top (GIXTOP) with "[ui] specific = motif" and the
 * application impexobj (Geode/impexobj.goc) of "[ui] execOnStartup",
 * which has an ImportControl and an ExportControl for text.  ascii.geo
 * and eps.geo (no text library: not listed) are in SYSTEM\IMPEX.
 * Where the display is X11, on a screen of its own (Xvfb).
 *
 * The steps (impexobj's, on its process thread):
 *   1. ImpexCreateTempFile, ImpexDeleteTempFile; ImpexImportFromMetafile
 *      and ImpexExportToMetafile through the Ascii library;
 *   2. 3. both dialogs up: the format lists (FormatEnum) with the
 *      ASCII format, its name and default file mask;
 *   10. 11. a DOS text file (CR LF, code page 437) imported on the
 *      impex thread: the application's transfer item;
 *   20. to 27. text exported: the files' bytes (CR LF, the character
 *      set), a large one, an existing file overwritten (yes) and kept
 *      (no);
 *   30. to 38. the errors: a character the code page does not have
 *      (TransErrorStrings), a file gone, an invalid name, the
 *      controller's own box, hidden errors; each box answered;
 *   40. an export the application does not complete: the application
 *      exits with the impex thread waiting, which goes with it.
 * After each operation the impex thread is gone (the application's
 * thread count), its ImpexThreadInfo freed and the temporary VM file
 * deleted.
 */
#include "kernelC.h"
#include <initfile.h>
#include <system.h>
#include <sysstats.h>
#include "ghal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char ui_geode[], impexobj_geode[], impex_geode[],
			   ascii_geode[], eps_geode[], motif_geode[],
			   hostvid_geode[], vidmem_geode[], berkeley_fnt[],
			   text_geode[], styles_geode[], ruler_geode[],
			   color_geode[], ansic_geode[], math_geode[];
extern const unsigned long ui_geode_size, impexobj_geode_size,
			   impex_geode_size, ascii_geode_size, eps_geode_size,
			   motif_geode_size, hostvid_geode_size,
			   vidmem_geode_size, berkeley_fnt_size,
			   text_geode_size, styles_geode_size,
			   ruler_geode_size, color_geode_size,
			   ansic_geode_size, math_geode_size;

/* as impexobj.goc */
typedef struct {
    GeodeHandle		IOS_process;
    ThreadHandle	IOS_thread;
    word		IOS_attached, IOS_opened;
    word		IOS_checks, IOS_fails, IOS_failLine;
    word		IOS_failLines[8];
    word		IOS_baseChildren;
    word		IOS_imports, IOS_exports;
    word		IOS_onOtherThread;
    ThreadHandle	IOS_impexThread;
    MemHandle		IOS_threadInfo;
    word		IOS_threadInfoSize;
    word		IOS_returnMsgOK, IOS_impexODOK;
    word		IOS_dataClass;
    word		IOS_format, IOS_manuf;
    word		IOS_textCount;
    char		IOS_text[64];
    word		IOS_pageSetup[4];
    word		IOS_hold;
    word		IOS_exportText;
    word		IOS_completed[2];
    word		IOS_success[2];
    word		IOS_acks[2];
    word		IOS_detachAcks[2];
    word		IOS_cancels;
    word		IOS_children[2];
    word		IOS_answer;
    word		IOS_answered;
    word		IOS_dlgUp;
    char		IOS_dlgText[256];
    char		IOS_tempName[2][16];
    char		IOS_mask[2][16];
    char		IOS_defName[16];
    word		IOS_formats[2];
    word		IOS_mapItems[3];
    char		IOS_mapMoniker[16];
    word		IOS_mapData[6];
} IOState;

#define IO_STEP_ANSWER	90

static int fails, checks;

static void Check(int ok, int line, const char *what)
{
    checks++;
    if (!ok) {
	fails++;
	printf("FAIL line %d: %s\n", line, what);
    }
}
#define CHECK(c) Check(!!(c), __LINE__, #c)

#define WAIT_FOR(cond) \
    do { int n_; for (n_ = 0; n_ < 500 && !(cond); n_++) TimerSleep(1); \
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

/* the file of DOCUMENT has exactly these bytes */
static int Same(const char *rel, const char *bytes, size_t n)
{
    size_t len = 0;
    char *buf = Get(rel, &len);
    int same = buf && len == n && !memcmp(buf, bytes, n);

    if (buf && !same)
	printf("%s: %lu bytes, %lu expected\n", rel, (unsigned long) len,
	       (unsigned long) n);
    free(buf);
    return same;
}

/* the files of the waste basket (the temporary files of impex) */
static int WasteFiles(void)
{
    char path[300], name[260];
    ghal_dir *dir;
    ghal_fs_info info;
    int n = 0;

    snprintf(path, sizeof(path), "%s%cPRIVDATA%cWASTE", top, sep, sep);
    if (ghal_fs_opendir(path, &dir) != GHAL_OK)
	return -1;
    while (ghal_fs_readdir(dir, name, sizeof(name), &info) == GHAL_OK)
	if (name[0] != '.')
	    n++;
    ghal_fs_closedir(dir);
    return n;
}

static GeodeHandle Find(const char *name)
{
    return GeodeFind(name, GEODE_NAME_SIZE, 0, 0);
}

static GeodeHandle app;
static IOState *st;
static void (*step)(word);
static word baseThreads;

static word Threads(void)
{
    GeodeCore *gc = GeodeCoreOf(app);

    return gc ? gc->GC_threadCount : 0;
}

/* the ImpexThreadInfo of the last operation freed */
static int InfoFreed(void)
{
    HandleEntry *he = HandleEntryPeek(st->IOS_threadInfo);

    return !he || he->HE_type == 0 || he->HE_size != st->IOS_threadInfoSize;
}

/* the impex thread of the last operation gone, and what it had */
static void Done(int line)
{
    WAIT_FOR(Threads() == baseThreads);
    Check(Threads() == baseThreads, line, "the impex thread gone");
    Check(InfoFreed(), line, "the ImpexThreadInfo freed");
    Check(WasteFiles() == 0, line, "the transfer VM file deleted");
}

/* the checks of impexobj that failed since the last call */
static word geodeFailsSeen;

static void GeodeFails(const char *where)
{
    word i;

    for (i = geodeFailsSeen; i < st->IOS_fails && i < 8; i++)
	printf("%s: failed at impexobj.goc line %u\n", where,
	       st->IOS_failLines[i]);
    geodeFailsSeen = st->IOS_fails;
}

/* the standard dialog of the impex thread answered (answer of the
 * step before) */
static void Answer(int line)
{
    word before = st->IOS_answered;
    int n;

    for (n = 0; n < 500 && st->IOS_answered == before; n++) {
	step(IO_STEP_ANSWER);
	if (st->IOS_answered == before)
	    TimerSleep(1);
    }
    Check(st->IOS_answered == before + 1, line, "the box answered");
    printf("box answered: %s\n", st->IOS_dlgText);
}

int main(int argc, char **argv)
{
#define IO_INI "[ui]\r\ngeneric = ui\r\nspecific = motif\r\n" \
	"execOnStartup = impexobj\r\nnoSpooler = true\r\n" \
	"[screen 0]\r\ndriver = hostvid\r\n" \
	"device = Host Display: 640x480\r\n" \
	"[input]\r\nkeyboardOnly = false\r\n"
    static const char ini[] = IO_INI;
    /* the DOS files: lines in CR LF, an umlaut of code page 437, a
     * tab, a page break, DOS's end of file; one with a box drawing
     * character, which GEOS does not have */
    static const char impText[] = "Line one\r\nZ\x84hler\tTab\r\n"
				  "\x0cPage\r\n\x1a";
    static const char badText[] = "abc\xb0" "def\r\n";
    /* the exports: GEOS's sharp s and umlaut in code page 437, its
     * section sign (none there) an underscore, CR LF, CR LF at the
     * end; the text ending in a line end gets no second one */
    static const char exp0[] = "Gr\xe1" "e \x84\r\nx_y\r\n";
    static const char exp2[] = "Two\r\nlines\r\n";
    static char big[300 * 10 + 1];
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    static IOState copy;
    GeodeLoadError e;
    GeodeHandle ui;
    char *slash;
    int i;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "GIXTOP");
    } else
	strcpy(top, "GIXTOP");
    ghal_fs_mkdir(top);
    /* the test ends without a shutdown */
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
	/* (no files of a run before) */
	snprintf(path, sizeof(path), "%s%cDOCUMENT%cEXPTEST.TXT", top, sep,
		 sep);
	remove(path);
	snprintf(path, sizeof(path), "%s%cDOCUMENT%cBIG.TXT", top, sep, sep);
	remove(path);
	snprintf(path, sizeof(path), "%s%cDOCUMENT%cHOLD.TXT", top, sep,
		 sep);
	remove(path);
    }
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/IMPEX", NULL, 0);
    Put("SYSTEM/IMPEX/ascii.geo", ascii_geode, ascii_geode_size);
    Put("SYSTEM/IMPEX/eps.geo", eps_geode, eps_geode_size);
    Put("PRIVDATA", NULL, 0);	/* the clipboard file */
    {
        char clip[300];

        /* no clipboard file of an earlier run: the runs share the
         * top, and what one leaves in it must not reach the next */
        snprintf(clip, sizeof(clip), "%s%cPRIVDATA%cClipboard", top, sep,
                 sep);
        (void) ghal_fs_delete(clip);
    }
    Put("PRIVDATA/WASTE", NULL, 0);	/* the temporary files */
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("DOCUMENT/IMPTEST.TXT", impText, sizeof(impText) - 1);
    Put("DOCUMENT/BAD.TXT", badText, sizeof(badText) - 1);
    Put("DOCUMENT/GONE.TXT", "gone\r\n", 6);
    Put("geos.ini", ini, sizeof(ini) - 1);
    {
	char path[300];
	int n;

	/* (the waste basket empty) */
	for (n = 0; n < 100; n++) {
	    snprintf(path, sizeof(path), "%s%cPRIVDATA%cWASTE%cImpex%02d",
		     top, sep, sep, sep, n);
	    remove(path);
	}
    }
    GeodeRegisterImage("ui", ui_geode, ui_geode_size);
    GeodeRegisterImage("impexobj", impexobj_geode, impexobj_geode_size);
    GeodeRegisterImage("impex", impex_geode, impex_geode_size);
    GeodeRegisterImage("ansic", ansic_geode, ansic_geode_size);
    GeodeRegisterImage("math", math_geode, math_geode_size);
    GeodeRegisterImage("styles", styles_geode, styles_geode_size);
    GeodeRegisterImage("text", text_geode, text_geode_size);
    GeodeRegisterImage("ruler", ruler_geode, ruler_geode_size);
    GeodeRegisterImage("color", color_geode, color_geode_size);
    GeodeRegisterImage("motif", motif_geode, motif_geode_size);
    GeodeRegisterImage("hostvid", hostvid_geode, hostvid_geode_size);

    /* booted: impexobj of execOnStartup up */
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0 && ui == Find("ui      "));
    WAIT_FOR(Find("impexobj"));
    app = Find("impexobj");
    CHECK(app != 0);
    CHECK(Find("impex   ") != 0);
    if (!app)
	return 1;
    st = ProcGetLibraryEntry(app, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(app, 1);
    WAIT_FOR(st->IOS_opened);
    CHECK(st->IOS_attached == 1 && st->IOS_opened == 1);
    TimerSleep(10);
    baseThreads = Threads();
    printf("threads of the application: %u\n", baseThreads);
    CHECK(baseThreads >= 1);

    /* 1. the temporary files and the metafile routines */
    step(1);
    GeodeFails("step 1");
    printf("temporary files %s %s\n", st->IOS_tempName[0],
	   st->IOS_tempName[1]);
    CHECK(WasteFiles() == 0);
    CHECK(!Find("ascii   "));

    /* 2. 3. the format lists */
    step(2);
    TimerSleep(30);
    step(3);
    GeodeFails("step 3");
    printf("formats %u %u, mask \"%s\" \"%s\", name \"%s\"\n",
	   st->IOS_formats[0], st->IOS_formats[1], st->IOS_mask[0],
	   st->IOS_mask[1], st->IOS_defName);
    /* (the libraries only looked at) */
    CHECK(!Find("ascii   ") && !Find("eps     "));
    CHECK(Threads() == baseThreads);

    /* 10. 11. the import */
    step(10);
    WAIT_FOR(st->IOS_completed[0] == 1);
    CHECK(st->IOS_completed[0] == 1);
    Done(__LINE__);
    TimerSleep(5);
    step(11);
    GeodeFails("step 11");
    printf("imported %u: \"", st->IOS_textCount);
    for (i = 0; st->IOS_text[i]; i++)
	printf((unsigned char) st->IOS_text[i] < ' ' ||
	       (unsigned char) st->IOS_text[i] > '~' ? "\\x%02x" : "%c",
	       (unsigned char) st->IOS_text[i]);
    printf("\"\n");
    CHECK(!Find("ascii   "));

    /* 20. to 27. the exports */
    step(20);
    WAIT_FOR(st->IOS_completed[1] == 1);
    Done(__LINE__);
    TimerSleep(5);
    step(21);
    GeodeFails("step 21");
    CHECK(Same("DOCUMENT/EXPTEST.TXT", exp0, sizeof(exp0) - 1));
    for (i = 0; i < 300; i++)
	snprintf(big + i * 10, 11, "line %03d\r\n", i);
    step(22);
    WAIT_FOR(st->IOS_completed[1] == 2);
    Done(__LINE__);
    step(23);
    GeodeFails("step 23");
    CHECK(Same("DOCUMENT/BIG.TXT", big, 3000));
    step(24);
    Answer(__LINE__);
    WAIT_FOR(st->IOS_completed[1] == 3);
    Done(__LINE__);
    step(25);
    GeodeFails("step 25");
    CHECK(Same("DOCUMENT/EXPTEST.TXT", exp2, sizeof(exp2) - 1));
    step(26);
    Answer(__LINE__);
    WAIT_FOR(st->IOS_completed[1] == 4);
    Done(__LINE__);
    step(27);
    GeodeFails("step 27");
    CHECK(Same("DOCUMENT/EXPTEST.TXT", exp2, sizeof(exp2) - 1));

    /* 30. to 38. the errors */
    step(30);
    Answer(__LINE__);
    WAIT_FOR(st->IOS_completed[0] == 2);
    Done(__LINE__);
    TimerSleep(5);
    step(31);
    GeodeFails("step 31");
    step(32);
    Answer(__LINE__);
    WAIT_FOR(st->IOS_completed[0] == 3);
    Done(__LINE__);
    step(33);
    GeodeFails("step 33");
    step(34);
    Answer(__LINE__);
    WAIT_FOR(st->IOS_completed[1] == 5);
    Done(__LINE__);
    step(35);
    GeodeFails("step 35");
    step(36);
    Answer(__LINE__);
    step(37);
    GeodeFails("step 37");
    TimerSleep(10);
    step(38);
    GeodeFails("step 38");
    CHECK(!Find("ascii   "));

    /* 50. to 53. the map controller: the application's fields, two
     * mapped, one mapped twice (its box answered), the map taken */
    step(50);
    TimerSleep(20);
    step(51);
    GeodeFails("step 51");
    TimerSleep(20);
    step(52);
    GeodeFails("step 52");
    Answer(__LINE__);
    TimerSleep(10);
    step(53);
    GeodeFails("step 53");
    printf("map: items %u %u %u, \"%s\", data %u %u %u-%u %u-%u\n",
	   st->IOS_mapItems[0], st->IOS_mapItems[1], st->IOS_mapItems[2],
	   st->IOS_mapMoniker, st->IOS_mapData[0], st->IOS_mapData[1],
	   st->IOS_mapData[2], st->IOS_mapData[3], st->IOS_mapData[4],
	   st->IOS_mapData[5]);

    /* 40. an export left waiting by the application: the application
     * goes (the UI detached), the impex thread with it */
    step(40);
    WAIT_FOR(st->IOS_exports == 4);
    CHECK(st->IOS_exports == 4);
    CHECK(Threads() == baseThreads + 1);
    CHECK(Find("ascii   ") != 0);

    printf("geode checks: %u, failed %u (first at impexobj.goc line %u)\n",
	   st->IOS_checks, st->IOS_fails, st->IOS_failLine);
    for (i = 0; i < st->IOS_fails && i < 8; i++)
	printf("  failed: impexobj.goc line %u\n", st->IOS_failLines[i]);
    CHECK(st->IOS_checks >= 80 && !st->IOS_fails);

    /* the counters into a copy of the test's own: the application
     * goes */
    ((void (*)(IOState *)) ProcGetLibraryEntry(app, 4))(&copy);
    st = &copy;
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(ui, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("impexobj") && !Find("ui      "));
    CHECK(!Find("impexobj"));
    CHECK(!Find("ui      ") && !Find("motif   "));
    CHECK(!Find("impex   ") && !Find("ascii   "));
    /* the thread told by the export controller, its ack waited for */
    printf("export acks %u (of the detach %u), completed %u\n",
	   copy.IOS_acks[1], copy.IOS_detachAcks[1], copy.IOS_completed[1]);
    CHECK(copy.IOS_detachAcks[1] == 1);
    CHECK(copy.IOS_completed[1] == 6);
    CHECK(WasteFiles() == 0);

    printf("host checks: %d\n", checks);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
