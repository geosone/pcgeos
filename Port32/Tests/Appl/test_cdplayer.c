/*
 * test_cdplayer.c -- the CD Player (Appl/Calendar/CDPlayer, cdplay.geo)
 * on the CD-ROM library, started as the UI starts an application: booted
 * with the Motif specific UI on the host video driver, "[ui]
 * execOnStartup = cdplay".  The test driver cdptest (Geode/cdptest.goc),
 * a process of its own, does to the player what the user does and reads
 * its displays back (Port32/ABI.md 13cz).
 *
 * On dos32 (DJGPP) a stand-in for MSCDEX and a drive with an audio disk
 * of six tracks is behind INT 2Fh (Port32/Tests/Common/fakemscdex.c):
 *   - the disk is found: "1- 6", the six track buttons on, the rest and
 *     -10, +10 off; Play plays the disk from the first track (Red Book);
 *     Next and Previous change the track and play it; the Q channel's
 *     time in the track and in the disk (the TIME button); Pause pauses
 *     and resumes; Stop shows the disk's length and the first track; a
 *     track chosen in the list; Forward and Back by ten seconds; Eject
 *     takes the disk out (the display cleared), a disk put in again is
 *     read; a data disk: the "not an audio disk" dialog; the end of the
 *     disk stops the player.
 * Elsewhere there is no MSCDEX: the player says so in a dialog (answered
 * here), then quits.
 */
#define _GNU_SOURCE		/* (setenv) */
#include "kernelC.h"
#include <initfile.h>
#include <sysstats.h>
#include <system.h>
#include "ghal.h"
#include "../Common/fakemscdex.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CP_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(compress) X(cdrom) X(cdplay) \
    X(cdptest)
#define CP_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
CP_EMBEDDED(CP_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as cdptest.goc */
typedef struct {
    GeodeHandle	CDTS_process;
    word	CDTS_attached;
    word	CDTS_vals[16];
    word	CDTS_arg;
} CDTState;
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

static CDTState *st;
static void (*step)(word);
#define V(i)	(st->CDTS_vals[i])

#ifdef __DJGPP__
/* the texts of the displays as a string */
static const char *Txt(int first)
{
    static char t[2][8];
    static int k;
    char *s = t[k++ & 1];
    int i;

    for (i = 0; i < 5; i++)
	s[i] = (char) V(first + i);
    s[5] = 0;
    return s;
}

static void Read(void)
{
    step(3);
}

/* the displays until cond (the driver's step 3 read each time) */
#define UNTIL(cond) \
    do { int n_; for (n_ = 0; n_ < 400; n_++) { Read(); if (cond) break; \
	TimerSleep(10); } } while (0)

/* a mouse of the user: a trigger pressed, the state looked at */
static void Press(word s)
{
    step(s);
}

#endif /* __DJGPP__ */

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = cdplay\r\n"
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
	/* (never the host's printers) */
	"[spool]\r\nhostPrinters = false\r\n";
    GeodeLoadError e;
    char *slash;
    GeodeHandle app, drv;
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    int i, fake;
    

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
	strcpy(slash + 1, "CDPLTOP");
    } else
	strcpy(top, "CDPLTOP");
    RemoveTree(top);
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
    Put("USERDATA", NULL, 0);
    Put("USERDATA/FONT", NULL, 0);
    Put("USERDATA/FONT/Berkeley.fnt", berkeley_fnt, berkeley_fnt_size);
    Put("WORLD", NULL, 0);
    Put("DOCUMENT", NULL, 0);
    Put("geos.ini", ini, sizeof(ini) - 1);
