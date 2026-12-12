/*
 * test_parentc.c -- the parental control library (Library/ParentC,
 * parentc.geo) and the KidGuard module of Preferences
 * (Library/Pref/PrefPntC, prefpntc.geo); Port32/ABI.md 13cp.  Booted
 * with the Motif specific UI on the host video driver, "[ui]
 * execOnStartup = pctest" (Geode/pctest.goc), which works the library
 * or brings the module up as PrefMgr does.  The ini file is the test
 * tree's own (PCTOP); no host setting is touched.
 *
 *	test_parentc lib	the routines (access flags, the web site
 *				file with the ini file's fixed sites, the
 *				notifications) and the dialogs: Set
 *				Password, Enter Password, the password
 *				check, the web site list
 *	test_parentc prefpntc	the module: KidGuard on (Set Password),
 *				the access levels changed, the password
 *				check, off (Enter Password), cancelled
 *
 * The library's dialogs run in UserDoDialog on pctest's UI thread; this
 * thread answers them through pctest's PCFind, PCSetText, PCTrigger,
 * PCSelect and PCCommand.
 *
 * PARENTC_SHOT=<file with %d>: the screen (640x480) as a PPM with the
 * module's dialog up (2), the levels box up (33).
 */
#define _GNU_SOURCE		/* (setenv) */
#include "kernelC.h"
#include <initfile.h>
#include <system.h>
#include "ghal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PC_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(config) X(parentc) X(pctest) X(ansic) X(math)
#define PC_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
PC_EMBEDDED(PC_DECL)
PC_DECL(prefpntc)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as pctest.goc */
typedef struct {
    GeodeHandle	PCS_process;
    word	PCS_attached;
    word	PCS_checks, PCS_fails, PCS_failLine;
    word	PCS_failLines[32];
    word	PCS_vals[16];
    char	PCS_text[96];
    char	PCS_module[16];
    word	PCS_asked;
    word	PCS_response;
    word	PCS_notified[2];
    word	PCS_lastNotify[2];
    char	PCS_master[12];
} PCState;

/* InteractionCommand */
#define IC_DISMISS	1
#define IC_OK		5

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

