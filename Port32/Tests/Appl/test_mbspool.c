/*
 * test_mbspool.c -- the display test of the Print Spool Transport Driver
 * (Driver/Mailbox/Transport/SpoolTD, Port32/ABI.md 13he): booted as
 * test_mbui.c, with the print spooler, the file data driver, the transport
 * driver and the PostScript driver.  The test driver mbuitest (step 50)
 * draws a document into a spool file and registers it as a message to the
 * print transport (the address: the printer and its job parameters; the
 * printer is a file, "mbspool.ps": no real printer is ever used); the
 * outbox's transmit thread loads the driver, which gives the job to the
 * spooler and waits for it; the PostScript is in the file, the spool
 * file of the message is gone.
 */
#define _GNU_SOURCE		/* (setenv) */
#include "kernelC.h"
#include <initfile.h>
#include <sysstats.h>
#include <system.h>
#include "ghal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MBU_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(compress) X(mailbox) X(mbuitest) \
    X(filedd) X(spooltd) X(filestr) X(pscript) X(eps)
#define MBU_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
MBU_EMBEDDED(MBU_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as mbuitest.goc */
typedef struct {
    GeodeHandle	MBU_process;
    word	MBU_attached;
    word	MBU_checks, MBU_fails, MBU_failLine;
    word	MBU_vals[16];
    unsigned	MBU_msg;
    word	MBU_transport;
} MBUState;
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


/* a directory and all in it gone (a run of this test begins on an empty
 * tree: what an application left half-written is no state of the next) */
static void RemoveTree(const char *path)
{
    char name[260], file[600];
    ghal_dir *dir;
    ghal_fs_info info;

    if (ghal_fs_opendir(path, &dir) == GHAL_OK) {
	while (ghal_fs_readdir(dir, name, sizeof(name), &info) == GHAL_OK) {
	    if (name[0] == '.')
		continue;
	    snprintf(file, sizeof(file), "%s%c%s", path, sep, name);
	    if (info.attrs & GHAL_FS_ATTR_DIR)
		RemoveTree(file);
	    else
		(void) ghal_fs_delete(file);
	}
	ghal_fs_closedir(dir);
    }
    (void) ghal_fs_rmdir(path);
}

static GeodeHandle Find(const char *name)
{
    return GeodeFind(name, GEODE_NAME_SIZE, 0, 0);
}

/* the size of a file of the tree, -1 if it is not there; the first bytes */
static long HostFileSize(const char *rel, char *head, int headLen)
{
    char path[400], *p;
    ghal_file *f;
    size_t done = 0;
    ghal_fs_info info;

    snprintf(path, sizeof(path), "%s%c%s", top, sep, rel);
    for (p = path; *p; p++)
	if (*p == '/')
	    *p = sep;
    if (ghal_fs_open(path, GHAL_FS_READ, &f) != GHAL_OK)
	return -1;
    if (head && headLen)
	ghal_fs_read(f, head, headLen - 1, &done);
    if (head)
	head[done] = 0;
    ghal_fs_close(f);
    if (ghal_fs_stat(path, &info) != GHAL_OK)
	return (long) done;
    return (long) info.size;
}

/* a spool file of the message (spoolNNN.msg) is in the folder */
static int SpoolMsgThere(void)
{
    char path[400], name[260];
    ghal_dir *dir;
    ghal_fs_info info;
    int found = 0;

    snprintf(path, sizeof(path), "%s%cPRIVDATA%cSPOOL", top, sep, sep);
    if (ghal_fs_opendir(path, &dir) != GHAL_OK)
	return 0;
    while (ghal_fs_readdir(dir, name, sizeof(name), &info) == GHAL_OK)
	if (strstr(name, ".msg") || strstr(name, ".MSG") ||
	    strstr(name, ".dat") || strstr(name, ".DAT"))
	    found = 1;
    ghal_fs_closedir(dir);
    return found;
}

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = mailbox\r\n"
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
	"[spool]\r\nhostPrinters = false\r\n"
	"[PS File]\r\ndriver = pscript.geo\r\n"
	"device = PostScript Compatible\r\n";
    GeodeLoadError e;
    char *slash;
    GeodeHandle app, drv;
    MBUState *st;
    void (*step)(word);
    long size = -1;
    char head[16];
    int i;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
#ifdef __linux__
    setenv("GEOS_DISPLAY", "window", 1);
#endif
    strncpy(top, argv[0], sizeof(top) - 16);
    top[sizeof(top) - 16] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "MBSPOOLTOP");
    } else
	strcpy(top, "MBSPOOLTOP");
    RemoveTree(top);
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/MBDATA", NULL, 0);
    Put("SYSTEM/MBTRANS", NULL, 0);
    Put("SYSTEM/PRINTER", NULL, 0);
    Put("SYSTEM/IMPEX", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/compress.geo", compress_geode, compress_geode_size);
    Put("SYSTEM/spool.geo", spool_geode, spool_geode_size);
    Put("SYSTEM/IMPEX/eps.geo", eps_geode, eps_geode_size);
    Put("SYSTEM/filestr.geo", filestr_geode, filestr_geode_size);
    Put("SYSTEM/PRINTER/pscript.geo", pscript_geode, pscript_geode_size);
    Put("SYSTEM/MBDATA/filedd.geo", filedd_geode, filedd_geode_size);
    Put("SYSTEM/MBTRANS/spooltd.geo", spooltd_geode, spooltd_geode_size);
    Put("PRIVDATA", NULL, 0);
    Put("PRIVDATA/SPOOL", NULL, 0);
    Put("PRIVDATA/STATE", NULL, 0);
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("geos.ini", ini, sizeof(ini) - 1);
#define MBU_REG(n) MBU_REG_(n)
#define MBU_REG_(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    MBU_EMBEDDED(MBU_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    CHECK(SysGetInfo(SGIT_UI_PROCESS) != 0);
    WAIT_FOR(Find("mailbox "));
    app = Find("mailbox ");
    printf("mailbox: %s\n", app ? "loaded" : "NOT LOADED");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("mbuitest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->MBU_attached);
#define V(i)	(st->MBU_vals[i])

    TimerSleep(60);
    step(50);
    printf("print message registered: %u, spool file made: %u\n", V(0), V(1));
    CHECK(V(0) && V(1));
    for (i = 0; i < 600; i++) {
	size = HostFileSize("DOCUMENT/mbspool.ps", head, sizeof(head));
	if (size > 0 && !SpoolMsgThere())
	    break;
	TimerSleep(6);
    }
    printf("printed file: %ld bytes, starts \"%.2s\", spool file gone: %d\n",
	   size, size > 0 ? head : "", !SpoolMsgThere());
    CHECK(size > 100 && !strncmp(head, "%!", 2));
    CHECK(!SpoolMsgThere());
    printf("geode checks: %u, failed %u\n", st->MBU_checks, st->MBU_fails);
    CHECK(!st->MBU_fails);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
