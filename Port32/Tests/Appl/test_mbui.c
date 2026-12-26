/*
 * test_mbui.c -- the display test of the Mailbox library's user interface
 * (Port32/ABI.md 13gr): booted with the Motif specific UI on the host
 * video driver, "[ui] execOnStartup = mailbox" (the library is an
 * application with a process of its own).  The test driver mbuitest
 * (Geode/mbuitest.goc) registers a message with the transport driver
 * dmprog (Geode/dmprog.c), which reports progress and waits for this
 * program, and looks at the progress box of the transmit thread as the
 * user would: on the screen, a child of the application object, its
 * message glyph with a picture, its gauge with what the driver reported;
 * after the transmission the box is gone.
 *
 * MBUI_SHOT=<file>: the screen (640x480) as a PPM while the box is up.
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
    X(dmbody) X(dmprog)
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
static void Shot(const char *env)
{
    const char *f = getenv(env);
    FILE *o;
    int x, y, w = 640, h = 480;

    if (!f)
	return;
    TimerSleep(30);
    o = fopen(f, "wb");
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

/* the sendable confirmation is there, with its texts; "Send Now" is pressed */
static void SendNow(void (*step)(word), MBUState *st, const char *what)
{
    int i;

#define V(i)	(st->MBU_vals[i])
    for (i = 0; i < 600; i++) {
	TimerSleep(6);
	step(11);
	if (V(0))
	    break;
    }
    printf("%s: sendable boxes %u, on screen %u, children %u, glyph picture %u, "
	   "Now trigger text %u\n", what, V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) == 1 && V(1) && V(2) == 4 && V(3) && V(4));
    if (!strcmp(what, "first message"))
	Shot("MBUI_SHOT_SENDABLE");
    step(12);
    CHECK(V(0));
    for (i = 0; i < 600; i++) {
	TimerSleep(6);
	step(11);
	if (!V(0))
	    break;
    }
    CHECK(!V(0));
}

/* step `reg' registers a message; the box is looked at, OK is pressed, the
 * box is gone */