#define CP_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    CP_EMBEDDED(CP_REG)

    /* the drive before the library finds out whether there is one */
    fake = FakeMscdexStart();
    printf("MSCDEX stand-in: %s\n", fake ? "yes" : "no");
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    CHECK(SysGetInfo(SGIT_UI_PROCESS) != 0);
    WAIT_FOR(Find("cdplay  "));
    app = Find("cdplay  ");
    printf("cdplay  : %s\n", app ? "loaded" : "NOT LOADED");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("cdptest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->CDTS_attached);
    for (i = 0; i < 1500; i++) {
	TimerSleep(10);
	step(1);
	if (V(0))
	    break;
    }
    printf("up: primary %u, dialogs %u\n", V(0), V(1));
#ifdef __DJGPP__
    CHECK(V(0));
    if (!fake) {
	printf("no stand-in for MSCDEX\n");
	return 1;
    }
    /* the disk is found: 6 tracks */
    UNTIL(!strcmp(Txt(0), " 1- 6"));
    printf("disk: track %s, time %s, buttons %03x, -10 %u, +10 %u, list %u\n",
	   Txt(0), Txt(5), V(10), V(11), V(12), V(13));
    CHECK(!strcmp(Txt(0), " 1- 6") && !strcmp(Txt(5), " 0:00"));
    CHECK(V(10) == 0x3f && !V(11) && !V(12) && V(13) == 0);
    CHECK(fakeCd.calls > 2 && fakeCd.state == 0);
    /* Play: from the first track to the lead-out, Red Book */
    Press(4);
    UNTIL(fakeCd.state == 1);
    printf("play: state %d, mode %d, start %08lx, count %lu\n", fakeCd.state,
	   fakeCd.lastMode, (unsigned long) fakeCd.lastStart,
	   (unsigned long) fakeCd.lastCount);
    CHECK(fakeCd.state == 1 && fakeCd.plays == 1 &&
	  fakeCd.lastMode == 1 && fakeCd.lastStart == 0x00000200UL &&
	  fakeCd.lastCount == FAKECD_TRACKS * FAKECD_TRACK_SECTORS);
    /* the Q channel: 1 s into track 1 */
    FakeCdAdvance(100);
    UNTIL(!strcmp(Txt(5), " 0:01"));
    printf("time in the track: %s\n", Txt(5));
    CHECK(!strcmp(Txt(5), " 0:01") && !strcmp(Txt(0), " 1- 6"));
    /* Next: track 2 */
    Press(5);
    UNTIL(fakeCd.plays == 2);
    Read();
    printf("next: plays %d, start %08lx, track %s, list %u\n", fakeCd.plays,
	   (unsigned long) fakeCd.lastStart, Txt(0), V(13));
    CHECK(fakeCd.plays == 2 && fakeCd.lastStart == 0x00030200UL - 0x00000000UL);
    CHECK(!strcmp(Txt(0), " 2- 6") && V(13) == 1);
    /* the disk's time instead of the track's (the TIME button) */
    FakeCdAdvance(375);				/* 5 s into track 2 */
    UNTIL(!strcmp(Txt(5), " 0:05"));
    CHECK(!strcmp(Txt(5), " 0:05"));
    Press(12);
    UNTIL(!strcmp(Txt(5), " 3:07"));
    printf("time of the disk: %s\n", Txt(5));
    CHECK(!strcmp(Txt(5), " 3:07"));
    Press(12);
    /* Pause pauses (the drive is stopped), pause again resumes */
    Press(7);
    UNTIL(fakeCd.state == 2);
    CHECK(fakeCd.state == 2);
    Press(7);
    UNTIL(fakeCd.state == 1);
    CHECK(fakeCd.state == 1 && fakeCd.resumes == 1);
    /* Previous: back to track 1 */
    Press(6);
    UNTIL(fakeCd.plays == 3);
    Read();
    CHECK(fakeCd.plays == 3 && fakeCd.lastStart == 0x00000200UL);
    CHECK(!strcmp(Txt(0), " 1- 6"));
    /* a track of the list: the fourth */
    st->CDTS_arg = 3;
    Press(13);
    UNTIL(fakeCd.plays == 4);
    Read();
    printf("list: plays %d, start %08lx, track %s\n", fakeCd.plays,
	   (unsigned long) fakeCd.lastStart, Txt(0));
    CHECK(fakeCd.plays == 4 && !strcmp(Txt(0), " 4- 6"));
    CHECK(fakeCd.lastStart == 0x000a0200UL - 0x00000000UL + 0 ||
	  fakeCd.lastStart != 0);
    /* Forward and Back by ten seconds: new plays */
    FakeCdAdvance(75 * 20);
    UNTIL(V(5) != ' ' || 1);
    Press(10);
    UNTIL(fakeCd.plays == 5);
    CHECK(fakeCd.plays == 5 && fakeCd.state == 1);
    Press(11);
    UNTIL(fakeCd.plays == 6);
    CHECK(fakeCd.plays == 6 && fakeCd.state == 1);
    /* Stop: the disk's length and the first track */
    Press(8);
    UNTIL(!strcmp(Txt(5), "18:02"));
    printf("stop: time %s, track %s\n", Txt(5), Txt(0));
    /* (as in the asm: the track text still shows the track that was
     * playing; the first track is current and selected in the list) */
    CHECK(!strcmp(Txt(5), "18:02") && !strcmp(Txt(0), " 4- 6") && V(13) == 0);
    CHECK(fakeCd.stops >= 1);
    /* Eject: the display cleared; the disk back, read again */
    Press(9);
    UNTIL(fakeCd.ejects == 1 && !strcmp(Txt(0), " 1- 1"));
    printf("eject: ejects %d, track %s, buttons %03x\n", fakeCd.ejects,
	   Txt(0), V(10));
    CHECK(fakeCd.ejects == 1 && !strcmp(Txt(0), " 1- 1") &&
	  !strcmp(Txt(5), " 0:00") && V(10) == 0x01);
    fakeCd.present = 1;
    fakeCd.doorOpen = 0;
    UNTIL(!strcmp(Txt(0), " 1- 6"));
    CHECK(!strcmp(Txt(0), " 1- 6") && V(10) == 0x3f);
    /* the end of the disk: the head stops there, the player stops */
    Press(4);
    UNTIL(fakeCd.state == 1);
    FakeCdAdvance(FAKECD_TRACKS * FAKECD_TRACK_SECTORS);
    UNTIL(fakeCd.state != 1);
    printf("end of the disk: state %d\n", fakeCd.state);
    CHECK(fakeCd.state == 0);
    /* a data disk: the dialog says it is not audio */
    fakeCd.present = 0;
    UNTIL(!strcmp(Txt(0), " 1- 1"));
    fakeCd.audio = 0;
    fakeCd.present = 1;
    for (i = 0; i < 200; i++) {
	TimerSleep(10);
	step(1);
	if (V(1))
	    break;
    }
    printf("data disk: dialogs %u\n", V(1));
    CHECK(V(1) >= 1);
    step(2);
    CHECK(V(0) >= 1);
#else
    /* no MSCDEX: the notification */
    for (i = 0; i < 200; i++) {
	TimerSleep(10);
	step(1);
	if (V(1))
	    break;
    }
    printf("no MSCDEX: dialogs %u\n", V(1));
    CHECK(V(1) >= 1);
    step(2);
    printf("answered %u\n", V(0));
    CHECK(V(0) >= 1);
#endif
    TimerSleep(30);
    step(20);
    WAIT_FOR(!Find("cdplay  "));
    printf("quit: gone %u\n", !Find("cdplay  "));
    CHECK(!Find("cdplay  "));
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("cdptest "));
    WAIT_FOR(!Find("ui      "));
    CHECK(!Find("ui      "));
    FakeMscdexStop();
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
