/*
 * test_cdrom.c -- the CD-ROM library (Library/CDRom, cdrom.geo): the
 * MSCDEX calls of INT 2Fh through the GHAL.
 *
 * Where the host has no MSCDEX (everywhere but dos32) the library finds
 * no drive: no drives, no version, the requests fail with "drive not
 * ready", the Red Book conversion works.  On dos32 (DJGPP) the test puts
 * a stand-in for MSCDEX and a drive with an audio disk of six tracks
 * (Port32/Tests/Common/fakemscdex.c) behind INT 2Fh and runs every call:
 * the drives, the version, the drive check, the file names, the volume
 * descriptors, the sectors read; the control blocks of IOCTL input
 * (device status, disk and track info, the head, the Q channel, the
 * audio status and channels, the sector and volume size) and output
 * (eject, close tray, lock, reset, the audio channels); play, stop
 * (pause), resume and seek; CDPlayTrack from track to track and to the
 * end of the disk; the long read.
 */
#define _GNU_SOURCE
#include "kernelC.h"
#include "ghal.h"
#include <cdrom.h>
#include "../Common/fakemscdex.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern const unsigned char cdrom_geode[];
extern const unsigned long cdrom_geode_size;

static int fails;
#define CHECK(c) \
    do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } \
    } while (0)

static char top[260], sep = '/';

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

/* the library's routines by entry number (cdrom32.gp) */
enum {
    CDE_CDGetDriveNumbers,
    CDE_CDGetDriveList,
    CDE_CDGetCopyright,
    CDE_CDGetAbstract,
    CDE_CDGetBibliography,
    CDE_CDGetVTOC,
    CDE_CDGetDiskRead,
    CDE_CDGetDiskWrite,
    CDE_CDGetDriveCheck,
    CDE_CDGetExtenVersion,
    CDE_CDGetDriveLetters,
    CDE_CDGetVolDescriptor,
    CDE_CDGetDirectoryEntry,
    CDE_CDInit,
    CDE_CDInputFlush,
    CDE_CDOutputFlush,
    CDE_CDDeviceOpen,
    CDE_CDDeviceClose,
    CDE_CDReadAddressDeviceHeader,
    CDE_CDHeadLocation,
    CDE_CDAudioChannelInfo,
    CDE_CDReadDriveBytes,
    CDE_CDDeviceStatus,
    CDE_CDSectorSize,
    CDE_CDVolumeSize,
    CDE_CDMediaChanged,
    CDE_CDAudioDiskInfo,
    CDE_CDAudioTrackInfo,
    CDE_CDQChannelInfo,
    CDE_CDSubChannelInfo,
    CDE_CDUpcCode,
    CDE_CDAudioStatus,
    CDE_CDIOCTLInput,
    CDE_CDIOCTLOutput,
    CDE_CDEjectDisk,
    CDE_CDLockDoor,
    CDE_CDResetDrive,
    CDE_CDAudioChannelControl,
    CDE_CDCloseTray,
    CDE_CDSeek,
    CDE_CDPlayAudio,
    CDE_CDStopAudio,
    CDE_CDResumeAudio,
    CDE_CDReadLong,
    CDE_CDReadLongPrefetch,
    CDE_CDWriteLong,
    CDE_CDWriteLongVerify,
    CDE_ConvertRedBookToAbsolute,
    CDE_Int2f,
    CDE_CDPlayTrack,
};
static GeodeHandle cdrom;
#define CD(name) ((__typeof__(&name)) ProcGetLibraryEntry(cdrom, CDE_##name))

#define NOT_READY	(CDS_ERROR | DRIVE_NOT_READY)