static void Confirm(void (*step)(word), MBUState *st, word reg,
		    const char *what)
{
    int i;

#define V(i)	(st->MBU_vals[i])
    step(reg);
    CHECK(V(0));
    if (reg == 8)
	SendNow(step, st, what);
    for (i = 0; i < 600; i++) {
	TimerSleep(6);
	step(5);
	if (V(0) && V(1))
	    break;
    }
    printf("%s: boxes %u, on screen %u, children %u, glyph picture %u, "
	   "notification %u\n", what, V(0), V(1), V(2), V(3), V(4));
    CHECK(V(0) == 1 && V(1) && V(2) == 3 && V(3) && V(4));
    step(6);
    step(7);
    for (i = 0; i < 600; i++) {
	TimerSleep(6);
	step(5);
	if (!V(0) && !V(5))
	    break;
    }
    printf("%s: after OK, boxes %u\n", what, V(0));
    CHECK(!V(0) && !V(5));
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
	"[spool]\r\nhostPrinters = false\r\n";
    GeodeLoadError e;
    char *slash;
    GeodeHandle app, drv;
    MBUState *st;
    void (*step)(word);
    char path[300];
    int i;
    unsigned before;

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
	strcpy(slash + 1, "MBUITOP");
    } else
	strcpy(top, "MBUITOP");
    RemoveTree(top);
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/VIDEO", NULL, 0);
    Put("SYSTEM/MBDATA", NULL, 0);
    Put("SYSTEM/MBTRANS", NULL, 0);
    Put("SYSTEM/VIDEO/vidmem.geo", vidmem_geode, vidmem_geode_size);
    Put("SYSTEM/compress.geo", compress_geode, compress_geode_size);
    Put("SYSTEM/spool.geo", spool_geode, spool_geode_size);
    Put("SYSTEM/MBDATA/dmbody.geo", dmbody_geode, dmbody_geode_size);
    Put("SYSTEM/MBTRANS/dmprog.geo", dmprog_geode, dmprog_geode_size);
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

    /* the library's process has opened the admin file once the
     * application object is there */
    TimerSleep(60);
    step(1);
    printf("message registered: %u, sent: %u\n", V(0), V(1));
    CHECK(V(0));
    SendNow(step, st, "first message");

    /* the driver reports and waits: the box comes up */
    snprintf(path, sizeof(path), "%s%cPRIVDATA%cdmprog.started", top, sep, sep);
    for (i = 0; i < 300; i++) {
	ghal_file *f;

	if (ghal_fs_open(path, GHAL_FS_READ, &f) == GHAL_OK) {
	    ghal_fs_close(f);
	    break;
	}
	TimerSleep(6);
    }
    CHECK(i < 300);
    for (i = 0; i < 600; i++) {
	TimerSleep(6);
	step(2);
	if (V(2) && V(3) && V(4))
	    break;
    }
    printf("box: children %u, on screen %u, glyph picture %u, "
	   "gauge children %u, title %u\n", V(1), V(2), V(3), V(4), V(5));
    printf("(child counts %u %u %u %u)\n", V(8), V(9), V(10), V(11));
    CHECK(V(1) >= 1 && V(2) >= 1 && V(3) && V(4) && V(5));
    Shot("MBUI_SHOT");

    /* let the transmission end: the box goes with the thread */
    {
	ghal_file *f;

	snprintf(path, sizeof(path), "%s%cPRIVDATA%cdmprog.go", top, sep, sep);
	CHECK(ghal_fs_open(path, GHAL_FS_WRITE | GHAL_FS_CREATE, &f) == GHAL_OK);
	ghal_fs_close(f);
    }
    for (i = 0; i < 200; i++) {
	TimerSleep(6);
	step(3);
	if (V(0) && !V(1))
	    break;
    }
    printf("after: children %u\n", V(1));
    CHECK(V(0) && !V(1));

    /* a message to a unit that is not there: it waits in the Outbox, and the
     * user is told (OutboxConfirmation); OK takes the box away */
    Confirm(step, st, 4, "outbox confirmation");

    /* the driver cannot prepare the message: the user is told why */
    {
	ghal_file *f;

	snprintf(path, sizeof(path), "%s%cPRIVDATA%cdmprog.unsend", top, sep,
		 sep);
	CHECK(ghal_fs_open(path, GHAL_FS_WRITE | GHAL_FS_CREATE, &f) == GHAL_OK);
	ghal_fs_close(f);
    }
    Confirm(step, st, 8, "unsendable");

    /* the end of the transmission window: the message waits for a unit that
     * is not there, and the deadline comes */
    for (i = 0; i < 400; i++) {
	step(15);
	if (V(0))
	    break;
	TimerSleep(6);
    }
    Confirm(step, st, 13, "deadline");
    for (i = 0; i < 400; i++) {
	TimerSleep(6);
	step(11);
	if (V(0))
	    break;
    }
    printf("deadline box: boxes %u, on screen %u, children %u, glyph picture %u\n",
	   V(0), V(1), V(2), V(3));
    CHECK(V(0) == 1 && V(1) && V(2) == 6 && V(3));
    step(14);
    for (i = 0; i < 600; i++) {
	TimerSleep(6);
	step(11);
	if (!V(0))
	    break;
    }
    CHECK(!V(0));

    /* the system panel of the Outbox */
    step(16);
    CHECK(V(0));
    for (i = 0; i < 600; i++) {
	TimerSleep(6);
	step(17);
	if (V(0) && V(1) && V(2))
	    break;
    }
    printf("outbox panel: panels %u, on screen %u, messages %u, transports %u, "
	   "selected %u, title %u\n", V(0), V(1), V(2), V(3), V(4), V(5));
    CHECK(V(0) == 1 && V(1) && V(2) >= 1 && V(3) >= 2 && V(4) == 1 && V(5));
    Shot("MBUI_SHOT_PANEL");
    step(18);
    CHECK(V(0));
    for (i = 0; i < 600; i++) {
	TimerSleep(6);
	step(19);
	if (V(0) && V(1))
	    break;
    }
    printf("details: on screen %u, subject %u, title %u\n", V(0), V(1), V(2));
    CHECK(V(0) && V(1) && V(2));
    TimerSleep(30);
    Shot("MBUI_SHOT_DETAILS");
    step(20);
    CHECK(V(0));
    for (i = 0; i < 600; i++) {
	TimerSleep(6);
	step(21);
	if (!V(0))
	    break;
    }
    printf("after Done: panels %u\n", V(0));
    CHECK(!V(0));

    /* a panel for the messages that wait for the unit z1: shown again it is
     * the same panel; for a transport nobody uses there is none */
    step(22);
    for (i = 0; i < 600; i++) {
	TimerSleep(6);
	step(23);
	if (V(0) && V(1) && V(2))
	    break;
    }
    printf("specific panel: panels %u, on screen %u, messages %u, title %u\n",
	   V(0), V(1), V(2), V(5));
    CHECK(V(0) == 1 && V(1) && V(2) >= 1 && V(5));
    step(22);
    TimerSleep(30);
    step(23);
    printf("shown again: panels %u\n", V(0));
    CHECK(V(0) == 1);
    st->MBU_transport = 99;
    step(22);
    TimerSleep(30);
    step(23);
    printf("nobody's transport: panels %u\n", V(0));
    CHECK(V(0) == 1);
    st->MBU_transport = 0;
    /* (by transport: the panel for the medium is another panel) */
    step(24);
    TimerSleep(30);
    step(23);
    printf("by transport: panels %u, messages %u\n", V(0), V(2));
    CHECK(V(0) == 2 && V(2) >= 1);
    step(20);
    TimerSleep(30);
    step(20);
    TimerSleep(30);
    step(20);
    for (i = 0; i < 600; i++) {
	TimerSleep(6);
	step(21);
	if (!V(0))
	    break;
    }
    CHECK(!V(0));

    /* the Inbox: a message for TEST, the system panel, the details */
    step(25);
    CHECK(V(0));
    step(26);
    for (i = 0; i < 600; i++) {
	TimerSleep(6);
	step(17);
	if (V(0) && V(1) && V(2))
	    break;
    }
    printf("inbox panel: panels %u, on screen %u, messages %u, applications %u, "
	   "selected %u, title %u\n", V(0), V(1), V(2), V(3), V(4), V(5));
    CHECK(V(0) == 1 && V(1) && V(2) == 1 && V(3) == 2 && V(4) == 0 && V(5));
    Shot("MBUI_SHOT_INBOX");
    /* the Get New menu: one trigger for the driver that can fetch; choosing it
     * has the driver called on a thread of its own */
    step(36);
    printf("get new menu: triggers %u\n", V(0));
    CHECK(V(0) == 1);
    snprintf(path, sizeof(path), "%s%cPRIVDATA%cdmprog.retrieved", top, sep, sep);
    step(37);
    {
	ghal_file *f = NULL;

	for (i = 0; i < 600; i++) {
	    TimerSleep(6);
	    if (ghal_fs_open(path, GHAL_FS_READ, &f) == GHAL_OK)
		break;
	}
	CHECK(f != NULL);
	if (f)
	    ghal_fs_close(f);
    }
    step(18);
    CHECK(V(0));
    for (i = 0; i < 600; i++) {
	TimerSleep(6);
	step(19);
	if (V(0) && V(1))
	    break;
    }
    printf("inbox details: on screen %u, subject %u, title %u\n", V(0), V(1), V(2));
    CHECK(V(0) && V(1) && V(2));
    TimerSleep(30);
    Shot("MBUI_SHOT_INBOX_DETAILS");
    step(20);
    for (i = 0; i < 600; i++) {
	TimerSleep(6);
	step(21);
	if (!V(0))
	    break;
    }
    CHECK(!V(0));

    /* MailboxOutboxControl */
    step(27);
    CHECK(V(0));
    for (i = 0; i < 100; i++) {
	TimerSleep(6);
	step(28);
	if (V(0) >= 2 && V(1) >= 1 && V(2) == 0)
	    break;
    }
    printf("outbox control: children %u, messages %u, selected %u, Delete enabled %u, "
	   "features %u, child 0 is the list %u\n", V(0), V(1), V(2), V(3), V(4), V(5));
    CHECK(V(0) >= 2 && V(1) >= 1 && V(2) == 0 && V(3) && V(4) == 4);
    /* Start: the medium of the message is not there, the user is told */
    step(31);
    CHECK(V(0));
    for (i = 0; i < 100; i++) {
	TimerSleep(6);
	step(32);
	if (V(0))
	    break;
    }
    printf("start: dialogs %u, type %u, on screen %u\n", V(0), V(1), V(2));
    CHECK(V(0) == 1 && V(2));
    Shot("MBUI_SHOT_CANTSTART");
    step(33);
    for (i = 0; i < 100; i++) {
	TimerSleep(6);
	step(32);
	if (!V(0))
	    break;
    }
    CHECK(!V(0));
    /* Delete: asked, answered Yes, the message leaves the list */
    step(34);
    before = V(0);
    for (i = 0; i < 100; i++) {
	TimerSleep(6);
	step(32);
	if (V(0))
	    break;
    }
    printf("delete: dialogs %u, type %u (affirmation), on screen %u\n", V(0), V(1), V(2));
    CHECK(V(0) == 1 && V(2));
    Shot("MBUI_SHOT_CONFIRMDELETE");
    step(33);
    for (i = 0; i < 100; i++) {
	TimerSleep(6);
	step(35);
	if (V(0) + 1 == before)
	    break;
    }
    printf("delete: messages before %u, after %u\n", before, V(0));
    CHECK(V(0) + 1 == before);
    /* Stop on a message that is not under way: nothing is asked, nothing
     * changes, the list keeps its message */
    step(38);
    TimerSleep(60);
    step(35);
    printf("stop: messages %u\n", V(0));
    CHECK(V(0) == before - 1);
    step(32);
    CHECK(!V(0));
    step(29);
    CHECK(V(0));

    /* MailboxAddressControl */
    step(30);
    printf("address control: addresses %u, opaque %u, text %u, done %u\n", V(0), V(1),
	   V(2), V(3));
    CHECK(V(0) == 1 && V(1) == 1 && V(2) && V(3));

    /* MailboxSendDialog */
    step(39);
    printf("send dialog: Send enabled before %u, no control %u, title string %u, valid %u, "
	   "Send enabled %u, medium %u, default address %u, Send enabled after %u, done %u\n",
	   V(0), V(1), V(2), V(3), V(4), V(5), V(7), V(8), V(9));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4) && V(5) && V(7) && !V(8) && V(9));

    /* MailboxSendControl */
    step(40);
    printf("send control: menu %u, triggers %u, dialog %u, transaction %u, body wanted %u (out %u flags %x)\n",
	   V(0), V(1), V(2), V(3), V(4), V(6), V(8));
    CHECK(V(0) && V(1) && V(2) && V(3) && V(4));
    for (int tries = 0; tries < 50; tries++) {
	step(41);
	if (V(2) && V(0))
	    break;
	TimerSleep(6);
    }
    printf("send control: done %u, body made %u, registered %u, output told %u (calls %u, trans %u, types %u, def %u)\n",
	   V(0), V(1), V(2), V(3), V(14), V(5), V(6), V(7));
    CHECK(V(0) && V(1) && V(2) && V(3));

    printf("geode checks: %u, failed %u\n", st->MBU_checks, st->MBU_fails);
    CHECK(!st->MBU_fails);
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
