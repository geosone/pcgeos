/*
 * test_macror.c -- the Breadbox Macro Recorder (Appl/Breadbox/MacroR,
 * macror.app), started as the UI starts an application: booted with the
 * Motif specific UI on the host video driver, "[ui] execOnStartup =
 * macror".  The test driver mcrtest (Geode/mcrtest.goc), a process of its
 * own, gives the input manager what the drivers give it (keys, pointer
 * moves, buttons) and sees what comes out of it (Port32/ABI.md 13ej):
 *
 *   - up, a new macro document (the engine's monitors go in);
 *   - Shift-F9 starts a recording (the hotkey is eaten: nothing of it
 *     comes out of the input manager), two keys, the pointer and a click
 *     are recorded as the 16-bit engine records them (the pointer before
 *     each button, the release of the hotkey skipped), Shift-F9 ends it;
 *   - F9 plays it back: the keys come out of the input manager again;
 *   - F9 during a slow playback aborts it;
 *   - a recording that fills the buffer sets the overflow flag;
 *   - quit.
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

#define MR_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(macror) X(mcrtest) X(compress)
#define MR_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
MR_EMBEDDED(MR_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

#define MCS_SEEN 512

/* as mcrtest.goc */
typedef struct {
    word	MCSE_message, MCSE_cx, MCSE_dx, MCSE_bp;
} MCRSeen;
typedef struct {
    GeodeHandle	MCS_process;
    word	MCS_attached;
    word	MCS_arg[4];
    word	MCS_vals[16];
    word	MCS_nSeen;
    MCRSeen	MCS_seen[MCS_SEEN];
} MCRState;

/* macroeng.h: the recorded events (five words) and the buffer */
typedef struct {
    word MCE_message, MCE_CX, MCE_DX, MCE_BP, MCE_ticks;
} MacroCannedEvent;
typedef struct {
    word size;
    MacroCannedEvent data[256];
} MacroBuffer;

#define MS_recording	0x80
#define MS_playing	0x40
#define MS_overflow	0x20

#define KEY_F9		0xff88		/* CS_CONTROL, VC_F9 */
#define SHIFT_L		0x08		/* SS_LSHIFT */
#define MSG_KBD		119		/* MSG_META_KBD_CHAR */
#define MSG_IM_BUTTON	8704
#define MSG_IM_PTR	8705
#define MSG_MOUSE_BTN	117
#define MSG_MOUSE_PTR	118
#define PI_ABS		0xc000
#define CF_FIRST_PRESS_	0x0004
#define CF_RELEASE_	0x0001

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

static MCRState *st;
static void (*step)(word);
static byte (*getStatus)(void);
static MacroBuffer *buf;

/* what the driver does: a key (press and release, or one of them) */
static void Key(word cx, byte shift, word which)
{
    st->MCS_arg[0] = cx;
    st->MCS_arg[1] = shift;
    st->MCS_arg[2] = which;
    step(3);
}
static void Tap(word cx)
{
    Key(cx, 0, 0);
}
static void Ptr(word x, word y)
{
    st->MCS_arg[0] = x;
    st->MCS_arg[1] = y;
    step(4);
}
static void Button(word down)
{
    st->MCS_arg[0] = down;
    step(5);
}

/* the recorded events with a message number from the n-th on */
static unsigned Events(void)
{
    return (unsigned) (buf->size - 2) / sizeof(MacroCannedEvent);
}

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = macror\r\n"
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
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    unsigned i, j, n, kbd;
    int tries;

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
	strcpy(slash + 1, "MCRTOP");
    } else
	strcpy(top, "MCRTOP");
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
    ClearDir("DOCUMENT");
    Put("geos.ini", ini, sizeof(ini) - 1);
