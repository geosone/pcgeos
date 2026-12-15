/*
 * format.c -- DiskFormat (after format.asm, formatInit, formatFormat,
 * formatVerify).
 *
 * Port32: on dos32 a floppy drive (FSD/fsdInit.c: "[hostfs] drives =
 * A=A:\") is formatted through DOS IOCTL (formatIoctl.c), the IOCTL path
 * of the asm: the drive's BPB is set to the medium's, every track is
 * formatted and verified, the boot sector (BPB, volume ID and label, the
 * bootstrap of a non-system disk), the FATs and the root directory are
 * written, and the drive's own parameters come back.
 *
 * Differences from the asm:
 *   - the FAT is built after the tracks are formatted: a cluster is bad
 *     when any of its sectors lies on a track that would not format
 *     (the asm marked clusters as the tracks went; the result is the
 *     same, and so are the counts);
 *   - the volume label goes into the root directory (and the boot sector)
 *     directly, where the asm asked DOS (DiskFileSetVolumeName); the
 *     bytes on the disk are those of a label set by DOS;
 *   - the percentage is the tracks done of all tracks;
 *   - the access flag of the medium is set before formatting (as DOS's
 *     FORMAT does).
 * Not ported: the BIOS-only paths for DOS before 3.2, formatting fixed
 * disks and partitions.  Every other drive (the directories of HostFS,
 * on every host) cannot be formatted.
 */
#include "formatIoctl.h"
#include <Internal/fsDriver.h>
#include <disk.h>
#include <file.h>

#include <stdlib.h>
#include <string.h>

#define BAD_CLUSTER	0xff7		/* FAT12 */

/* the bootstrap of a non-system disk (NonSysBootstrap of
 * formatFormat.asm): print the message through the video BIOS, then
 * halt.  Real-mode code, 16-bit. */
static const byte bootCode[] = {
    0xe8, 0x00, 0x00,			/* call next */
    0x5e,				/* pop si */
    0x83, 0xc6, 0x11,			/* add si, text - next */
    0xac,				/* ploop: lodsb */
    0x84, 0xc0,				/* test al, al */
    0x74, 0x06,				/* jz done */
    0xb4, 0x0e,				/* mov ah, 0eh */
    0xcd, 0x10,				/* int 10h */
    0xeb, 0xf5,				/* jmp ploop */
    0xeb, 0xfe,				/* done: jmp done */
    'T', 'h', 'i', 's', ' ', 'd', 'i', 's', 'k', ' ', 'i', 's', ' ',
    'n', 'o', 't', ' ', 'b', 'o', 'o', 't', 'a', 'b', 'l', 'e', '.',
    '\r', '\n', 'S', 'y', 's', 't', 'e', 'm', ' ', 'H', 'A', 'L', 'T',
    'E', 'D', '\r', '\n', 0
};

static void P16(byte *p, word v)
{
    p[0] = (byte) v;
    p[1] = (byte) (v >> 8);
}

static void P32(byte *p, dword v)
{
    P16(p, (word) v);
    P16(p + 2, (word) (v >> 16));
}

/* the 11 characters of a volume label: upper case, padded with blanks */
static void Label11(byte *out, const char *name)
{
    int i;

    for (i = 0; i < 11; i++) {
	char c = name && *name ? *name++ : ' ';

	if (c >= 'a' && c <= 'z')
	    c = (char) (c - 'a' + 'A');
	out[i] = (byte) c;
    }
}

/* InitReservedArea: the boot sector */
static void BootSector(byte *s, const FloppyBpb *b, int drive,
		       dword id, const char *name)
{
    memset(s, 0, 512);
    s[0] = 0xeb;			/* short jump to the bootstrap */
    s[1] = 62 - 2;
    s[2] = 0x90;
    memset(s + 3, ' ', 8);
    memcpy(s + 3, "GEOWORKS", 8);
    P16(s + 11, b->sectorSize);
    s[13] = b->clusterSize;
    P16(s + 14, b->numReserved);
    s[16] = b->numFATs;
    P16(s + 17, b->numRootEntries);
    P16(s + 19, b->numSectors);
    s[21] = b->mediaDescriptor;
    P16(s + 22, b->sectorsPerFAT);
    P16(s + 24, b->sectorsPerTrack);
    P16(s + 26, b->numHeads);
    P32(s + 28, b->numHidden);
    s[36] = (byte) drive;
    s[38] = 0x29;			/* EXTENDED_BOOT_SIGNATURE */
    P32(s + 39, id);
    Label11(s + 43, name);
    memcpy(s + 62, bootCode, sizeof(bootCode));
    s[510] = 0x55;
    s[511] = 0xaa;
}

