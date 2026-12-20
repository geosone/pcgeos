/*
 * test_bbxcd.c -- the Breadbox CD Player (Appl/Breadbox/bbxcd, bbxcd.geo)
 * on the CD audio library (cdaudio.geo) and its driver (cdados.geo), on the
 * file-backed mock drive (GEOS_CDAUDIO_MOCK, Library/Breadbox/CDADOS/
 * cdados.h): started as the UI starts an application (booted with the Motif
 * specific UI on the host video driver, "[ui] execOnStartup = bbxcd").  The
 * test driver bcdtest (Geode/bcdtest.goc), a process of its own, presses the
 * triggers of the player; what the player did is read off the drive through
 * the library (Port32/ABI.md 13eh).  Nothing touches a real drive.
 *
 *   - Play plays the disk (the drive is playing, the head in track 1);
 *   - Fwd goes to the next track, Rew back to the previous one;
 *   - Stop stops it;
 *   - Eject takes the disk out (the drive is empty), the disk put in again
 *     is found and played again;
 *   - the end of the disk stops the drive.
 */
#define _GNU_SOURCE		/* (setenv) */
#include "kernelC.h"
#include <initfile.h>
#include <sysstats.h>
#include <system.h>
#include "ghal.h"
#include <cdlib.h>
#include <cdados.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BC_EMBEDDED(X) \
    X(ui) X(motif) X(hostvid) X(vidmem) X(styles) X(text) X(ruler) \
    X(color) X(spool) X(math) X(ansic) X(compress) X(sound) X(stream) \
    X(cdados) X(cdaudio) X(bbxcd) X(bcdtest)
#define BC_DECL(n) extern const unsigned char n##_geode[]; \
    extern const unsigned long n##_geode_size;
BC_EMBEDDED(BC_DECL)
extern const unsigned char berkeley_fnt[];
extern const unsigned long berkeley_fnt_size;

/* as bcdtest.goc */
typedef struct {
    GeodeHandle	BCTS_process;
    word	BCTS_attached;
    word	BCTS_vals[16];
} BCDState;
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

/* until cond, up to 20 s */
#define UNTIL(cond) \
    do { int n_; for (n_ = 0; n_ < 400 && !(cond); n_++) { Dlg(); TimerSleep(3); } \
    } while (0)

static char top[260], mockPath[300], sep = '/';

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

static BCDState *st;
static void (*step)(word);

/* a box of the player (the player makes its database on the first start and
 * tells so in a box the process waits at) can come at any time, also late on
 * a slow host: answered whenever the test waits */
static void Dlg(void)
{
    if (step) {
	step(2);
    }
}
#define V(i)	(st->BCTS_vals[i])

/*
 * What the player did is read off the drive through the driver (cdados.geo)
 * with requests of the test'"'"'s own: the library of the player keeps one set
 * of buffers for one user, the test must not use it while the player does.
 */
static GeodeHandle cdDriver;

static word Request(byte function, void *data, word size)
{
    DriverInfoStruct *dis = GeodeInfoDriver(cdDriver);
    DriverRegs r;
    CDARequest rq;

    memset(&rq, 0, sizeof(rq));
    rq.size = 0x1a;
    rq.function = function;
    rq.values.table.length = size;
    memset(&r, 0, sizeof(r));
    r.DR_cx = 'D' - 'A';
    r.DR_farPtr = &rq;
    r.DR_dsSi = data;
    r.DR_dx = size;
    (void) DriverCall(dis, CDA_CALL_DRIVER, &r);
    return rq.status;
}

/* four audio tracks of 30 s, 4 times faster than real time (7.5 s each) */
#define DISK "drive D\nspeed 4\nupc 12345678901234\n" \
	     "audio 30\naudio 30\naudio 30\naudio 30\n"

static void WriteDisk(const char *text)
{
    ghal_file *f;
    size_t done = 0;

    CHECK(ghal_fs_open(mockPath, GHAL_FS_WRITE | GHAL_FS_CREATE |
				     GHAL_FS_TRUNCATE, &f) == GHAL_OK);
    ghal_fs_write(f, text, strlen(text), &done);
    ghal_fs_close(f);
}