#define MR_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    MR_EMBEDDED(MR_REG)

    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    ui = (GeodeHandle) SysGetInfo(SGIT_UI_PROCESS);
    CHECK(ui != 0);
    WAIT_FOR(Find("macror  "));
    app = Find("macror  ");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("mcrtest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    /* the recorder's exports: its application class, MacroGetStatus and
     * its macro buffer (macror32.gp) */
    getStatus = (byte (*)(void)) ProcGetLibraryEntry(app, 1);
    buf = (MacroBuffer *) ProcGetLibraryEntry(app, 2);
    CHECK(getStatus && buf);
    if (!getStatus || !buf)
	return 1;
    WAIT_FOR(st->MCS_attached);

#define POLL(s, cond) \
    do { for (i = 0; i < 200 && !(cond); i++) { \
	TimerSleep(5); step(s); } } while (0)
#define V(i)	(st->MCS_vals[i])

    /* 1. up */
    POLL(1, V(0) && V(1));
    printf("up: application %u, primary %u\n", V(0), V(1));
    CHECK(V(0) && V(1));

    /* 2. a new macro document: the engine goes in on attach.  Shift-F9
     * until the hotkey is taken (the recording begins) */
    step(2);
    TimerSleep(60);
    for (tries = 0; tries < 400 && !(getStatus() & MS_recording); tries++) {
	TimerSleep(5);
	Key(KEY_F9, SHIFT_L, 0);
	TimerSleep(5);
    }
    step(7);
    printf("document open: %u\n", V(0));
    CHECK(V(0));
    printf("hotkey: status %02x after %d tries\n", getStatus(), tries);
    CHECK((getStatus() & MS_recording) && !(getStatus() & MS_playing));
    /* (a second try may have been in the queue: the recording stops and
     * begins again; wait for it to settle) */
    TimerSleep(30);
    if (!(getStatus() & MS_recording)) {
	Key(KEY_F9, SHIFT_L, 1);
	WAIT_FOR(getStatus() & MS_recording);
    }
    CHECK(getStatus() & MS_recording);

    /* 3. record: 'a', 'b', the pointer, a click */
    TimerSleep(20);
    Tap(0x61);
    TimerSleep(10);
    Tap(0x62);
    TimerSleep(10);
    Ptr(100, 50);
    TimerSleep(10);
    Button(1);
    TimerSleep(5);
    Button(0);
    TimerSleep(20);
    /* Shift-F9 (press only, as the user's key would also release it) */
    Key(KEY_F9, SHIFT_L, 1);
    WAIT_FOR(!(getStatus() & MS_recording));
    n = Events();
    printf("recorded: status %02x, size %u, %u events\n", getStatus(),
	   buf->size, n);
    for (i = 0; i < n && i < 12; i++)
	printf("  event %u: msg %u cx %04x dx %04x bp %04x ticks %u\n", i,
	       buf->data[i].MCE_message, buf->data[i].MCE_CX,
	       buf->data[i].MCE_DX, buf->data[i].MCE_BP,
	       buf->data[i].MCE_ticks);
    CHECK(!(getStatus() & MS_recording));
    CHECK(n == 8 && buf->size == 2 + 8 * sizeof(MacroCannedEvent));
    if (n == 8) {
	/* 'a' pressed and released, 'b' the same */
	CHECK(buf->data[0].MCE_message == MSG_KBD &&
	      buf->data[0].MCE_CX == 0x61 &&
	      buf->data[0].MCE_DX == CF_FIRST_PRESS_);
	CHECK(buf->data[1].MCE_message == MSG_KBD &&
	      buf->data[1].MCE_CX == 0x61 && buf->data[1].MCE_DX == CF_RELEASE_);
	CHECK(buf->data[2].MCE_message == MSG_KBD &&
	      buf->data[2].MCE_CX == 0x62 &&
	      buf->data[2].MCE_DX == CF_FIRST_PRESS_);
	CHECK(buf->data[3].MCE_message == MSG_KBD &&
	      buf->data[3].MCE_CX == 0x62 && buf->data[3].MCE_DX == CF_RELEASE_);
	/* each button with the pointer before it, where it was */
	CHECK(buf->data[4].MCE_message == MSG_IM_PTR &&
	      buf->data[4].MCE_CX == 100 && buf->data[4].MCE_DX == 50 &&
	      buf->data[4].MCE_BP == PI_ABS);
	CHECK(buf->data[5].MCE_message == MSG_IM_BUTTON &&
	      (buf->data[5].MCE_BP & 0x80));
	CHECK(buf->data[6].MCE_message == MSG_IM_PTR &&
	      buf->data[6].MCE_CX == 100 && buf->data[6].MCE_DX == 50);
	CHECK(buf->data[7].MCE_message == MSG_IM_BUTTON &&
	      !(buf->data[7].MCE_BP & 0x80));
	/* the timing: the first never waits, the key after 10+ ticks */
	CHECK(buf->data[0].MCE_ticks == 0);
	CHECK(buf->data[2].MCE_ticks >= 8 && buf->data[2].MCE_ticks < 200);
	CHECK(buf->data[5].MCE_ticks == 0 && buf->data[7].MCE_ticks == 0);
    }

    /* 4. F9: the macro played back; the keys come out again, the hotkey
     * does not */
    step(6);
    Key(KEY_F9, 0, 1);
    WAIT_FOR(getStatus() & MS_playing);
    WAIT_FOR(!(getStatus() & MS_playing));
    TimerSleep(40);
    kbd = 0;
    for (i = 0; i < st->MCS_nSeen; i++)
	if (st->MCS_seen[i].MCSE_message == MSG_KBD &&
	    st->MCS_seen[i].MCSE_cx != KEY_F9)
	    kbd++;
    printf("playback: status %02x, %u events out, %u keys\n", getStatus(),
	   st->MCS_nSeen, kbd);
    CHECK(!(getStatus() & MS_playing));
    CHECK(kbd == 4);
    {
	unsigned k = 0;

	for (i = 0; i < st->MCS_nSeen && k < 4; i++) {
	    MCRSeen *s = &st->MCS_seen[i];

	    if (s->MCSE_message != MSG_KBD || s->MCSE_cx == KEY_F9)
		continue;
	    CHECK(s->MCSE_cx == buf->data[k].MCE_CX &&
		  s->MCSE_dx == buf->data[k].MCE_DX);
	    k++;
	}
    }
    {
	/* the click came out too: two buttons of the mouse */
	unsigned btn = 0;

	for (i = 0; i < st->MCS_nSeen; i++)
	    if (st->MCS_seen[i].MCSE_message == MSG_MOUSE_BTN)
		btn++;
	printf("playback: %u mouse button events\n", btn);
	CHECK(btn >= 2);
    }

    /* 5. a slow macro (a key every 20 ticks), aborted by F9 */
    Key(KEY_F9, SHIFT_L, 1);
    WAIT_FOR(getStatus() & MS_recording);
    TimerSleep(10);
    for (i = 0; i < 6; i++) {
	TimerSleep(20);
	Tap(0x63 + i);
    }
    TimerSleep(20);
    Key(KEY_F9, SHIFT_L, 1);
    WAIT_FOR(!(getStatus() & MS_recording));
    n = Events();
    printf("slow macro: %u events\n", n);
    CHECK(n == 12);
    step(6);
    Key(KEY_F9, 0, 1);
    WAIT_FOR(getStatus() & MS_playing);
    CHECK(getStatus() & MS_playing);
    TimerSleep(60);
    Key(KEY_F9, 0, 1);			/* during the playback: abort */
    WAIT_FOR(!(getStatus() & MS_playing));
    TimerSleep(40);
    kbd = 0;
    for (i = 0; i < st->MCS_nSeen; i++)
	if (st->MCS_seen[i].MCSE_message == MSG_KBD &&
	    st->MCS_seen[i].MCSE_cx != KEY_F9)
	    kbd++;
    printf("aborted: status %02x, %u of 12 keys came out\n", getStatus(),
	   kbd);
    CHECK(!(getStatus() & MS_playing));
    CHECK(kbd > 0 && kbd < 12);

    /* 6. a recording that fills the buffer: the overflow flag */
    Key(KEY_F9, SHIFT_L, 1);
    WAIT_FOR(getStatus() & MS_recording);
    for (i = 0; i < 140; i++) {
	Tap(0x41 + (i % 26));
	if (i % 10 == 9)
	    TimerSleep(2);
    }
    TimerSleep(60);
    printf("overflow: status %02x, size %u\n", getStatus(), buf->size);
    CHECK(getStatus() & MS_overflow);
    CHECK(buf->size <= sizeof(MacroBuffer) && buf->size > 2000);
    Key(KEY_F9, SHIFT_L, 1);
    WAIT_FOR(!(getStatus() & MS_recording));
    CHECK(!(getStatus() & MS_recording));

    /* 20. quit */
    step(20);
    /* the quit takes its time (the recorder asks, or ends at once, in a
     * thread of its own): it is not called while it is going away */
    TimerSleep(90);
    for (i = 0; i < 100 && Find("macror  "); i++) {
	TimerSleep(30);
	step(9);
	if (V(0)) {
	    printf("quit: a dialog answered\n");
	    /* the answer ends the recorder: leave it alone meanwhile, a
	     * call to an application that is just going away is a call
	     * to a thread that is gone */
	    for (j = 0; j < 100 && Find("macror  "); j++)
		TimerSleep(5);
	}
    }
    printf("quit: recorder gone %u\n", !Find("macror  "));
    CHECK(!Find("macror  "));

    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("mcrtest "));
    CHECK(!Find("mcrtest "));
    WAIT_FOR(!Find("ui      ") && !Find("spool   "));
    CHECK(!Find("spool   "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
