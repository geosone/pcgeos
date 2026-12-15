/*
 * formatIoctl.c -- DOS IOCTL access to a floppy disk (after
 * formatIoctl.asm, formatLow.asm and diskcopyIoctl.asm).  See
 * formatIoctl.h.
 */
#include "formatIoctl.h"

#include <string.h>

#ifdef GEOS_HOST_DOS32

/* DOS layouts (Include/Internal/dos.def), at their byte offsets */
#define SDP_SPECIAL	0
#define SDP_TYPE	1
#define SDP_ATTRS	2
#define SDP_CYLINDERS	4
#define SDP_MEDIATYPE	6
#define SDP_BPB		7		/* BiosParamBlock, 31 bytes */
#define SDP_NUMSECTORS	38
#define SDP_LAYOUT	40		/* {sector number, size} words */
#define SDP_SIZE	(SDP_LAYOUT + 4 * 64)

#define SF_SAME_SIZE	0x04		/* SpecialFuncs */
#define SF_CURRENT_BPB	0x01

#define BUF_SIZE	(512 * FLOPPY_MAX_SPT)
#define OFF_SDP		BUF_SIZE		/* the current parameters */
#define OFF_SAVED	(OFF_SDP + 0x140)	/* the drive's own */
#define OFF_RW		(OFF_SAVED + 0x140)	/* read/write track block */
#define OFF_FMT		(OFF_RW + 0x20)		/* format track block */
#define OFF_FLAG	(OFF_FMT + 0x10)	/* access flag block */
#define MEM_SIZE	(OFF_FLAG + 0x10)

static void Put16(byte *p, word v)
{
    p[0] = (byte) v;
    p[1] = (byte) (v >> 8);
}

static word Get16(const byte *p)
{
    return (word) (p[0] | (p[1] << 8));
}

/* one call of IOCTL 440Dh, category 08h: cl the minor function, block
 * the offset of the parameter block in f->mem; 0 or the DOS error */
static word Ioctl(FloppyIo *f, byte cl, unsigned block)
{
    ghal_dos_regs r;

    memset(&r, 0, sizeof(r));
    r.eax = 0x440d;
    r.ebx = (uint32_t) (f->letter + 1);
    r.ecx = (uint32_t) (0x0800 | cl);
    r.edx = block;
    r.ds = f->mem.segment;
    if (ghal_dos_int(0x21, &r) != GHAL_OK)
	return f->dosError = 0xffff;
    if (r.flags & 1)
	return f->dosError = (word) (r.eax & 0xffff);
    return 0;
}

/* InitTrackLayout: sectors 1 .. spt, each 512 bytes */
static void InitTrackLayout(byte *sdp, word spt)
{
    word i;

    Put16(sdp + SDP_NUMSECTORS, spt);
    for (i = 0; i < spt; i++) {
	Put16(sdp + SDP_LAYOUT + 4 * i, (word) (i + 1));
	Put16(sdp + SDP_LAYOUT + 4 * i + 2, 512);
    }
}

Boolean FloppyOpen(FloppyIo *f, int letter)
{
    memset(f, 0, sizeof(*f));
    f->letter = letter;
    if (ghal_dos_mem_alloc(MEM_SIZE, 0, &f->mem) != GHAL_OK)
	return FALSE;
    f->buf = f->mem.ptr;
    f->par = f->buf;
    memset(f->buf + OFF_SDP, 0, MEM_SIZE - OFF_SDP);
    return TRUE;
}

void FloppyReset(FloppyIo *f)
{
    ghal_dos_regs r;

    (void) f;
    memset(&r, 0, sizeof(r));
    r.eax = 0x0d00;
    (void) ghal_dos_int(0x21, &r);
}