static FormatError DosError(word e)
{
    return e == DOSERR_WRITE_PROTECTED ? FMT_ERR_WRITE_PROTECTED :
					 FMT_DRIVE_NOT_READY;
}

/* the progress; FALSE to cancel.  The callback runs without the host
 * lock (it may do file I/O, or wait for the user). */
static Boolean Progress(Boolean (*cb)(word), word pct)
{
    Boolean cancel;

    if (!cb)
	return TRUE;
    ghal_hostlock_leave();
    cancel = cb(pct);
    ghal_hostlock_enter();
    return !cancel;
}

static FormatError
FormatFloppy(FloppyIo *f, const FloppyBpb *b, int drive,
	     const char *volumeName, Boolean (*cb)(word),
	     dword *good, dword *bad)
{
    word spt = b->sectorsPerTrack, heads = b->numHeads;
    word numTracks = (word) (b->numSectors / spt);
    word startFAT = b->numReserved;
    word startRoot = (word) (startFAT + b->numFATs * b->sectorsPerFAT);
    word rootSize = (word) ((b->numRootEntries * 32 + 511) / 512);
    word startFiles = (word) (startRoot + rootSize);
    word reservedTracks = (word) (startFiles / spt + 1);
    word clusters = (word) ((b->numSectors - startFiles) / b->clusterSize);
    byte *badTrack = NULL, *fat = NULL, *sec = NULL;
    FormatError err = FMT_DONE;
    word t, e, c;
    dword id, nGood = 0, nBad = 0;

    badTrack = calloc(numTracks, 1);
    fat = calloc(b->sectorsPerFAT, 512);
    sec = malloc(512);
    if (!badTrack || !fat || !sec) {
	err = FMT_ERR_CANNOT_ALLOC_SECTOR_BUFFER;
	goto out;
    }
    e = FloppySetBpb(f, b);
    if (e) {
	err = DosError(e);
	goto out;
    }
    if (!Progress(cb, 0)) {
	err = FMT_ABORTED;
	goto out;
    }
    /* FormatTracks and FormatFilesArea: format and verify every track */
    for (t = 0; t < numTracks; t++) {
	e = FloppyFormatTrack(f, (word) (t / heads), (word) (t % heads));
	if (e) {
	    if (e == DOSERR_WRITE_PROTECTED) {
		err = FMT_ERR_WRITE_PROTECTED;
		goto out;
	    }
	    if (t < reservedTracks) {	/* boot, FATs, root: no way */
		err = FMT_DRIVE_NOT_READY;
		goto out;
	    }
	    badTrack[t] = 1;		/* ProcessBadTrack */
	}
	if (!Progress(cb, (word) ((t + 1UL) * 100 / numTracks))) {
	    err = FMT_ABORTED;
	    goto out;
	}
    }
    /* the FAT: media descriptor, then one entry per cluster */
    fat[0] = b->mediaDescriptor;
    fat[1] = fat[2] = 0xff;
    for (c = 0; c < clusters; c++) {
	Boolean isBad = FALSE;
	word s, first = (word) (startFiles + c * b->clusterSize);

	for (s = 0; s < b->clusterSize; s++)
	    if (badTrack[(first + s) / spt])
		isBad = TRUE;
	if (isBad) {
	    word n = (word) (c + 2), at = (word) (n + n / 2);

	    if (n & 1) {
		fat[at] = (byte) (fat[at] | ((BAD_CLUSTER << 4) & 0xf0));
		fat[at + 1] = (byte) (BAD_CLUSTER >> 4);
	    } else {
		fat[at] = (byte) BAD_CLUSTER;
		fat[at + 1] = (byte) (fat[at + 1] | (BAD_CLUSTER >> 8));
	    }
	    nBad++;
	} else {
	    nGood++;
	}
    }
    /* InitReservedArea */
    id = (dword) FileNow() ^ (dword) (ghal_time_monotonic_ns() / 1000);
    BootSector(sec, b, drive, id, volumeName);
    e = FloppyWriteSectors(f, 0, 1, sec);
    if (e) {
	err = e == DOSERR_WRITE_PROTECTED ? FMT_ERR_WRITE_PROTECTED :
					    FMT_ERR_WRITING_BOOT;
	goto out;
    }
    /* InitFAT / WriteFATs */
    for (t = 0; t < b->numFATs; t++) {
	e = FloppyWriteSectors(f, (dword) (startFAT + t * b->sectorsPerFAT),
			       b->sectorsPerFAT, fat);
	if (e) {
	    err = FMT_ERR_WRITING_FAT;
	    goto out;
	}
    }
    /* InitRootDirectory, with the volume label as DOS writes it */
    for (t = 0; t < rootSize; t++) {
	memset(sec, 0, 512);
	if (t == 0 && volumeName && *volumeName) {
	    FileDateAndTime now = FileNow();

	    Label11(sec, volumeName);
	    sec[11] = 0x08;		/* FA_VOLUME */
	    P16(sec + 22, (word) (now >> 16));
	    P16(sec + 24, (word) now);
	}
	e = FloppyWriteSectors(f, (dword) (startRoot + t), 1, sec);
	if (e) {
	    err = FMT_ERR_WRITING_ROOT_DIR;
	    goto out;
	}
    }
    /* VerifyKeyTracks: the reserved area reads back */
    FloppyReset(f);
    for (t = 0; t < startFiles; t++) {
	e = FloppyReadSectors(f, t, 1, sec);
	if (e) {
	    err = t < startFAT ? FMT_ERR_WRITING_BOOT :
		  t < startRoot ? FMT_ERR_WRITING_FAT :
				  FMT_ERR_WRITING_ROOT_DIR;
	    goto out;
	}
    }
    /* FormatDoReturnRegs: the bytes in good and bad clusters */
    *good = nGood * b->clusterSize * b->sectorSize;
    *bad = nBad * b->clusterSize * b->sectorSize;
out:
    free(badTrack);
    free(fat);
    free(sec);
    return err;
}

