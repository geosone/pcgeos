/*
 * diskcopyHigh.c -- DiskCopy (after diskcopyHigh.asm, diskcopyIoctl.asm,
 * diskcopyReadWrite.asm).
 *
 * Port32: on dos32 floppy drives (FSD/fsdInit.c: "[hostfs] drives =
 * A=A:\", B=B:\") are copied sector for sector through DOS IOCTL
 * (Format/formatIoctl.c), as the asm did.  Differences:
 *   - the whole disk is read into memory first (a floppy is at most
 *     2.88M), then written: one buffer, not the asm's bounded 32K
 *     blocks, so a copy on one drive swaps the disk once (the swaps
 *     reported: 2) and DCF_GREEDY changes nothing;
 *   - DCC_REPORT_READ_PCT and DCC_REPORT_WRITE_PCT are reported while
 *     reading and writing (the asm reported the writing as the copy);
 *   - a copy keeps the destination's volume ID (the asm took it from the
 *     destination's disk handle), and the label of the source (its boot
 *     sector and root directory are copied as they are).
 * The callback returns TRUE to cancel.  Not ported: the BIOS-only paths
 * for DOS before 3.2.  Every other drive (the directories of HostFS, on
 * every host) supports no disk copy.
 */
#include "../Format/formatIoctl.h"
#include <Internal/fsDriver.h>
#include <disk.h>

#include <stdlib.h>
#include <string.h>

typedef Boolean (*CopyCb)(DiskCopyCallback code, DiskHandle disk,
			  word param);

static CopyCb copyCb;

static Boolean Cancelled(DiskCopyCallback code, DiskHandle disk, word param)
{
    return copyCb && copyCb(code, disk, param);
}

static Boolean FormatPct(word pct)
{
    return Cancelled(DCC_REPORT_FORMAT_PCT, 0, pct);
}

static word G16(const byte *p)
{
    return (word) (p[0] | (p[1] << 8));
}

/* GetMediaCharacteristics: the medium a boot sector describes, FALSE if
 * it is not one (the jump instruction of a DOS boot sector, or zeros) */
static Boolean BootMedia(const byte *s, MediaType *media)
{
    int m;

    if (!(s[0] == 0xe9 || (s[0] == 0xeb && s[2] == 0x90) ||
	  (s[0] == 0 && s[1] == 0 && s[2] == 0)))
	return FALSE;
    for (m = MEDIA_160K; m <= MEDIA_1M44; m++) {
	FloppyBpb b;

	if (FloppyMediaBpb((MediaType) m, &b) &&
	    G16(s + 11) == 512 && G16(s + 19) == b.numSectors &&
	    G16(s + 24) == b.sectorsPerTrack && G16(s + 26) == b.numHeads &&
	    s[21] == b.mediaDescriptor) {
	    *media = (MediaType) m;
	    return TRUE;
	}
    }
    return FALSE;
}

/* the boot sector of the disk in the drive; 0 or a DOS error */
static word ReadBoot(FloppyIo *f, byte *s)
{
    f->spt = f->heads = 1;		/* sector 0 is cylinder 0, head 0 */
    return FloppyReadSectors(f, 0, 1, s);
}

static DiskCopyError Fail(DiskCopyError e)
{
    ThreadSetError(e);
    return e;
}

