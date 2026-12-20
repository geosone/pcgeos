/*
 * test_cdaudio.c -- the CD audio library (Library/Breadbox/CDAudio,
 * cdaudio.geo) and its driver (Library/Breadbox/CDADOS, cdados.geo)
 * on a mock CD drive: the disk is a text file that GEOS_CDAUDIO_MOCK names
 * (cdados.h), the drive "D".  Nothing touches a real drive.
 *
 *   1  no drive: no MSCDEX, no mock; the library falls back to its demo
 *      mode (version 0, no tracks, nothing playing)
 *   2  the mock disk: version, drives and letter, the drive status, the
 *      length, the tracks (types, starts, the lead-out), the UPC; play a
 *      range and follow the head across a track change (the mock runs
 *      faster than real time), play to the end, pause and resume, stop,
 *      the volume round trip, lock, eject, a changed disk (the file
 *      rewritten, the tray closed)
 *   3  dos32 only: the same library through MSCDEX (a stand-in behind
 *      INT 2Fh, ../Common/fakemscdex.c): the drive, the disk and play/pause/
 *      resume/stop reach it
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <cdlib.h>
#include "../Common/fakemscdex.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char cdados_geode[];
extern const unsigned long cdados_geode_size;
extern const unsigned char cdaudio_geode[];
extern const unsigned long cdaudio_geode_size;
extern const unsigned char ansic_geode[];
extern const unsigned long ansic_geode_size;
extern const unsigned char math_geode[];
extern const unsigned long math_geode_size;
extern const unsigned char ui_geode[];
extern const unsigned long ui_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], mockPath[300], sep = '/';

static void Put(const char *rel, const void *data, unsigned long size)
{
    char path[300], *p;
    ghal_file *f;
    size_t done = 0;

    sprintf(path, "%s%c%s", top, sep, rel);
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

static void WriteDisk(const char *text)
{
    ghal_file *f;
    size_t done = 0;

    CHECK(ghal_fs_open(mockPath, GHAL_FS_WRITE | GHAL_FS_CREATE |
				     GHAL_FS_TRUNCATE, &f) == GHAL_OK);
    ghal_fs_write(f, text, strlen(text), &done);
    ghal_fs_close(f);
}

/* the library's routines by entry number (cdaudio32.gp) */
enum {
    CDE_CDLib_Reset_Valid_Flags,
    CDE_MSCDEX_Get_Version,
    CDE_MSCDEX_Get_Drives,
    CDE_MSCDEX_Get_Drive_Letter,
    CDE_CD_Drive_Set,
    CDE_CD_Drive_Reset,
    CDE_CD_Drive_Get_Status,
    CDE_CD_Drive_Get_Change,
    CDE_CD_Drive_Get_Volume,
    CDE_CD_Drive_Set_Volume,
    CDE_CD_Drive_Lock,
    CDE_CD_Drive_Door,
    CDE_CD_Drive_Dos_Open,
    CDE_CD_Drive_Dos_Close,
    CDE_CD_Get_UPC,
    CDE_CD_Get_Length,
    CDE_CD_Get_Tracks,
    CDE_CD_Get_Track_Type,
    CDE_CD_Get_Track_Start,
    CDE_CD_Get_Play_Position,
    CDE_CD_Get_Play_Status,
    CDE_CD_Play_Position,
    CDE_CD_Play_Stop,
    CDE_CD_Play_Resume,
};
static GeodeHandle cda;
#define CD(name) ((__typeof__(&name)) ProcGetLibraryEntry(cda, CDE_##name))

/* a text file of the mock drive: four tracks of six seconds, the third a
 * data track, 20 times faster than real time (a track in 0.3 s) */
#define DISK4 "drive D\nspeed 20\nupc 12345678901234\n" \
	      "audio 6\naudio 6\ndata 6\naudio 6\n"
#define DISK2 "drive D\nspeed 20\naudio 10\naudio 10\n"

/* Red Book positions of the tracks of DISK4 (0:02:00 is sector 0) */
#define T1	0x000200
#define T2	0x000800
#define T3	0x000e00
#define T4	0x001400
#define END4	0x001a00