/* the track the head is in (1 ...) */
static int Track(void)
{
    byte q[11] = { 12 };

    Request(CDA_RQ_IOCTL_INPUT, q, sizeof(q));
    return (q[2] >> 4) * 10 + (q[2] & 15);
}

/* the disk time of the head in seconds */
static int DiskSeconds(void)
{
    byte q[11] = { 12 };

    Request(CDA_RQ_IOCTL_INPUT, q, sizeof(q));
    return q[8] * 60 + q[9];
}

/* 0 playing, 1 paused, -1 stopped */
static int Status(void)
{
    byte s[11] = { 15 };
    word st = Request(CDA_RQ_IOCTL_INPUT, s, sizeof(s));

    if (s[1] == 1)
	return 1;
    return (st & CDA_ST_BUSY) ? 0 : -1;
}

static int Playing(void)
{
    return Status() == 0;
}

/* a trigger of the player pressed (a step of the driver), tried again while
 * it is not usable: the player changes its moniker after a command */
static void Press(word s)
{
    int n;

    for (n = 0; n < 400; n++) {
	step(s);
	if (V(0))
	    return;
	Dlg();
	TimerSleep(3);
    }
    CHECK(0);
}

/* the device status word: door, locked, empty */
static dword DriveStatus(void)
{
    byte s[5] = { 6 };

    Request(CDA_RQ_IOCTL_INPUT, s, sizeof(s));
    return s[1] | s[2] << 8 | (dword) s[3] << 16;
}

/* the disk: tracks, the lead-out in Red Book (min<<16 | sec<<8 | frames) */
static dword Length(int *tracks)
{
    byte d[7] = { 10 };

    Request(CDA_RQ_IOCTL_INPUT, d, sizeof(d));
    *tracks = d[2];
    return d[3] | d[4] << 8 | (dword) d[5] << 16;
}

static void CloseTray(void)
{
    byte c[1] = { 5 };

    Request(CDA_RQ_IOCTL_OUTPUT, c, sizeof(c));
}

/* Play pressed until the drive plays: right after Stop (or a new disk) the
 * player swaps the moniker of the Play trigger (not usable, then usable
 * again through the application queue) and a press in between is lost, as it
 * is for a user; a press while the drive plays would be Pause, so not then */
static void PlayIt(void)
{
    int n, k;

    for (n = 0; n < 10 && Status() == -1; n++) {
	Press(4);
	for (k = 0; k < 30 && Status() == -1; k++) {
	    Dlg();
	    TimerSleep(3);
	}
    }
}