static void Shot(int step)
{
    const char *f = getenv("PARENTC_SHOT");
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

/* pctest's entries (pctest.gp) */
static PCState *st;
static void (*step)(word);
static optr (*pcFind)(const char *);
static optr (*pcChild)(optr, word);
static void (*pcSetText)(optr, const char *);
static Boolean (*pcTrigger)(optr, const char *);
static word (*pcSelect)(optr, word);
static word (*pcCount)(optr);
static void (*pcGetText)(optr, char *, word);
static void (*pcCommand)(optr, word);

#define V(i)	(st->PCS_vals[i])

/* a dialog of the library on the screen (waited for) */
static optr Dialog(const char *moniker)
{
    optr d = 0;
    int i;

    for (i = 0; i < 500 && !(d = pcFind(moniker)); i++)
	TimerSleep(1);
    if (!d)
	printf("no dialog \"%s\"\n", moniker);
    CHECK(d != 0);
    return d;
}

/* the dialog gone */
static void Gone(const char *moniker)
{
    WAIT_FOR(!pcFind(moniker));
    CHECK(!pcFind(moniker));
}

/* Set Password: the two texts, then the button */
static void SetPassword(optr d, const char *p1, const char *p2)
{
    pcSetText(pcChild(d, 1), p1);
    pcSetText(pcChild(d, 3), p2);
    CHECK(pcTrigger(d, "Set Password"));
}

/* the "Invalid"/"Inconsistent" box of a dialog answered */
static void Box(const char *moniker)
{
    optr b = Dialog(moniker);

    if (b)
	pcCommand(b, IC_OK);
    Gone(moniker);
}

static void Lib(void)
{
    optr d, add, mod;
    word asked = 0;
    char title[2][96], t[64];
    int i;

    /* the routines */
    step(11);
    printf("open: flags %#x, %u URLs, kids at %u (%u), www at %u (%u)\n",
	   V(0), V(1), V(3), V(2), V(5), V(4));
    step(12);
    printf("news stored %u, again %u, at %u; m %u at %u, aaa %u at %u, "
	   "zzz %u at %u; deleted: %u, %u, kids back %u; closed %u, "
	   "open %u\n", V(0), V(1), V(3), V(4), V(5), V(6), V(7), V(8),
	   V(9), V(10), V(11), V(12), V(13), V(14));
    step(13);
    printf("flags set: %#x, ini %u; limited alone: %#x\n", V(0), V(1),
	   V(4));

    /* Set Password: the two differ ("Inconsistent"), then "secret" */
    step(14);
    printf("notified %u times, last %#x\n", V(0), V(1));
    d = Dialog("Set Password");
    if (!d)
	return;
    SetPassword(d, "secret", "other");
    Box("Inconsistent Passwords!");
    d = Dialog("Set Password");
    SetPassword(d, "secret", "secret");
    WAIT_FOR(st->PCS_asked > asked);
    asked = st->PCS_asked;
    step(15);
    printf("Set Password: response %u, ini hash \"%s\" right %u, TURN %u, "
	   "on %u\n", V(0), st->PCS_text, V(1), V(2), V(3));

    /* Enter Password: wrong ("Invalid"), then the master code */
    step(16);
    d = Dialog("Enter Password");
    if (!d)
	return;
    pcSetText(pcChild(d, 1), "wrong");
    CHECK(pcTrigger(d, "OK"));
    Box("Invalid Password!");
    d = Dialog("Enter Password");
    pcSetText(pcChild(d, 1), st->PCS_master);
    CHECK(pcTrigger(d, "OK"));
    WAIT_FOR(st->PCS_asked > asked);
    asked = st->PCS_asked;
    step(17);
    printf("Enter Password (master code \"%s\"): response %u, TURN %u, "
	   "on %u\n", st->PCS_master, V(0), V(1), V(2));

    /* the check for email: the password; for the web: cancelled */
    for (i = 0; i < 2; i++) {
	step(i ? 20 : 18);
	d = Dialog("KidGuard");
	if (!d)
	    return;
	pcGetText(pcChild(pcChild(d, 0), 1), title[i], sizeof(title[i]));
	if (i)
	    pcCommand(d, IC_DISMISS);
	else {
	    pcSetText(pcChild(d, 1), "secret");
	    pcCommand(d, IC_OK);
	}
	WAIT_FOR(st->PCS_asked > asked);
	asked = st->PCS_asked;
	step(i ? 21 : 19);
	printf("check (%s): \"%s\", response %u\n", i ? "web" : "email",
	       title[i], V(0));
	CHECK(V(0) == (i ? IC_DISMISS : IC_OK));
    }
    CHECK(title[0][0] && strcmp(title[0], title[1]));

    /* the web sites: a and b added, a deleted, b changed to c */
    step(22);
    d = Dialog("Permissible World Wide Web Sites");
    if (!d)
	return;
    printf("web sites: %u; kids selected: %#x, news: %#x\n", pcCount(d),
	   pcSelect(d, 0), pcSelect(d, 1));
    CHECK(pcCount(d) == 3);
    CHECK(pcSelect(d, 0) == 0 && pcSelect(d, 1) == 3);
    CHECK(pcTrigger(d, "Add..."));
    add = Dialog("Add Permissible Web Site");
    pcSetText(pcChild(add, 1), "a.example.com, b.example.com");
    CHECK(pcTrigger(add, "Add"));
    WAIT_FOR(pcCount(d) == 5);
    printf("added: %u\n", pcCount(d));
    CHECK(pcCount(d) == 5);
    CHECK(pcSelect(d, 0) == 3);
    CHECK(pcTrigger(d, "Delete"));
    WAIT_FOR(pcCount(d) == 4);
    printf("deleted: %u\n", pcCount(d));
    CHECK(pcCount(d) == 4);
    CHECK(pcSelect(d, 0) == 3);
    CHECK(pcTrigger(d, "Modify..."));
    mod = Dialog("Modify Entry");
    t[0] = 0;
    pcGetText(pcChild(mod, 0), t, sizeof(t));
    printf("modify: \"%s\"\n", t);
    CHECK(!strcmp(t, "b.example.com"));
    pcSetText(pcChild(mod, 0), "c.example.com");
    CHECK(pcTrigger(mod, "Change"));
    WAIT_FOR(st->PCS_notified[1] == 3);
    printf("changed: notified %u\n", st->PCS_notified[1]);
    CHECK(pcTrigger(d, "Done"));
    WAIT_FOR(st->PCS_asked > asked);
    step(23);
    printf("web sites done: response %u, %u URLs, a %u b %u c %u, "
	   "notified %u (last %u)\n", V(0), V(1), V(2), V(3), V(4), V(5),
	   V(6));
}

static void Module(void)
{
    optr d;

    step(31);
    printf("off: switch %u, Change enabled %u, levels %s\n", V(0), V(1),
	   st->PCS_text);
    /* on: Set Password */
    step(32);
    d = Dialog("Set Password");
    if (!d)
	return;
    SetPassword(d, "secret", "secret");
    Gone("Set Password");
    step(33);
    printf("on: TURN %u, levels box %u, Change enabled %u, web %u email "
	   "%u chat %u, Edit List %u\n", V(0), V(1), V(2), V(3), V(4), V(5),
	   V(6));
    Shot(33);
    step(34);
    printf("web Limited (Edit List %u), email Full, Done: flags %#x, box "
	   "%u, levels %s\n", V(0), V(1), V(2), st->PCS_text);
    /* Change Internet Access Levels: the password check */
    step(35);
    d = Dialog("KidGuard");
    if (!d)
	return;
    pcSetText(pcChild(d, 1), "secret");
    pcCommand(d, IC_OK);
    Gone("KidGuard");
    step(36);
    printf("checked: box %u, web %u, Edit List %u; None: Edit List %u; "
	   "flags %#x, levels %s\n", V(0), V(1), V(2), V(3), V(4),
	   st->PCS_text);
    /* off: Enter Password */
    step(37);
    d = Dialog("Enter Password");
    if (!d)
	return;
    pcSetText(pcChild(d, 1), "secret");
    CHECK(pcTrigger(d, "OK"));
    Gone("Enter Password");
    step(38);
    printf("off: TURN %u, flags %#x, Change enabled %u, switch %u, "
	   "levels %s\n", V(0), V(1), V(2), V(3), st->PCS_text);
    /* on, cancelled */
    step(39);
    d = Dialog("Set Password");
    if (!d)
	return;
    CHECK(pcTrigger(d, "Cancel"));
    Gone("Set Password");
    step(40);
    printf("cancelled: switch %u, TURN %u\n", V(0), V(1));
}

int main(int argc, char **argv)
{
    static const char ini0[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = pctest\r\n"
	"[screen 0]\r\ndriver = hostvid\r\n"
	"device = Host Display: 640x480\r\n"
	"[input]\r\nkeyboardOnly = false\r\n"
	"[uiFeatures]\r\nexpressOptions = 4041\r\n"
	"launchModel = 2\r\nlaunchLevel = 3\r\nwindowOptions = 2048\r\n"
	"helpOptions = 0\r\n"
	"[motif options]\r\ntaskBarEnabled = false\r\n";
    char ini[2048];
    GeodeLoadError e;
    char *slash;
    GeodeHandle app;
    int i, lib;
    const char *m = argc > 1 ? argv[1] : "lib";

    setvbuf(stdout, NULL, _IONBF, 0);
#ifdef __linux__
    setenv("GEOS_DISPLAY", "window", 1);
#endif
    lib = strcmp(m, "prefpntc") != 0;
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "PCTOP");
    } else
	strcpy(top, "PCTOP");
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
    }
    /* the ini file: the fixed web sites (lib); email and chat blocked,
     * KidGuard off, no password (prefpntc) */
    snprintf(ini, sizeof(ini), "%s[PCtrl]\r\n%s", ini0,
	     lib ? "FS = www.geoworks.com kids.example.org\r\n"
		 : "EML = true\r\nCHT = true\r\nTURN = false\r\n");
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/PREF", NULL, 0);
    ClearDir("SYSTEM/PREF");
    Put("SYSTEM/PREF/prefpntc.geo", prefpntc_geode, prefpntc_geode_size);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/VIDEO/hostvid.geo", hostvid_geode, hostvid_geode_size);
    Put("SYSTEM/MOUSE", NULL, 0);
    Put("PRIVDATA", NULL, 0);
    ClearDir("PRIVDATA");
    Put("PRIVDATA/STATE", NULL, 0);
    ClearDir("PRIVDATA/STATE");
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("geos.ini", ini, strlen(ini));
#define PC_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    PC_EMBEDDED(PC_REG)
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    WAIT_FOR(Find("pctest  "));
    app = Find("pctest  ");
    CHECK(app != 0);
    if (!app) {
	GeodeLoad("pctest", GA_PROCESS, 0, 0, 0, &e);
	printf("pctest not up: GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(app, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(app, 1);
    pcFind = (optr (*)(const char *)) ProcGetLibraryEntry(app, 2);
    pcChild = (optr (*)(optr, word)) ProcGetLibraryEntry(app, 3);
    pcSetText = (void (*)(optr, const char *)) ProcGetLibraryEntry(app, 4);
    pcTrigger = (Boolean (*)(optr, const char *)) ProcGetLibraryEntry(app,
									 5);
    pcSelect = (word (*)(optr, word)) ProcGetLibraryEntry(app, 6);
    pcCount = (word (*)(optr)) ProcGetLibraryEntry(app, 7);
    pcGetText = (void (*)(optr, char *, word)) ProcGetLibraryEntry(app, 8);
    pcCommand = (void (*)(optr, word)) ProcGetLibraryEntry(app, 9);
    WAIT_FOR(st->PCS_attached);
    if (!lib) {
	strcpy(st->PCS_module, "prefpntc.geo");
	/* 1. the module loaded, its dialog brought up */
	step(1);
	printf("prefpntc.geo: loaded %u (error %u), features %#x, "
	       "monikers %u, token \"%s\"\n", V(0), V(1), V(2), V(3),
	       st->PCS_text);
	CHECK(V(0) && V(3) && !strcmp(st->PCS_text, "PPGD"));
	if (!V(0))
	    return 1;
	/* 2. on the screen */
	for (i = 0, step(2); i < 200 && !V(0); i++) {
	    TimerSleep(5);
	    step(2);
	}
	printf("up: dialog realized %u\n", V(0));
	CHECK(V(0));
	Shot(2);
	Module();
	/* 3. closed */
	step(3);
	printf("closed: realized %u\n", V(0));
	CHECK(!V(0));
    } else
	Lib();

    printf("geode checks: %u, failed %u (first at pctest.goc line %u)\n",
	   st->PCS_checks, st->PCS_fails, st->PCS_failLine);
    for (i = 0; i < st->PCS_fails && i < 32; i++)
	printf("  failed: pctest.goc line %u\n", st->PCS_failLines[i]);
    CHECK(!st->PCS_fails);

    /* 90. quit: the application goes, the UI after it */
    step(90);
    WAIT_FOR(!Find("pctest  "));
    CHECK(!Find("pctest  "));
    WAIT_FOR(!Find("ui      "));
    if (Find("ui      ")) {
	printf("still loaded:");
	(void) GeodeForEach(0, ListOne, NULL);
	printf("\n");
    }
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
