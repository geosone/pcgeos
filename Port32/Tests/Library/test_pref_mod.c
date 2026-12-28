/*
 * test_pref_mod.c -- the preference modules video, mouse, lights out,
 * computer and background (Library/Pref/Prefvid, Prefmous, Preflo,
 * Prefcomp, Prefbg; Port32/ABI.md 13cl).  Booted with the Motif
 * specific UI on the host video driver, "[ui] execOnStartup =
 * pfmbtest" (Geode/pfmbtest.goc), which loads the module given as the
 * argument from SYSTEM/PREF as PrefMgr does and works its dialog.  The
 * ini file is the test tree's own (PFMTOP); no host setting is touched:
 * the parallel port is a file of the tree, the serial ports have no
 * device, the video and mouse drivers are only listed.
 *
 *	test_pref_mod <module>		(prefcomp, prefvid, ...)
 *
 * PREFMOD_SHOT=<file with %d>: the screen (640x480) as a PPM with the
 * dialog up (step 2).
 */
#define _GNU_SOURCE		/* (setenv) */
#include "kernelC.h"
#include <initfile.h>
#include <system.h>
#include <sysstats.h>
#include "ghal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PM_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(config) X(pfmbtest) X(ansic) X(math)
#define PM_FILES(X) \
    X(stream) X(serial) X(parallel) X(prefcomp) X(prefvid) X(prefmous) \
    X(prefbg) X(preflo) X(saver) X(svtest) X(sand) X(sandpref) X(hostmse) \
    X(msser) X(prefsndn) X(sound) X(prefbrow) X(prefint) X(prefpag) X(hprefcn) X(preflvl) X(prefuic) \
    X(prefsock) X(netutils) X(loopback) X(tcpip) X(socket) X(accpnt) X(resolver) \
    X(prefpm) X(hostpwr) X(nopower) X(prefappl) X(preflang) X(preflink) X(preflf) X(prefspui) X(tweakui)