static void Sleep(unsigned ms)
{
    TimerSleep((ms * 60 + 999) / 1000);
}

/* the track number (BCD decoded by the library) of the play position */
static int Track(void)
{
    return (int) (CD(CD_Get_Play_Position)(0) >> 24 & 0xff);
}

/* wait until the head is in the track, up to a few seconds */
static int WaitTrack(int t)
{
    int i;

    for (i = 0; i < 100; i++) {
	if (Track() == t)
	    return 1;
	Sleep(50);
    }
    return 0;
}

static int WaitStopped(void)
{
    int i;

    for (i = 0; i < 100; i++) {
	if (CD(CD_Get_Play_Status)() == -1)
	    return 1;
	Sleep(50);
    }
    return 0;
}

static void NoDrive(void)
{
    CHECK(CD(MSCDEX_Get_Version)() == 0);
    CHECK(CD(CD_Get_Tracks)() == 0);
    CHECK(CD(CD_Get_Play_Status)() == -1);
    CHECK(CD(CD_Get_Length)() == 0);
    CHECK(CD(CD_Get_Track_Type)(1) == 0);
    CHECK(CD(CD_Get_Track_Start)(1) == 0);
    CHECK(CD(CD_Play_Position)(T1, 0) == 0);	/* demo mode: ignored */
    CHECK(CD(CD_Get_Play_Position)(0) == 0);
    CHECK(CD(CD_Drive_Get_Status)() & CD_STATUS_DRIVE_EMPTY);
}