#ifndef __DJGPP__
static void NoDrive(void)
{
    word first = 99, ver;
    char buf[64];
    CDRegs r;
    DevStat dev;
    DiskInfo disk;

    CHECK(CD(CDGetDriveNumbers)(&first) == 0 && first == 0);
    CHECK(CD(CDGetExtenVersion)() == 0);
    CHECK(!CD(CDGetDriveCheck)(3));
    CHECK(CD(CDGetCopyright)(3, buf) == CD_NOT_INSTALLED);
    CHECK(CD(CDGetDriveLetters)((byte *) buf, 26) == CD_NOT_INSTALLED);
    ver = 0;
    CHECK(CD(CDGetVTOC)(3, 0, buf, &ver) == CD_NOT_INSTALLED);
    memset(&dev, 0, sizeof(dev));
    CHECK(CD(CDDeviceStatus)(3, &dev) == NOT_READY);
    memset(&disk, 0, sizeof(disk));
    CHECK(CD(CDAudioDiskInfo)(3, &disk) == NOT_READY);
    CHECK(CD(CDStopAudio)(3) == NOT_READY);
    CHECK(CD(CDPlayAudio)(3, RED_BOOK_MODE, 0, 100) == NOT_READY);
    CHECK(CD(CDEjectDisk)(3) == NOT_READY);
    CHECK(CD(CDPlayTrack)(3, 1, 7) == NOT_READY);
    memset(&r, 0, sizeof(r));
    r.ax = CD_GET_DRIVE_NUMBER;
    CHECK(CD(Int2f)(&r, NULL, 0));
}
#endif

static void RedBook(void)
{
    /* frame, second, minute: 4500 * minutes + 75 * seconds + frames - 150 */
    CHECK(CD(ConvertRedBookToAbsolute)(0x00000200) == 0);	/* 0:02:00 */
    CHECK(CD(ConvertRedBookToAbsolute)(0x00010000) == 4350);	/* 1:00:00 */
    CHECK(CD(ConvertRedBookToAbsolute)(0x0003051e) == 3 * 4500 + 5 * 75 +
	  30 - 150);
    CHECK(CD(ConvertRedBookToAbsolute)(0x004a0000) == 74 * 4500 - 150);
}

#ifdef __DJGPP__
#define D	FAKECD_DRIVE

static void Meta(void)
{
    word first = 0, type = 99;
    byte letters[26];
    char s[64];
    byte vtoc[2048], sect[4096];
    CDRegs r;
    byte list[5];
    int i;

    CHECK(CD(CDGetDriveNumbers)(&first) == 1 && first == D);
    CHECK(CD(CDGetExtenVersion)() == 0x0206);
    CHECK(CD(CDGetDriveCheck)(D));
    CHECK(!CD(CDGetDriveCheck)(D + 1));
    memset(letters, 0xff, sizeof(letters));
    CHECK(CD(CDGetDriveLetters)(letters, sizeof(letters)) == 0);
    CHECK(letters[0] == D);
    CHECK(CD(CDGetDriveList)(list, sizeof(list)) == 0);
    CHECK(CD(CDGetCopyright)(D, s) == 0 && !strcmp(s, "COPYRIGHT.TXT"));
    CHECK(CD(CDGetAbstract)(D, s) == 0 && !strcmp(s, "ABSTRACT.TXT"));
    CHECK(CD(CDGetBibliography)(D, s) == 0 && !strcmp(s, "BIBLIO.TXT"));
    CHECK(CD(CDGetCopyright)(D + 1, s) != 0);	/* not a CD-ROM drive */
    CHECK(CD(CDGetVTOC)(D, 0, vtoc, &type) == 0 && type == 1 &&
	  !memcmp(vtoc + 1, "CD001", 5));
    CHECK(CD(CDGetVTOC)(D, 1, vtoc, &type) == 0 && type == 0xff);
    /* 2 sectors, a buffer of more than the library's block (4096) */
    CHECK(CD(CDGetDiskRead)(D, 16, 2, sect) == 0);
    for (i = 0; i < 4096; i++)
	if (sect[i] != (byte) (16 + i / 2048 + i)) {
	    CHECK(0);
	    break;
	}
    {
	static byte big[3 * 2048];

	CHECK(CD(CDGetDiskRead)(D, 5, 3, big) == 0);
	CHECK(big[5000] == (byte) (5 + 5000 / 2048 + 5000));
    }
    CHECK(CD(CDGetDiskWrite)(D, 0, 1, sect) != 0);	/* reserved */
    /* the generic call: a buffer at ES:BX; an unknown function */
    memset(&r, 0, sizeof(r));
    r.ax = CD_DRIVE_LETTERS;
    memset(letters, 0, sizeof(letters));
    CHECK(!CD(Int2f)(&r, letters, 26) && letters[0] == D);
    memset(&r, 0, sizeof(r));
    r.ax = 0x1520;
    CHECK(CD(Int2f)(&r, NULL, 0) && r.ax == 1);
    CHECK(CD(CDGetDirectoryEntry)(D, 0, "\\MUSIC", sect) == 0 && sect[0] == 34);
}