DiskCopyError
DiskCopy(byte source, byte dest, DiskCopyFlags flags,
	 Boolean (*callback)(DiskCopyCallback code, DiskHandle disk,
			     word param))
{
    FSDDrive *sd = FSDDriveOf(source), *dd = FSDDriveOf(dest);
    FloppyIo sf, df, *dst = &df;
    FloppyBpb bpb;
    MediaType media, destMedia;
    byte boot[512], destBoot[512], *buf = NULL;
    Boolean one = source == dest, destFormatted = FALSE;
    int sl, dl;
    word e, spt, heads, tracks, t;
    DiskCopyError err = 0;
    dword sectors;

    (void) flags;
    if (!sd)
	return Fail(ERR_INVALID_SOURCE_DRIVE);
    if (!dd)
	return Fail(ERR_INVALID_DEST_DRIVE);
    if ((sl = FSDFloppyLetter(sd)) < 0)
	return Fail(ERR_SOURCE_DRIVE_DOESNT_SUPPORT_DISK_COPY);
    if ((dl = FSDFloppyLetter(dd)) < 0)
	return Fail(ERR_DEST_DRIVE_DOESNT_SUPPORT_DISK_COPY);
    copyCb = callback;
    if (Cancelled(DCC_GET_SOURCE_DISK, 0, source))
	return Fail(ERR_OPERATION_CANCELLED);

    /* the source disk: its format, then all of it into memory */
    if (!FloppyOpen(&sf, sl))
	return Fail(ERR_DISKCOPY_INSUFFICIENT_MEM);
    ghal_hostlock_enter();
    FloppyReset(&sf);
    if (ReadBoot(&sf, boot) || !BootMedia(boot, &media) ||
	!FloppyMediaBpb(media, &bpb)) {
	err = ERR_CANT_READ_FROM_SOURCE;
	goto sourceDone;
    }
    if (!DriveTestMediaSupport(dest, media)) {
	err = ERR_SOURCE_DISK_INCOMPATIBLE_WITH_DEST_DRIVE;
	goto sourceDone;
    }
    spt = bpb.sectorsPerTrack;
    heads = bpb.numHeads;
    sectors = bpb.numSectors;
    tracks = (word) (sectors / spt);
    buf = malloc((size_t) sectors * 512);
    if (!buf) {
	err = ERR_DISKCOPY_INSUFFICIENT_MEM;
	goto sourceDone;
    }
    if (FloppySetBpb(&sf, &bpb)) {
	err = ERR_CANT_READ_FROM_SOURCE;
	goto sourceDone;
    }
    ghal_hostlock_leave();
    if (one && Cancelled(DCC_REPORT_NUM_SWAPS, 0, 2)) {
	ghal_hostlock_enter();
	err = ERR_OPERATION_CANCELLED;
	goto sourceDone;
    }
    for (t = 0; t < tracks; t++) {
	ghal_hostlock_enter();
	e = FloppyReadSectors(&sf, (dword) t * spt, spt,
			      buf + (size_t) t * spt * 512);
	ghal_hostlock_leave();
	if (e) {
	    ghal_hostlock_enter();
	    err = ERR_CANT_READ_FROM_SOURCE;
	    goto sourceDone;
	}
	if (Cancelled(DCC_REPORT_READ_PCT, 0,
		      (word) ((t + 1UL) * 100 / tracks))) {
	    ghal_hostlock_enter();
	    err = ERR_OPERATION_CANCELLED;
	    goto sourceDone;
	}
    }
    ghal_hostlock_enter();
sourceDone:
    FloppyClose(&sf);
    ghal_hostlock_leave();
    if (err)
	goto out;

    /* the destination disk: formatted as the source's, or format it */
    if (Cancelled(DCC_GET_DEST_DISK, 0, dest)) {
	err = ERR_OPERATION_CANCELLED;
	goto out;
    }
    if (!FloppyOpen(dst, dl)) {
	err = ERR_DISKCOPY_INSUFFICIENT_MEM;
	goto out;
    }
    ghal_hostlock_enter();
    FloppyReset(dst);
    destFormatted = !ReadBoot(dst, destBoot) &&
		    BootMedia(destBoot, &destMedia);
    FloppyClose(dst);
    ghal_hostlock_leave();
    if (destFormatted &&
	Cancelled(DCC_VERIFY_DEST_DESTRUCTION,
		  DiskRegisterDiskSilently(dest), dest)) {
	err = ERR_OPERATION_CANCELLED;
	goto out;
    }
    if (!destFormatted || destMedia != media) {
	dword good, bad;
	FormatError fe = DiskFormat(dest, media, DFF_CALLBACK_PCT_DONE,
				    &good, &bad, 0, "", FormatPct);

	if (fe) {
	    err = (DiskCopyError) fe;
	    goto out;
	}
    }

    /* write it, keeping the destination's volume ID */
    if (!FloppyOpen(dst, dl)) {
	err = ERR_DISKCOPY_INSUFFICIENT_MEM;
	goto out;
    }
    ghal_hostlock_enter();
    FloppyReset(dst);
    if (ReadBoot(dst, destBoot) == 0 && destBoot[38] == 0x29 &&
	buf[38] == 0x29)
	memcpy(buf + 39, destBoot + 39, 4);
    e = FloppySetBpb(dst, &bpb);
    ghal_hostlock_leave();
    if (e) {
	err = e == DOSERR_WRITE_PROTECTED ?
	      (DiskCopyError) FMT_ERR_WRITE_PROTECTED : ERR_CANT_WRITE_TO_DEST;
	ghal_hostlock_enter();
	FloppyClose(dst);
	ghal_hostlock_leave();
	goto out;
    }
    for (t = 0; t < tracks; t++) {
	ghal_hostlock_enter();
	e = FloppyWriteSectors(dst, (dword) t * spt, spt,
			       buf + (size_t) t * spt * 512);
	ghal_hostlock_leave();
	if (e) {
	    err = e == DOSERR_WRITE_PROTECTED ?
		  (DiskCopyError) FMT_ERR_WRITE_PROTECTED :
		  ERR_CANT_WRITE_TO_DEST;
	    break;
	}
	if (Cancelled(DCC_REPORT_WRITE_PCT, 0,
		      (word) ((t + 1UL) * 100 / tracks))) {
	    err = ERR_OPERATION_CANCELLED;
	    break;
	}
    }
    (void) heads;
    ghal_hostlock_enter();
    FloppyClose(dst);			/* the drive's own parameters back */
    ghal_hostlock_leave();
out:
    free(buf);
    if (err)
	ThreadSetError(err);
    return err;
}
