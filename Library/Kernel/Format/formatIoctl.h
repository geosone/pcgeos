/*
 * formatIoctl.h -- DOS IOCTL access to a floppy disk (dos32), for
 * DiskFormat and DiskCopy; after formatIoctl.asm and diskcopyIoctl.asm.
 *
 * The parameter blocks and sector buffer of the IOCTL calls live in
 * conventional memory (ghal_dos_mem) in the exact DOS layouts; the calls
 * go through ghal_dos_int (int 21h, function 440Dh, category 08h).  Only
 * the IOCTL path of the asm is ported (all dos32 hosts are DOS 5 or
 * later): not the BIOS-only paths for DOS before 3.2.  Where there is no
 * DOS, FloppyOpen fails.
 */
#ifndef _FORMATIOCTL_H_
#define _FORMATIOCTL_H_

#include "kernelC.h"
#include "ghal.h"

/* a BiosParamBlock of the media tables, as host values */
typedef struct {
    word	sectorSize;
    byte	clusterSize;
    word	numReserved;
    byte	numFATs;
    word	numRootEntries;
    word	numSectors;
    byte	mediaDescriptor;
    word	sectorsPerFAT;
    word	sectorsPerTrack;
    word	numHeads;
    dword	numHidden;
} FloppyBpb;

#define FLOPPY_MAX_SPT	36		/* 2.88M */

typedef struct {
    int		letter;		/* DOS drive, 0 = A: */
    ghal_dos_mem mem;
    byte	*buf;		/* a track buffer in conventional memory */
    byte	*par;		/* its parameter blocks */
    word	spt, heads;	/* of the geometry set (FloppySetBpb) */
    Boolean	bpbSet;		/* the default parameters to restore */
    word	dosError;	/* of the last failed call */
} FloppyIo;

/* the BPB of a medium (MEDIA_160K .. MEDIA_1M44), FALSE for another */
Boolean FloppyMediaBpb(MediaType media, FloppyBpb *bpb);

Boolean FloppyOpen(FloppyIo *f, int letter);
/* restores the drive's own parameters (if set) and frees */
void FloppyClose(FloppyIo *f);
/* tell DOS the disk may be another one: reset, boot sector read again */
void FloppyReset(FloppyIo *f);
/* the drive formats and reads this geometry (default BPB saved) */
word FloppySetBpb(FloppyIo *f, const FloppyBpb *bpb);
void FloppyRestoreBpb(FloppyIo *f);
/* 0 or the DOS error (19: write protected) */
word FloppyFormatTrack(FloppyIo *f, word cylinder, word head);
/* count logical sectors from `sector', 0 or the DOS error */
word FloppyReadSectors(FloppyIo *f, dword sector, word count, void *data);
word FloppyWriteSectors(FloppyIo *f, dword sector, word count,
			const void *data);

#define DOSERR_WRITE_PROTECTED	19

#endif