static void Status(void)
{
    DevStat dev;
    DiskInfo disk;
    TnoInfo t;
    SectSize ss;
    VolSize vs;
    MedChng mc;
    Raddr ra;
    word st;

    memset(&dev, 0, sizeof(dev));
    st = CD(CDDeviceStatus)(D, &dev);
    CHECK((st & CDS_DONE) && !(st & CDS_ERROR));
    CHECK((dev.Parameters & DTS_HSG_REDBOOK) && !(dev.Parameters & DTS_DISK_ABSENT));
    CHECK(!(dev.Parameters & DTS_DOOR_OPEN));
    memset(&disk, 0, sizeof(disk));
    st = CD(CDAudioDiskInfo)(D, &disk);
    CHECK(!(st & CDS_ERROR) && disk.LowTrackNum == 1 &&
	  disk.HiTrackNum == FAKECD_TRACKS);
    /* the lead-out, Red Book: 6 * 3 minutes after 0:02:00 */
    CHECK(disk.LeadOut == 0x00120200UL &&
	  CD(ConvertRedBookToAbsolute)(disk.LeadOut) ==
	  FAKECD_TRACKS * FAKECD_TRACK_SECTORS);
    memset(&t, 0, sizeof(t));
    CHECK(!(CD(CDAudioTrackInfo)(D, 3, &t) & CDS_ERROR));
    CHECK(t.TrackNum == 3 &&
	  CD(ConvertRedBookToAbsolute)(t.StartPoint) == FakeCdTrackStart(3) &&
	  t.TrackControl == 0);
    CHECK((CD(CDAudioTrackInfo)(D, 9, &t) & CDS_ERROR));
    memset(&ss, 0, sizeof(ss));
    CHECK(!(CD(CDSectorSize)(D, &ss) & CDS_ERROR) && ss.SS_sectorSize == 2048);
    memset(&vs, 0, sizeof(vs));
    CHECK(!(CD(CDVolumeSize)(D, &vs) & CDS_ERROR) &&
	  vs.VolumeSize == FAKECD_TRACKS * FAKECD_TRACK_SECTORS);
    memset(&mc, 0, sizeof(mc));
    CHECK(!(CD(CDMediaChanged)(D, &mc) & CDS_ERROR) && mc.CDMedia == MEDIA_NOT_CHANGED);
    memset(&ra, 0xff, sizeof(ra));
    CHECK(!(CD(CDReadAddressDeviceHeader)(D, &ra) & CDS_ERROR) && ra.HeaderAddress == 0);
}