static void Disk(void)
{
    sbyte st;
    int i;
    sdword p, q;

    CHECK(CD(MSCDEX_Get_Version)() == 0x0206);
    CHECK(CD(MSCDEX_Get_Drives)() == 1);
    CHECK(CD(MSCDEX_Get_Drive_Letter)(0) == 'D' - 'A');
    CHECK(CD(CD_Drive_Set)('D' - 'A') == 0);
    CHECK(CD(CD_Drive_Set)('E' - 'A') == -1);
    /* the drive: Red Book, audio, volume; the door shut, not locked */
    i = CD(CD_Drive_Get_Status)();
    CHECK(i == (CD_STATUS_SUPPORTS_RED_BOOK | CD_STATUS_SUPPORTS_AUDIO |
		CD_STATUS_SUPPORTS_VOLUME | CD_STATUS_DOOR_NOT_LOCKED));
    CHECK(CD(CD_Drive_Dos_Open)() == -1);
    /* the disk */
    CHECK(CD(CD_Get_Length)() == END4);
    CHECK(CD(CD_Get_Tracks)() == 4);
    CHECK(CD(CD_Get_Track_Type)(1) == 1);
    CHECK(CD(CD_Get_Track_Type)(3) == 2);		/* data */
    CHECK(CD(CD_Get_Track_Type)(4) == 1);
    CHECK(CD(CD_Get_Track_Type)(5) == 0);
    CHECK(CD(CD_Get_Track_Start)(1) == T1);
    CHECK(CD(CD_Get_Track_Start)(2) == T2);
    CHECK(CD(CD_Get_Track_Start)(3) == T3);
    CHECK(CD(CD_Get_Track_Start)(4) == T4);
    CHECK(CD(CD_Get_Track_Start)(5) == END4);		/* the lead-out */
    /* the UPC: 12345678901234 */
    for (i = 0; i < 14; i++)
	CHECK(CD(CD_Get_UPC)((byte) i, i != 0) == (byte) ((i + 1) % 10));
    CHECK(CD(CD_Get_Play_Status)() == -1);		/* nothing playing */

    /* play track 2 to the start of track 3: the head moves, ends there */
    CHECK(CD(CD_Play_Position)(T2, T3) == -1);
    CHECK(CD(CD_Get_Play_Status)() == 0);
    CHECK(WaitTrack(2));
    CHECK(WaitStopped());
    p = CD(CD_Get_Play_Position)(1);
    CHECK((p >> 16 & 0xff) == 0 && (p >> 8 & 0xff) >= 13 &&
	  (p >> 8 & 0xff) <= 14);			/* at the end: 0:14 */

    /* play from the start of track 1 to the end: across the tracks */
    CHECK(CD(CD_Play_Position)(T1, 0) == -1);
    CHECK(WaitTrack(1));
    CHECK(WaitTrack(2));
    CHECK(WaitTrack(3));
    CHECK(WaitTrack(4));
    CHECK(WaitStopped());

    /* pause: the head stands, 1 reported; resume goes on; stop ends it */
    CHECK(CD(CD_Play_Position)(T1, END4) == -1);
    Sleep(150);
    CHECK(CD(CD_Get_Play_Status)() == 0);
    CD(CD_Play_Stop)(1);				/* pause */
    st = CD(CD_Get_Play_Status)();
    CHECK(st == 1);
    p = CD(CD_Get_Play_Position)(1);
    Sleep(300);
    q = CD(CD_Get_Play_Position)(1);
    CHECK(p == q);					/* it stood */
    CHECK(CD(CD_Play_Resume)() == -1);
    CHECK(CD(CD_Get_Play_Status)() == 0);
    Sleep(300);
    q = CD(CD_Get_Play_Position)(1);
    CHECK(q != p);					/* it went on */
    CD(CD_Play_Stop)(0);				/* stop */
    CHECK(CD(CD_Get_Play_Status)() == -1);
    CHECK(CD(CD_Play_Position)(T4, T3) == -1);	/* stop < start: to the end */
    CHECK(WaitTrack(4));
    CHECK(WaitStopped());

    /* the volume goes to the drive and back */
    CHECK(CD(CD_Drive_Get_Volume)(0) == 255);
    CD(CD_Drive_Set_Volume)(0, 100);
    CD(CDLib_Reset_Valid_Flags)();
    CHECK(CD(CD_Drive_Get_Volume)(0) == 100);
    CHECK(CD(CD_Drive_Get_Volume)(1) == 255);

    /* lock: the "not locked" bit goes */
    CD(CD_Drive_Lock)(1);
    CHECK(!(CD(CD_Drive_Get_Status)() & CD_STATUS_DOOR_NOT_LOCKED));
    CD(CD_Drive_Lock)(0);
    CHECK(CD(CD_Drive_Get_Status)() & CD_STATUS_DOOR_NOT_LOCKED);
    CHECK(CD(CD_Drive_Get_Change)() == 1);		/* the first look */
    CHECK(CD(CD_Drive_Get_Change)() == 0);

    /* eject: the drive empty, no disk; a new disk, the tray closed */
    CD(CD_Drive_Door)(0);
    i = CD(CD_Drive_Get_Status)();
    CHECK((i & CD_STATUS_DRIVE_EMPTY) && (i & CD_STATUS_DOOR_OPEN));
    CHECK(CD(CD_Get_Length)() == 0);
    CHECK(CD(CD_Get_Tracks)() == 0);
    WriteDisk(DISK2);
    CD(CD_Drive_Door)(1);
    i = CD(CD_Drive_Get_Status)();
    CHECK(!(i & CD_STATUS_DRIVE_EMPTY) && !(i & CD_STATUS_DOOR_OPEN));
    CHECK(CD(CD_Drive_Get_Change)() == 1);		/* another disk */
    CHECK(CD(CD_Get_Length)() == 0x001600);		/* 2 x 10 s + 2:00 */
    CHECK(CD(CD_Get_Tracks)() == 2);
    CHECK(CD(CD_Get_Track_Type)(1) == 1 && CD(CD_Get_Track_Type)(2) == 1);
    CHECK(CD(CD_Get_Track_Start)(2) == 0x000c00);
    CD(CD_Drive_Dos_Close)();
    CD(CD_Drive_Reset)();
}