FormatError
DiskFormat(word driveNumber, MediaType media, DiskFormatFlags flags,
	   dword *goodClusters, dword *badClusters, DiskHandle disk,
	   char *volumeName, Boolean (*callback)(word percentDone))
{
    FSDDrive *d = FSDDriveOf(driveNumber);
    FormatError err;
    FloppyBpb bpb;
    FloppyIo f;
    dword good = 0, bad = 0;
    int letter;

    (void) flags;		/* DFF_FORCE_ERASE: every format erases */
    if (goodClusters)
	*goodClusters = 0;
    if (badClusters)
	*badClusters = 0;
    if (!d)
	err = FMT_ERR_INVALID_DRIVE_SPECIFIED;
    else if ((letter = FSDFloppyLetter(d)) < 0)
	err = FMT_ERR_DRIVE_CANNOT_BE_FORMATTED;
    else if (!DriveTestMediaSupport(driveNumber, media) ||
	     !FloppyMediaBpb(media, &bpb))
	err = FMT_ERR_DRIVE_CANNOT_SUPPORT_GIVEN_FORMAT;
    else if (disk && DiskCheckInUse(disk))
	err = FMT_ERR_DISK_IS_IN_USE;
    else if (!FloppyOpen(&f, letter))
	err = FMT_ERR_CANNOT_ALLOC_SECTOR_BUFFER;
    else {
	ghal_hostlock_enter();
	err = FormatFloppy(&f, &bpb, letter, volumeName, callback,
			   &good, &bad);
	FloppyClose(&f);		/* the drive's own parameters back */
	ghal_hostlock_leave();
    }
    if (err == FMT_DONE) {
	if (goodClusters)
	    *goodClusters = good;
	if (badClusters)
	    *badClusters = bad;
    }
    if (err)
	ThreadSetError(err);
    return err;
}