#define PM_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
PM_EMBEDDED(PM_DECL)
PM_FILES(PM_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as pfmbtest.goc */
typedef struct {
    GeodeHandle	PMS_process;
    word	PMS_attached;
    word	PMS_checks, PMS_fails, PMS_failLine;
    word	PMS_failLines[32];
    word	PMS_vals[16];
    char	PMS_text[64];
    char	PMS_module[16];
} PFMState;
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

/* the files of an earlier run gone from a directory of the top */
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

/* the geodes still loaded (a geode that does not go) */
static Boolean _pascal ListOne(GeodeHandle gh, void *data)
{
    char n[GEODE_NAME_SIZE + 1];

    (void) data;
    memset(n, 0, sizeof(n));
    GeodeGetInfo(gh, GGIT_PERM_NAME_ONLY, n);
    printf(" %s", n);
    return FALSE;
}

static void ListGeodes(void)
{
    printf("still loaded:");
    (void) GeodeForEach(0, ListOne, NULL);
    printf("\n");
}

static void Shot(int step)
{
    const char *f = getenv("PREFMOD_SHOT");
    char name[400];
    FILE *o;
    int x, y, w = 640, h = 480;

    if (!f)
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

int main(int argc, char **argv)
{
    static const char ini0[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = pfmbtest\r\n"
	"[screen 0]\r\ndriver = hostvid\r\n"
	"device = Host Display: 640x480\r\n"
	"[input]\r\nkeyboardOnly = false\r\n"
	"[uiFeatures]\r\nexpressOptions = 4041\r\n"
	"launchModel = 2\r\nlaunchLevel = 3\r\nwindowOptions = 2048\r\n"
	"helpOptions = 0\r\n"
	"[motif options]\r\ntaskBarEnabled = false\r\n";
    char ini[2048], mod[16];
    GeodeLoadError e;
    char *slash;
    GeodeHandle app;
    PFMState *st;
    void (*step)(word);
    int i;
    const char *m = argc > 1 ? argv[1] : "prefcomp";

    setvbuf(stdout, NULL, _IONBF, 0);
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
	strcpy(slash + 1, "PFMTOP");
    } else
	strcpy(top, "PFMTOP");
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
    }
    snprintf(mod, sizeof(mod), "%.8s.geo", m);
    /* the ini file: the parallel port LPT1 a file of the tree */
    snprintf(ini, sizeof(ini), "%s[parallel]\r\ndevice1 = %s%clpt1.prn\r\n%s",
	     ini0, top, sep,
	     /* the power module: the host power driver loaded at boot */
	     !strcmp(m, "prefpm") ? "[system]\r\npower = Host Power Management Driver\r\n" :
	     /* the language module: three languages, the first in use */
	     !strcmp(m, "preflang") ?
	     "[system]\r\nsystemLanguage = English\r\navailableSystemLanguages = {\r\nEnglish\r\nDeutsch\r\nFrancais\r\n}\r\n" : "");
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/PREF", NULL, 0);
    ClearDir("SYSTEM/PREF");
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/VIDEO/hostvid.geo", hostvid_geode, hostvid_geode_size);
    Put("SYSTEM/MOUSE", NULL, 0);
    Put("SYSTEM/SOCKET", NULL, 0);
    Put("SYSTEM/POWER", NULL, 0);
    if (!strcmp(m, "prefspui")) {
	/* the demo .ini files of the standard list and of the four lists
	 * of the advanced dialog (the files of an earlier run gone) */
	static const char *const dirs[] = { "INI", "CINI", "CINI/METAPHOR",
	    "CINI/INPUT", "CINI/USRLEVEL", "CINI/FORMFACT" };
	unsigned d;

	for (d = 0; d < sizeof(dirs) / sizeof(dirs[0]); d++) {
	    Put(dirs[d], NULL, 0);
	    ClearDir(dirs[d]);
	}
#define PUTS(rel, s) Put(rel, s, (unsigned long) strlen(s))
	PUTS("INI/demo1.ini", "[demo]\r\nlabel = Alpha Demo\r\n"
	     "descriptionText = The alpha description\r\n");
	PUTS("INI/demo2.ini", "[demo]\r\nlabel = Beta Demo\r\n");
	PUTS("INI/nolabel.ini", "[other]\r\nx = 1\r\n");
	PUTS("INI/notini.txt", "[demo]\r\nlabel = Not An Ini\r\n");
	PUTS("CINI/METAPHOR/m1.ini", "[demo]\r\nlabel = Meta One\r\n"
	     "[metaphor]\r\nMeta One = 1\r\n");
	PUTS("CINI/METAPHOR/m2.ini", "[demo]\r\nlabel = Meta Two\r\n"
	     "[metaphor]\r\nMeta Two = 1\r\n");
	PUTS("CINI/INPUT/i1.ini", "[demo]\r\nlabel = Input A\r\n"
	     "[input]\r\nInput One = 1\r\n");
	PUTS("CINI/USRLEVEL/u1.ini", "[demo]\r\nlabel = Level A\r\n"
	     "[level]\r\nLevel One = 1\r\n");
	PUTS("CINI/FORMFACT/f1.ini", "[demo]\r\nlabel = Form A\r\n"
	     "[form]\r\nForm One = 1\r\n");
#undef PUTS
    }
    if (!strcmp(m, "tweakui")) {
	/* the consumer UI's link (DESKTOP of the top directory), which
	 * going back to Motif deletes (not on DOS: 8.3 names) */
	Put("DESKTOP", NULL, 0);
	ClearDir("DESKTOP");
#ifndef GEOS_HOST_DOS32
	Put("DESKTOP/NewDeal Easy Desktop", "link", 4);
#endif
    }
    if (!strcmp(m, "prefappl")) {
	ClearDir("WORLD");
	Put("SYSTEM/DISTAPPL", NULL, 0);
	Put("SYSTEM/DISTAPPL/pfmbtest.geo", pfmbtest_geode,
	    pfmbtest_geode_size);
    }
    Put("SYSTEM/SAVERS", NULL, 0);
#define PM_PUT(n) Put(!strncmp(#n, "pref", 4) || !strcmp(#n, "hprefcn") || !strcmp(#n, "tweakui") ? \
		      "SYSTEM/PREF/" #n ".geo" : \
		      !strcmp(#n, "loopback") || !strcmp(#n, "tcpip") ? "SYSTEM/SOCKET/" #n ".geo" : \
		      !strcmp(#n, "hostpwr") || !strcmp(#n, "nopower") ? \
		      "SYSTEM/POWER/" #n ".geo" : \
		      !strcmp(#n, "hostmse") || !strcmp(#n, "msser") ? \
		      "SYSTEM/MOUSE/" #n ".geo" : \
		      !strcmp(#n, "svtest") || !strncmp(#n, "sand", 4) ? \
		      "SYSTEM/SAVERS/" #n ".geo" : \
		      "SYSTEM/" #n ".geo", n##_geode, n##_geode_size);
    PM_FILES(PM_PUT)
    Put("PRIVDATA", NULL, 0);
    if (!strcmp(m, "tweakui"))
	ClearDir("PRIVDATA");	/* (the schemes file of an earlier run) */
    Put("PRIVDATA/PREF", NULL, 0);
    ClearDir("PRIVDATA/PREF");
    Put("PRIVDATA/STATE", NULL, 0);
    ClearDir("PRIVDATA/STATE");
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("geos.ini", ini, strlen(ini));
#define PM_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    PM_EMBEDDED(PM_REG)
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    WAIT_FOR(Find("pfmbtest"));
    app = Find("pfmbtest");
    CHECK(app != 0);
    if (!app) {
	GeodeLoad("pfmbtest", GA_PROCESS, 0, 0, 0, &e);
	printf("pfmbtest not up: GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(app, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(app, 1);
    WAIT_FOR(st->PMS_attached);
    strcpy(st->PMS_module, mod);
#define POLL(s, cond) \
    do { step(s); for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->PMS_vals[i])

    /* 1. the module loaded, its dialog brought up */
    step(1);
    printf("%s: loaded %u (error %u), features %#x, monikers %u, token "
	   "\"%s\"\n", mod, V(0), V(1), V(2), V(3), st->PMS_text);
    CHECK(V(0));
    if (!V(0))
	return 1;
    /* 2. on the screen */
    POLL(2, V(0));
    printf("up: dialog realized %u\n", V(0));
    CHECK(V(0));
    Shot(2);

    if (!strcmp(m, "prefcomp")) {
	step(11);
	printf("load: LPT1 level %u enabled %u, LPT2 enabled %u, memory %u, "
	       "COM1 \"%s\"\n", V(0), V(1), V(2), V(3), st->PMS_text);
	step(12);
	printf("COM2 stepped, reset: \"%s\" (changed %u, then %u)\n",
	       st->PMS_text, V(0), V(1));
#ifndef GEOS_HOST_DOS32
	/* (not on DOS: no LPT1 there, and the driver's refusal of the
	 * level is the module's modal error box) */
	step(13);
	printf("LPT1 to 5, applied: ini port1 %u, loaded again %u\n",
	       V(0), V(1));
#endif
    }
    if (!strcmp(m, "prefvid")) {
	step(21);
	printf("load: %u devices, selected %u \"%s\"\n", V(0), V(1),
	       st->PMS_text);
	step(22);
	printf("no device in the ini file: selected %u \"%s\"\n", V(0),
	       st->PMS_text);
    }
    if (!strcmp(m, "prefmous")) {
	step(31);
	printf("load: double-click time %u\n", V(0));
	step(32);
	printf("fast: input manager %u, applied: ini %u\n", V(0), V(1));
	step(33);
	printf("medium, reset: selected %u, input manager %u\n", V(0),
	       V(1));
	step(34);
	printf("mouse list: %u entries, Host Pointer %u, Microsoft Serial %u\n",
	       V(0), V(1), V(2));
    }
    if (!strcmp(m, "prefbg")) {
	step(41);
	printf("load: background %u, attribute %u\n", V(0), V(1));
	step(42);
	printf("centered, applied: backgroundattr \"%s\", no background "
	       "%u\n", st->PMS_text, V(0));
    }

    if (!strcmp(m, "hprefcn")) {
	step(61);
	printf("load: %u drive items of %u drives, baud %u, port %u, COM1 \"%s\"\n",
	       V(0), V(1), V(2), V(3), st->PMS_text);
	step(62);
	printf("applied: ini name \"%s\", baudRate %u, drives written %u\n",
	       st->PMS_text, V(0), V(1));
    }
    if (!strcmp(m, "preflvl")) {
	step(71);
	printf("load: replace box ticked %u\n", V(0));
	step(72);
	printf("applied without the tick: features of lvltestA stay %u\n",
	       V(0));
	step(73);
	printf("ticked, applied: lvltestA features gone %u, lvltestB gone "
	       "%u, lvltestC stays %u\n", V(0), V(1), V(2));
    }
    if (!strcmp(m, "prefuic")) {
	step(81);
	printf("load: area %u, no color in the ini file %u\n", V(0), V(1));
	step(82);
	printf("Cyan, applied: title bars %u, dark %u, light %u, file "
	       "folders not written %u\n", V(0), V(1), V(2), V(3));
	step(83);
	printf("NewUI + NewDesk, applied: specific %u, launcher %u, no "
	       "environment app %u, state files once %u, modified %u, selection %u\n",
	       V(0), V(1), V(2), V(3), V(5), V(6));
    }
    if (!strcmp(m, "preflo")) {
	step(51);
	printf("load: screen saving %u, %u savers listed, selected %u, "
	       "\"%s\" minutes, password settable %u, network password "
	       "%u\n", V(0), V(1), V(2), st->PMS_text, V(3), V(4));
	step(52);
	printf("saver 1, 5 minutes, applied: specific \"%s\", ini timeout "
	       "%u, input manager %u, no enabled key %u\n", st->PMS_text,
	       V(0), V(1), V(2));
	step(53);
	printf("password: confirm disabled %u, enabled after typing %u, "
	       "saved %u bytes, encrypted as the library does %u\n", V(0),
	       V(1), V(2), V(3));
	step(54);
	printf("Sand: options usable %u, named \"Sand Options\" %u, the "
	       "test's saver none %u\n", V(0), V(2), V(1));
    }

    if (!strcmp(m, "prefsock")) {
	step(91);
	printf("load: %u socket drivers listed, none chosen %u, Edit not "
	       "enabled %u\n", V(0), V(1), V(2));
	step(92);
	printf("driver chosen: Edit enabled %u\n", V(0));
	step(93);
	POLL(94, V(0));
	printf("Edit: edit dialog up %u, category is the driver's %u, "
	       "driver loaded %u, controller added (7 children, up) %u, "
	       "no option of the module %u, title the driver's name %u\n", V(0), V(1), V(3), V(4), V(5), V(6));
	step(95);
	printf("edit dialog dismissed: closed %u, controller taken out %u\n",
	       V(0), V(1));
	step(97);
	POLL(98, V(0));
	printf("TCP/IP driver: edit dialog up %u, category the driver's %u, no "
	       "controller (6 children) %u, its four options usable %u, the "
	       "others not %u, driver loaded %u\n", V(0), V(1), V(2),
	       V(3), V(4), V(5));
	step(96);
	printf("dialog dismissed: driver unloaded %u\n", V(0));
    }
    if (!strcmp(m, "prefpm")) {
	step(101);
	printf("load: default power driver %u, %u entries in the list\n",
	       V(0), V(1));
	POLL(102, V(0));
	printf("status: source text set %u, the driver's %u, battery level the "
	       "driver's %u (percentage known %u)\n", V(0), V(1), V(2), V(3));
	step(103);
	step(104);
	printf("Driver Info: up %u, driver name %u, protocol %u, release %u, "
	       "status booleans %u, enabled by what it supports %u\n", V(0),
	       V(1), V(2), V(3), V(4), V(5));
	step(105);
	printf("pre-apply: none %u, driver 1 %u, driver 2 %u, not left "
	       "loaded %u\n", V(0), V(1), V(2), V(3));
    }
    if (!strcmp(m, "prefappl")) {
	step(111);
	printf("load: %u disabled, %u enabled applications, Add enabled %u, "
	       "Remove not %u\n", V(0), V(1), V(2), V(3));
	step(112);
	step(113);
	printf("Add: %u disabled, %u enabled, Add not enabled %u, Remove "
	       "enabled %u\n", V(0), V(1), V(2), V(3));
	step(114);
	step(115);
	printf("Remove: %u disabled, %u enabled\n", V(0), V(1));
    }
    if (!strcmp(m, "preflang")) {
	step(121);
	printf("load: %u languages, %u selected, second is \"Deutsch\" %u \n",
	       V(0), V(1), V(2));
	step(122);
	printf("apply: modified %u, [system] systemLanguage = \"Deutsch\" %u\n", V(0),
	       V(1));
    }
    if (!strcmp(m, "preflink")) {
	step(141);
	printf("load: %u drive items of %u drives, baud %u, port %u, "
	       "connected %u\n", V(0), V(1), V(2), V(3), V(4));
	step(142);
	printf("applied: ini name \"%s\", baudRate %u, port %u, drives "
	       "written %u\n", st->PMS_text, V(0), V(1), V(2));
    }
    if (!strcmp(m, "preflf")) {
	step(151);
	printf("load: autosave %u minutes, system size %u, editable size %u, "
	       "same ticked %u\n", V(0), V(1), V(2), V(3));
	step(152);
	printf("large, 7 minutes, applied: editable followed %u, [ui] fontsize "
	       "%u, [system] fontsize %u, editableTextFontsize %u, font berkeley "
	       "%u, autosaveTime %u s, state files deleted %u, overstrike %u\n",
	       V(0), V(1), V(2), V(3), V(4), V(5), V(6), V(7));
	step(153);
	printf("not the same: system stays %u; ticked again: editable %u\n",
	       V(0), V(1));
    }
    if (!strcmp(m, "prefspui")) {
	step(161);
	printf("load: %u demos (the one without a label is not), Alpha and "
	       "Beta labelled %u %u, %u metaphors\n", V(0), V(1), V(2), V(3));
	step(162);
	printf("Alpha: description %u, [paths] ini INI\\demo1.ini %u, "
	       "oldDefaultLauncher %u\n", V(0), V(1), V(2));
	step(163);
	printf("Beta: default description %u\n", V(0));
	step(164);
	printf("saved [demo] standardDemo %u, reloaded selection %u\n", V(0),
	       V(1));
	step(165);
	printf("advanced: CINI.INI of %u bytes, the four files in order %u, "
	       "[paths] ini CINI.INI %u\n", V(0), V(1), V(2));
    }
    if (!strcmp(m, "tweakui")) {
	step(171);
	printf("load: section %u, appearance usable %u, express usable %u, "
	       "express options %#x, small icons enabled %u, size %u, area "
	       "%u, %u schemes\n", V(0), V(1), V(2), V(3), V(4), V(5), V(6),
	       V(7));
	step(172);
	printf("express menu: usable %u, appearance %u, apps %u; back: "
	       "appearance %u, express %u\n", V(0), V(1), V(2), V(3), V(4));
	step(173);
	printf("Cyan, post-applied: title bars %u, gradient %u, dark %u, "
	       "light %u, rest not written %u, area %u\n", V(0), V(1), V(2),
	       V(3), V(4), V(5));
	step(174);
	printf("Sedona (a gradient), post-applied: title bars %u, gradient "
	       "%u, selection %u\n", V(0), V(1), V(2));
	step(175);
	printf("Motif, applied: specific %u, launcher %u, no environment "
	       "app %u, state files once %u, link gone %u (was there %u), "
	       "accelerators %u, reset after crash %u\n", V(0), V(1), V(2),
	       V(3), V(4), V(7), V(5), V(6));
	step(176);
	printf("Easy Desktop, applied: specific %u, launcher %u, advanced "
	       "launcher %u, environment app %u\n", V(0), V(1), V(2), V(3));
	step(177);
	printf("advanced options: reset %u, no reset box %u, reboot %u, no "
	       "confirm %u, no help editor %u, document options %u, no "
	       "accelerators %u\n", V(0), V(1), V(2), V(3), V(4), V(5), V(6));
	step(178);
	printf("editable text size 14: list followed %u, reboot info %u, "
	       "ini %u, menus %u, folders %u, reset: reboot info %u, size "
	       "%u\n", V(0), V(1), V(2), V(3), V(4), V(5), V(6));
	step(179);
	printf("schemes file: before %u, after Save %u\n", V(0), V(1));
    }
    /* 3. closed */
    step(3);
    printf("closed: realized %u\n", V(0));
    CHECK(!V(0));

    printf("geode checks: %u, failed %u (first at pfmbtest.goc line %u)\n",
	   st->PMS_checks, st->PMS_fails, st->PMS_failLine);
    for (i = 0; i < st->PMS_fails && i < 32; i++)
	printf("  failed: pfmbtest.goc line %u\n", st->PMS_failLines[i]);
    CHECK(!st->PMS_fails);

    /* 90. quit: the application goes, the UI after it */
    step(90);
    WAIT_FOR(!Find("pfmbtest"));
    CHECK(!Find("pfmbtest"));
    WAIT_FOR(!Find("ui      "));
    if (Find("ui      "))
	ListGeodes();
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