int main(int argc, char **argv)
{
    static const char ini[] =
	"[ui]\r\ngeneric = ui\r\nspecific = motif\r\n"
	"execOnStartup = bbxcd\r\n"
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
	/* (never the host's printers; no sound) */
	"[spool]\r\nhostPrinters = false\r\n";
    GeodeLoadError e;
    char *slash;
    GeodeHandle app, drv;
    struct { word callerID; optr ackOD; } dp = { 0, 0 };
    int i, t;
    dword d;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
#ifdef __linux__
    setenv("GEOS_DISPLAY", "window", 1);
#endif
    setenv("GEOS_AUDIO", "null", 1);
    strncpy(top, argv[0], sizeof(top) - 16);
    top[sizeof(top) - 16] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	strcpy(slash + 1, "BBCDTOP");
    } else
	strcpy(top, "BBCDTOP");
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
    Put("SYSTEM/SOUND", NULL, 0);
    Put("SYSTEM/SOUND/cdados.geo", cdados_geode, cdados_geode_size);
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
#define BC_REG(n) GeodeRegisterImage(#n, n##_geode, n##_geode_size);
    BC_EMBEDDED(BC_REG)

    /* the disk before the driver finds out whether there is a drive */
    snprintf(mockPath, sizeof(mockPath), "%s%cmock.cd", top, sep);
    WriteDisk(DISK);
    setenv("GEOS_CDAUDIO_MOCK", mockPath, 1);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    CHECK(SysGetInfo(SGIT_UI_PROCESS) != 0);
    WAIT_FOR(Find("bbxcd   "));
    app = Find("bbxcd   ");
    printf("bbxcd   : %s\n", app ? "loaded" : "NOT LOADED");
    CHECK(app != 0);
    if (!app)
	return 1;
    drv = GeodeLoad("bcdtest", GA_PROCESS, GA_LIBRARY, 0, 0, &e);
    CHECK(drv != 0);
    if (!drv) {
	printf("GeodeLoad error %d\n", (int) e);
	return 1;
    }
    st = ProcGetLibraryEntry(drv, 0);
    step = (void (*)(word)) ProcGetLibraryEntry(drv, 1);
    WAIT_FOR(st->BCTS_attached);
    for (i = 0; i < 1500; i++) {
	TimerSleep(10);
	step(1);
	if (V(1))
	    break;
    }
    printf("up: app %u, primary %u, dialogs %u\n", V(0), V(1), V(2));
    CHECK(V(0) && V(1));
    if (V(2)) {
	step(2);
	printf("answered %u dialogs\n", V(0));
    }
    cdDriver = Find("cdados  ");
    CHECK(cdDriver != 0 && Find("cdaudio ") != 0);
    if (!cdDriver)
	return 1;

    /* the library the player uses sees the drive and the disk */
    CHECK(Length(&i) == 0x020200 && i == 4);		/* 4 x 30 s + 0:02:00 */
    CHECK(!Playing());

    /* Play: the disk plays from the first track */
    PlayIt();
    UNTIL(Playing());
    printf("play: status %d, track %d\n", Status(), Track());
    CHECK(Playing());
    UNTIL(Track() == 1);
    CHECK(Track() == 1);
    /* the head moves on in the track */
    TimerSleep(120);
    CHECK(Playing());
    t = DiskSeconds();
    printf("disk time: %d s\n", t);
    CHECK(t >= 4);					/* 2 s lead-in + a few */
    /* Fwd: the next track */
    Press(5);
    UNTIL(Track() == 2);
    printf("fwd: track %d\n", Track());
    CHECK(Track() == 2 && Playing());
    Press(5);
    UNTIL(Track() == 3);
    CHECK(Track() == 3 && Playing());
    /* Rew: back */
    Press(6);
    UNTIL(Track() == 2);
    printf("rew: track %d\n", Track());
    CHECK(Track() == 2 && Playing());
    /* Stop */
    Press(8);
    UNTIL(!Playing());
    printf("stop: status %d\n", Status());
    CHECK(Status() == -1);
    /* Play again, then Eject: the disk is out, the drive empty */
    PlayIt();
    UNTIL(Playing());
    CHECK(Playing());
    Press(9);
    UNTIL(DriveStatus() & CD_STATUS_DRIVE_EMPTY);
    d = DriveStatus();
    printf("eject: drive status %04x\n", (unsigned) d);
    CHECK((d & CD_STATUS_DRIVE_EMPTY) && (d & CD_STATUS_DOOR_OPEN));
    CHECK(!Playing());
    /* a disk of two tracks put in, the tray closed: the player reads it */
    WriteDisk("drive D\nspeed 4\naudio 30\naudio 30\n");
    CloseTray();
    TimerSleep(60);
    CHECK(Length(&i) == 0x010200 && i == 2);		/* 60 s + 0:02:00 */
    PlayIt();
    UNTIL(Playing());
    CHECK(Playing());
    /* the end of the disk: the head stops there */
    UNTIL(!Playing());
    printf("end of the disk: status %d\n", Status());
    CHECK(Status() == -1);

    TimerSleep(30);
    step(20);
    WAIT_FOR(!Find("bbxcd   "));
    printf("quit: gone %u\n", !Find("bbxcd   "));
    CHECK(!Find("bbxcd   "));
    CObjMessageP(MF_FORCE_QUEUE, ConstructOptr(drv, 0), KMSG_META_DETACH,
		 &dp, sizeof(dp), NULL, 0);
    WAIT_FOR(!Find("bcdtest "));
    WAIT_FOR(!Find("ui      "));
    CHECK(!Find("ui      "));
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