static void Play(void)
{
    AudStat as;
    Qinfo q;
    LocHead lh;
    AudInfo ai;
    word st;
    dword abs2 = FakeCdTrackStart(2);

    /* track 2 to the start of track 4 */
    st = CD(CDPlayTrack)(D, 2, 4);
    CHECK(!(st & CDS_ERROR) && fakeCd.state == 1 && fakeCd.plays == 1);
    CHECK(fakeCd.stops >= 1);			/* it stops the drive first */
    CHECK(fakeCd.lastMode == RED_BOOK_MODE);
    CHECK(CD(ConvertRedBookToAbsolute)(fakeCd.lastStart) == abs2);
    CHECK(fakeCd.lastCount == 2 * FAKECD_TRACK_SECTORS);
    memset(&q, 0, sizeof(q));
    st = CD(CDQChannelInfo)(D, &q);
    CHECK((st & CDS_BUSY) && !(st & CDS_ERROR));	/* playing */
    CHECK(q.Q_trackNum == 0x02 && q.Q_minutes == 0 && q.Q_seconds == 0);
    FakeCdAdvance(100);				/* 1 s and 25 frames in */
    memset(&q, 0, sizeof(q));
    CD(CDQChannelInfo)(D, &q);
    CHECK(q.Q_trackNum == 0x02 && q.Q_seconds == 1 && q.Q_frame == 25);
    memset(&lh, 0, sizeof(lh));
    st = CD(CDHeadLocation)(D, RED_BOOK_MODE, &lh);
    CHECK((st & CDS_BUSY) &&
	  CD(ConvertRedBookToAbsolute)(lh.HeadPosition) == abs2 + 100);
    FakeCdAdvance(FAKECD_TRACK_SECTORS);
    memset(&q, 0, sizeof(q));
    CD(CDQChannelInfo)(D, &q);
    CHECK(q.Q_trackNum == 0x03);
    /* a stop of a playing drive pauses; a resume plays on */
    memset(&as, 0, sizeof(as));
    CD(CDAudioStatus)(D, &as);
    CHECK(!(as.AudStatus & AUDIO_PAUSED));
    CHECK(!(CD(CDStopAudio)(D) & CDS_ERROR) && fakeCd.state == 2);
    CD(CDAudioStatus)(D, &as);
    CHECK((as.AudStatus & AUDIO_PAUSED));
    CHECK(CD(ConvertRedBookToAbsolute)(as.StartLast) == abs2 &&
	  CD(ConvertRedBookToAbsolute)(as.EndLast) == abs2 + 2 * FAKECD_TRACK_SECTORS);
    st = CD(CDQChannelInfo)(D, &q);
    CHECK(!(st & CDS_BUSY));			/* not playing */
    CHECK(!(CD(CDResumeAudio)(D) & CDS_ERROR) && fakeCd.state == 1);
    /* to the disk's end: the head stops there */
    FakeCdAdvance(10 * FAKECD_TRACK_SECTORS);
    CHECK(fakeCd.state == 0);
    /* the last track to the end of the disk (a track past the last) */
    CHECK(!(CD(CDPlayTrack)(D, 5, 7) & CDS_ERROR));
    CHECK(CD(ConvertRedBookToAbsolute)(fakeCd.lastStart) == FakeCdTrackStart(5) &&
	  fakeCd.lastCount == 2 * FAKECD_TRACK_SECTORS);
    /* plain play in HSG mode, seek, the audio channels */
    CHECK(!(CD(CDPlayAudio)(D, HSG_MODE, 1000, 500) & CDS_ERROR) &&
	  fakeCd.lastMode == HSG_MODE && fakeCd.lastStart == 1000 &&
	  fakeCd.lastCount == 500 && fakeCd.pos == 1000);
    CHECK(!(CD(CDSeek)(D, HSG_MODE, 4000) & CDS_ERROR) && fakeCd.pos == 4000 &&
	  fakeCd.seeks == 1);
    CHECK(!(CD(CDAudioChannelControl)(D, 0, 1, 0x70, 0x80) & CDS_ERROR));
    CHECK(fakeCd.chan[0] == 0 && fakeCd.chan[1] == 0x70 && fakeCd.chan[2] == 1 &&
	  fakeCd.chan[3] == 0x80);
    memset(&ai, 0, sizeof(ai));
    CD(CDAudioChannelInfo)(D, &ai);
    CHECK(ai.Volume0 == 0x70 && ai.InputChan1 == 1 && ai.Volume1 == 0x80);
}