/* GetBPB, SaveBPB, SetBPB of formatIoctl.asm */
word FloppySetBpb(FloppyIo *f, const FloppyBpb *bpb)
{
    byte *sdp = f->par + OFF_SDP, *b;
    word e;

    /* GetBPB: the default BPB of the drive */
    memset(sdp, 0, SDP_SIZE);
    sdp[SDP_SPECIAL] = SF_SAME_SIZE;
    e = Ioctl(f, 0x60, OFF_SDP);
    if (e)
	return e;
    /* SaveBPB: it comes back at RestoreBPB */
    memcpy(f->par + OFF_SAVED, sdp, SDP_SIZE);
    f->bpbSet = TRUE;
    /* SetBPB: the medium's BPB as the current one */
    b = sdp + SDP_BPB;
    Put16(b + 0, bpb->sectorSize);
    b[2] = bpb->clusterSize;
    Put16(b + 3, bpb->numReserved);
    b[5] = bpb->numFATs;
    Put16(b + 6, bpb->numRootEntries);
    Put16(b + 8, bpb->numSectors);
    b[10] = bpb->mediaDescriptor;
    Put16(b + 11, bpb->sectorsPerFAT);
    Put16(b + 13, bpb->sectorsPerTrack);
    Put16(b + 15, bpb->numHeads);
    b[17] = (byte) bpb->numHidden;
    b[18] = (byte) (bpb->numHidden >> 8);
    b[19] = (byte) (bpb->numHidden >> 16);
    b[20] = (byte) (bpb->numHidden >> 24);
    memset(b + 21, 0, 10);		/* large sector count, reserved */
    InitTrackLayout(sdp, bpb->sectorsPerTrack);
    Put16(sdp + SDP_CYLINDERS,
	  (word) (bpb->numSectors / bpb->sectorsPerTrack / bpb->numHeads));
    sdp[SDP_SPECIAL] = SF_SAME_SIZE | SF_CURRENT_BPB;
    f->spt = bpb->sectorsPerTrack;
    f->heads = bpb->numHeads;
    e = Ioctl(f, 0x40, OFF_SDP);
    if (e)
	return e;
    /* what FORMAT does before it formats: the medium may be accessed
     * (DOS 4 and later; a refusal is no error) */
    f->par[OFF_FLAG] = 0;
    f->par[OFF_FLAG + 1] = 1;
    (void) Ioctl(f, 0x47, OFF_FLAG);
    return 0;
}

/* RestoreBPB: the drive's own parameters as the current ones, then as
 * the default (DOS looks at the boot sector again) */
void FloppyRestoreBpb(FloppyIo *f)
{
    byte *saved = f->par + OFF_SAVED;

    if (!f->bpbSet)
	return;
    f->bpbSet = FALSE;
    InitTrackLayout(saved, Get16(saved + SDP_BPB + 13));
    saved[SDP_SPECIAL] = SF_SAME_SIZE | SF_CURRENT_BPB;
    (void) Ioctl(f, 0x40, OFF_SAVED);
    saved[SDP_SPECIAL] = SF_SAME_SIZE;
    (void) Ioctl(f, 0x40, OFF_SAVED);
}

void FloppyClose(FloppyIo *f)
{
    FloppyRestoreBpb(f);
    FloppyReset(f);
    if (f->mem.ptr)
	ghal_dos_mem_free(&f->mem);
    f->mem.ptr = NULL;
}

/* FormatTrack of formatLow.asm: IOCTL "format and verify track" (42h) */
word FloppyFormatTrack(FloppyIo *f, word cylinder, word head)
{
    byte *p = f->par + OFF_FMT;

    p[0] = 0;
    Put16(p + 1, head);
    Put16(p + 3, cylinder);
    return Ioctl(f, 0x42, OFF_FMT);
}

/* a run of sectors inside one track, through the IOCTL "read/write track"
 * (61h, 41h) */
static word Track(FloppyIo *f, Boolean write, dword sector, word count)
{
    byte *p = f->par + OFF_RW;
    dword track = sector / f->spt;
    word inTrack = (word) (sector % f->spt);

    p[0] = 0;
    Put16(p + 1, (word) (track % f->heads));
    Put16(p + 3, (word) (track / f->heads));
    Put16(p + 5, inTrack);
    Put16(p + 7, count);
    Put16(p + 9, 0);			/* buffer: offset 0 ... */
    Put16(p + 11, f->mem.segment);	/* ... in the block's segment */
    return Ioctl(f, write ? 0x41 : 0x61, OFF_RW);
}