#ifdef __DJGPP__
/* the library through MSCDEX: the stand-in's drive D (six tracks of 3:00) */
static void Mscdex(void)
{
    sdword t;

    CHECK(CD(MSCDEX_Get_Version)() == 0x0206);
    CHECK(CD(MSCDEX_Get_Drives)() == 1);
    CHECK(CD(MSCDEX_Get_Drive_Letter)(0) == FAKECD_DRIVE);
    CHECK(CD(CD_Get_Tracks)() == 0);			/* before the length */
    t = CD(CD_Get_Length)();
    CHECK(t == 0x120200);				/* 6 x 3:00 + 0:02:00 */
    CHECK(CD(CD_Get_Tracks)() == FAKECD_TRACKS);
    CHECK(CD(CD_Get_Track_Type)(1) == 1);
    CHECK(CD(CD_Get_Track_Start)(2) == 0x030200);
    CHECK(CD(CD_Play_Position)(0x000200, 0x030200) == -1);
    CHECK(fakeCd.plays == 1 && fakeCd.state == 1);
    CHECK(CD(CD_Get_Play_Status)() == 0);
    FakeCdAdvance(75 * 60);
    t = CD(CD_Get_Play_Position)(1);			/* a minute on: 1:02:00 */
    CHECK((t >> 16 & 0xff) == 1 && (t >> 8 & 0xff) == 2);
    CD(CD_Play_Stop)(1);
    CHECK(fakeCd.state == 2 && CD(CD_Get_Play_Status)() == 1);
    CHECK(CD(CD_Play_Resume)() == -1);
    CHECK(fakeCd.state == 1);
    CD(CD_Play_Stop)(0);
    CHECK(fakeCd.state == 0 && CD(CD_Get_Play_Status)() == -1);
    CD(CD_Drive_Door)(0);
    CHECK(fakeCd.ejects == 1);
    CD(CD_Drive_Door)(1);
    CHECK(fakeCd.closeTrays == 1);
}
#endif

static GeodeHandle LoadLib(void)
{
    GeodeLoadError e;
    GeodeHandle h;

    FileSetStandardPath(SP_SYSTEM);
    h = GeodeUseLibrary("cdaudio.geo", 0, 0, &e);
    if (!h)
	printf("cdaudio.geo: GeodeLoadError %d\n", (int) e);
    return h;
}

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;

    (void) argc;
    setvbuf(stdout, NULL, _IONBF, 0);
    strncpy(top, argv[0], sizeof(top) - 8);
    top[sizeof(top) - 8] = 0;
    slash = strrchr(top, '/');
    if (!slash || (strrchr(top, '\\') && strrchr(top, '\\') > slash))
	slash = strrchr(top, '\\');
    if (slash) {
	sep = *slash;
	slash[1] = 0;
    } else
	top[0] = 0;
    strcat(top, "GCDATOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/SOUND", NULL, 0);
    Put("SYSTEM/cdaudio.geo", cdaudio_geode, cdaudio_geode_size);
    Put("SYSTEM/ansic.geo", ansic_geode, ansic_geode_size);
    Put("SYSTEM/math.geo", math_geode, math_geode_size);
    Put("SYSTEM/ui.geo", ui_geode, ui_geode_size);
    Put("SYSTEM/SOUND/cdados.geo", cdados_geode, cdados_geode_size);
    Put("geos.ini", "[ui]\r\n", 6);
    sprintf(mockPath, "%s%cmock.cd", top, sep);
    WriteDisk(DISK4);
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);

    /* 1: no drive */
    cda = LoadLib();
    CHECK(cda != 0);
    if (!cda)
	return 1;
    NoDrive();
    GeodeFreeLibrary(cda);

    /* 2: the mock disk */
    setenv("GEOS_CDAUDIO_MOCK", mockPath, 1);
    cda = LoadLib();
    CHECK(cda != 0);
    if (cda) {
	Disk();
	GeodeFreeLibrary(cda);
    }
    unsetenv("GEOS_CDAUDIO_MOCK");

#ifdef __DJGPP__
    /* 3: MSCDEX */
    if (FakeMscdexStart()) {
	cda = LoadLib();
	CHECK(cda != 0);
	if (cda) {
	    Mscdex();
	    GeodeFreeLibrary(cda);
	}
	FakeMscdexStop();
    } else {
	printf("no real-mode callbacks: skipped\n");
	CHECK(0);
    }
#endif
    if (fails)
	printf("%d FAILED\n", fails);
    else
	printf("all passed\n");
    return fails != 0;
}
