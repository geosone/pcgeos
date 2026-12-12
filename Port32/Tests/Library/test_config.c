/*
 * test_config.c -- the configuration library (Library/Config,
 * config.geo): its Pref classes in an application and its device lists
 * (Port32/ABI.md 13cb).  Booted with the Motif specific UI on the host
 * video driver, "[ui] execOnStartup = cfgtest" (Geode/cfgtest.goc): a
 * primary of Pref objects with keys of the ini category "cfgtest" and a
 * PrefTimeDateControl.  cfgtest's steps load the ini file's values into
 * the objects, change and save them (the ini file has the new values),
 * reset a change, read the date control's month and year, and make the
 * device list's category of the memory video drivers (MVID) from
 * SYSTEM/VIDEO, and the video drivers' category with the devices of
 * their device tables (hostvid's, ABI.md 7.2), and the printer drivers'
 * category with their devices and PrinterConnections (epson9, pscript).
 *
 * CONFIG_SHOT=<file with %d>: the screen (640x480) as a PPM after the
 * load (step 2).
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

#define CF_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(config) X(cfgtest) X(ansic) X(math) X(epson9) X(pscript)
#define CF_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
CF_EMBEDDED(CF_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as cfgtest.goc */
typedef struct {
    GeodeHandle	CFTS_process;
    word	CFTS_attached;
    word	CFTS_checks, CFTS_fails, CFTS_failLine;
    word	CFTS_failLines[32];
    word	CFTS_vals[16];
    char	CFTS_text[64];
} CFTState;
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

static void Shot(int step)
{
    const char *f = getenv("CONFIG_SHOT");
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
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = cfgtest\r\n"
	"[screen 0]\r\ndriver = hostvid\r\n"
	"device = Host Display: 640x480\r\n"
	"[input]\r\nkeyboardOnly = false\r\n"
	"[uiFeatures]\r\nexpressOptions = 4041\r\n"
	"launchModel = 2\r\nlaunchLevel = 3\r\nwindowOptions = 2048\r\n"
	"helpOptions = 0\r\n"
	"[motif options]\r\ntaskBarEnabled = false\r\n"
	/* what the Pref objects load */
	"[cfgtest]\r\nvalue = 42\r\nitem = 2\r\n"
	"strings = {\r\nbeta\r\ngamma\r\n}\r\n"
	"bools = 5\r\ntext = hello\r\n";
    GeodeLoadError e;
    char *slash;
    GeodeHandle ui, app;
    CFTState *st;
    void (*step)(word);
    int i;

    (void) argc;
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
	strcpy(slash + 1, "CFTOP");
    } else
	strcpy(top, "CFTOP");
    ghal_fs_mkdir(top);
    {
	char path[300];

	snprintf(path, sizeof(path), "%s%cGEOS_ACT.IVE", top, sep);
	remove(path);
    }
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/VIDEO/hostvid.geo", hostvid_geode, hostvid_geode_size);
    Put("SYSTEM/PRINTER", NULL, 0);
    Put("SYSTEM/PRINTER/epson9.geo", epson9_geode, epson9_geode_size);
    Put("SYSTEM/PRINTER/pscript.geo", pscript_geode, pscript_geode_size);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/PREF", NULL, 0);
    ClearDir("PRIVDATA/PREF");
    Put("PRIVDATA/STATE", NULL, 0);
    ClearDir("PRIVDATA/STATE");
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("geos.ini", ini, sizeof(ini) - 1);
#define CF_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    CF_EMBEDDED(CF_REG)
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("cfgtest "));
    app = Find("cfgtest ");
    CHECK(app != 0);
    if (!app)
{
	/* why: the load error of the application itself */
	GeodeLoad("cfgtest", GA_PROCESS, 0, 0, 0, &e);
	printf("cfgtest not up: GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(app, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(app, 1);
    WAIT_FOR(st->CFTS_attached);
#define POLL(s, cond) \
    do { step(s); for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->CFTS_vals[i])
    /* 1. up: the Pref objects on the screen */
    POLL(1, V(4));
    printf("up: pref objects realized %u\n", V(4));
    CHECK(V(4));
    /* 2. the ini file's values loaded */
    step(2);
    printf("load: value %u, item %u, strings %#x, booleans %#x, text "
	   "\"%s\", changed %u\n", V(0), V(1), V(2), V(3), st->CFTS_text,
	   V(4));
    Shot(2);
    /* 3. changed, saved */
    step(3);
    printf("save: changed %u; ini value %u, item %u, strings %#x, "
	   "booleans %#x, text \"%s\"\n", V(4), V(0), V(1), V(2), V(3),
	   st->CFTS_text);
    /* 4. reset */
    step(4);
    printf("reset: value %u\n", V(0));
    /* 5. the time and date control */
    POLL(5, V(0) == V(2));
    printf("date control: year %u month %u (today %u-%u), children %u\n",
	   V(0), V(1), V(2), V(3), V(4));
    /* 6. the device list */
    step(6);
    printf("device list: file %u, category %u, \"Memory Video Driver\" "
	   "element %u (of "
	   "%u, the first \"%s\")\n", V(0), V(1), V(2), V(3), st->CFTS_text);
    step(7);
    printf("video devices: category %u, %u devices, \"Host Display: "
	   "640x480\" %u\n", V(0), V(1), V(2));
    step(8);
    printf("printer devices: category %u, %u devices, FX-85 connections "
	   "0x%x, LaserJet 4 0x%x\n", V(0), V(1), V(2), V(3));

    printf("geode checks: %u, failed %u (first at cfgtest.goc line %u)\n",
	   st->CFTS_checks, st->CFTS_fails, st->CFTS_failLine);
    for (i = 0; i < st->CFTS_fails && i < 32; i++)
	printf("  failed: cfgtest.goc line %u\n", st->CFTS_failLines[i]);
    CHECK(!st->CFTS_fails);

    /* 20. quit: the application goes, the UI after it */
    step(20);
    WAIT_FOR(!Find("cfgtest "));
    CHECK(!Find("cfgtest "));
    WAIT_FOR(!Find("ui      "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