static void Door(void)
{
    DevStat dev;
    byte data[3 * 2048];
    ReadLong rl;
    word st;
    int i, ok = 1;

    CHECK(!(CD(CDLockDoor)(D, TRUE) & CDS_ERROR) && fakeCd.locked == 1);
    CHECK(!(CD(CDLockDoor)(D, FALSE) & CDS_ERROR) && fakeCd.locked == 0);
    CHECK(!(CD(CDResetDrive)(D) & CDS_ERROR) && fakeCd.resets == 1);
    CHECK(!(CD(CDInit)(D) & CDS_ERROR));
    CHECK(!(CD(CDDeviceOpen)(D) & CDS_ERROR));
    CHECK(!(CD(CDInputFlush)(D) & CDS_ERROR));
    CHECK(!(CD(CDOutputFlush)(D) & CDS_ERROR));
    CHECK(!(CD(CDDeviceClose)(D) & CDS_ERROR));
    /* the long read: three sectors from 40, cooked */
    memset(&rl, 0, sizeof(rl));
    rl.RL_addressMode = HSG_MODE;
    rl.RL_numSectors = 3;
    rl.RL_startSector = 40;
    st = CD(CDReadLong)(D, &rl, data);
    CHECK(!(st & CDS_ERROR));
    for (i = 0; i < 3 * 2048; i++)
	if (data[i] != (byte) (40 + i / 2048 + i))
	    ok = 0;
    CHECK(ok);
    /* eject: no disk; the status says so; the tray closed, it is back */
    CHECK(!(CD(CDEjectDisk)(D) & CDS_ERROR) && fakeCd.ejects == 1);
    memset(&dev, 0, sizeof(dev));
    CD(CDDeviceStatus)(D, &dev);
    CHECK((dev.Parameters & DTS_DISK_ABSENT) && (dev.Parameters & DTS_DOOR_OPEN));
    CHECK((CD(CDAudioDiskInfo)(D, &(DiskInfo){ 0 }) & CDS_ERROR));
    CHECK(!(CD(CDCloseTray)(D) & CDS_ERROR) && fakeCd.closeTrays == 1);
    CD(CDDeviceStatus)(D, &dev);
    CHECK(!(dev.Parameters & DTS_DISK_ABSENT) && !(dev.Parameters & DTS_DOOR_OPEN));
    /* a request the drive does not know */
    {
	byte c = 0x7f;

	CHECK((CD(CDIOCTLInput)(D, &c, 1) & CDS_ERROR));
    }
}
#endif /* __DJGPP__ */

int main(int argc, char **argv)
{
    char *slash;
    GeodeLoadError e;
    int fake;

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
    strcat(top, "GCDRTOP");
    ghal_fs_mkdir(top);
    Put("SYSTEM", NULL, 0);
    Put("SYSTEM/cdrom.geo", cdrom_geode, cdrom_geode_size);
    Put("geos.ini", "[ui]\r\n", 6);
    /* the drive first, so that the library finds MSCDEX */
    fake = FakeMscdexStart();
    CHECK(KernelBoot(top, "", &e) == 0 && e == GLE_OK);
    FileSetStandardPath(SP_SYSTEM);
    cdrom = GeodeUseLibrary("cdrom.geo", 0, 0, &e);
    CHECK(cdrom != 0);
    if (!cdrom) {
	printf("cdrom.geo: GeodeLoadError %d\n", (int) e);
	return 1;
    }
    RedBook();
#ifdef __DJGPP__
    if (fake) {
	Meta();
	Status();
	Play();
	Door();
	printf("%d INT 2Fh calls\n", fakeCd.calls);
	CHECK(fakeCd.calls > 50);
    } else {
	printf("no real-mode callbacks: skipped\n");
	CHECK(0);
    }
#else
    CHECK(!fake);
    NoDrive();
#endif
    GeodeFreeLibrary(cdrom);
    FakeMscdexStop();
    if (fails)
	printf("%d FAILED\n", fails);
    else
	printf("all passed\n");
    return fails != 0;
}