static word Sectors(FloppyIo *f, Boolean write, dword sector, word count,
		    byte *data)
{
    while (count) {
	word inTrack = (word) (sector % f->spt);
	word n = (word) (f->spt - inTrack), e, tries;

	if (n > count)
	    n = count;
	for (tries = 0; ; tries++) {
	    if (write)
		memcpy(f->buf, data, (size_t) n * 512);
	    e = Track(f, write, sector, n);
	    if (!e || e == DOSERR_WRITE_PROTECTED || tries == 2)
		break;
	}
	if (e)
	    return e;
	if (!write)
	    memcpy(data, f->buf, (size_t) n * 512);
	data += (size_t) n * 512;
	sector += n;
	count = (word) (count - n);
    }
    return 0;
}

word FloppyReadSectors(FloppyIo *f, dword sector, word count, void *data)
{
    return Sectors(f, FALSE, sector, count, data);
}

word FloppyWriteSectors(FloppyIo *f, dword sector, word count,
			const void *data)
{
    return Sectors(f, TRUE, sector, count, (byte *) data);
}

#else /* no DOS: no floppy */

Boolean FloppyOpen(FloppyIo *f, int letter)
{
    (void) f; (void) letter;
    return FALSE;
}
void FloppyClose(FloppyIo *f) { (void) f; }
void FloppyReset(FloppyIo *f) { (void) f; }
word FloppySetBpb(FloppyIo *f, const FloppyBpb *bpb)
{
    (void) f; (void) bpb;
    return 0xffff;
}
void FloppyRestoreBpb(FloppyIo *f) { (void) f; }
word FloppyFormatTrack(FloppyIo *f, word cylinder, word head)
{
    (void) f; (void) cylinder; (void) head;
    return 0xffff;
}
word FloppyReadSectors(FloppyIo *f, dword sector, word count, void *data)
{
    (void) f; (void) sector; (void) count; (void) data;
    return 0xffff;
}
word FloppyWriteSectors(FloppyIo *f, dword sector, word count,
			const void *data)
{
    (void) f; (void) sector; (void) count; (void) data;
    return 0xffff;
}

#endif

/* the media tables of formatInit.asm (BPB_160K ... BPB_1M44) */
Boolean FloppyMediaBpb(MediaType media, FloppyBpb *bpb)
{
    static const struct {
	byte	cluster;
	word	root, sectors;
	byte	desc;
	word	fat, spt, heads;
    } t[] = {
	{ 1, 64, 320, 0xfe, 1, 8, 1 },		/* 160K */
	{ 2, 64, 360, 0xfc, 2, 9, 1 },		/* 180K */
	{ 2, 112, 640, 0xff, 1, 8, 2 },		/* 320K */
	{ 2, 112, 720, 0xfd, 2, 9, 2 },		/* 360K */
	{ 2, 112, 1440, 0xf9, 3, 9, 2 },	/* 720K */
	{ 1, 224, 2400, 0xf9, 7, 15, 2 },	/* 1.2M */
	{ 1, 224, 2880, 0xf0, 9, 18, 2 },	/* 1.44M */
    };
    int i = (int) media - MEDIA_160K;

    if (i < 0 || i >= (int) (sizeof(t) / sizeof(t[0])))
	return FALSE;
    bpb->sectorSize = 512;
    bpb->clusterSize = t[i].cluster;
    bpb->numReserved = 1;
    bpb->numFATs = 2;
    bpb->numRootEntries = t[i].root;
    bpb->numSectors = t[i].sectors;
    bpb->mediaDescriptor = t[i].desc;
    bpb->sectorsPerFAT = t[i].fat;
    bpb->sectorsPerTrack = t[i].spt;
    bpb->numHeads = t[i].heads;
    bpb->numHidden = 0;
    return TRUE;
}
