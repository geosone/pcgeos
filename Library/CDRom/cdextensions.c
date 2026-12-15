/*
 * cdextensions.c -- the CD-ROM library (cdrom.geo) in C (Port32; after
 * cdextensions.asm): the MSCDEX calls of INT 2Fh, AH 15h.
 *
 * The asm passed buffers and request blocks as ES:BX and DS:DI in the
 * caller's memory (real mode: the same 640K).  Here the calls are C
 * calls (cdrom.h); a block of conventional memory of the library
 * (ghal_dos_mem, made when the library is attached) holds the request
 * and its control block for the real-mode call, the data of the long
 * reads and writes and of the large buffers of a call go to a block of
 * their own.  The INT 2Fh goes through ghal_dos_int, under the host lock
 * (SysLockBIOS).  Elsewhere than dos32 there is no block and no MSCDEX:
 * see cdrom.h.
 */
#include <geos.h>
#include <geode.h>
#include <library.h>
#include <cdrom.h>
#include <ghal.h>
#include <string.h>

#define MSCDEX_INT	0x2f
#define BLOCK_SIZE	4096
#define REQ_OFFSET	0		/* the request */
#define CTL_OFFSET	64		/* its control block */
#define CTL_MAX		(BLOCK_SIZE - CTL_OFFSET)

/* the request of IOCTL input and output (IOCTLI, IOCTLO) */
typedef struct GEOS_PACKED {
    CDRequestHeader	IO_Header;
    byte		IO_mediaType;
    word		IO_transferOff, IO_transferSeg;
    word		IO_numBytes;
    word		IO_startSector;
    dword		IO_errorPtr;
} IoctlRequest;

/* the requests of the seek and the play */
typedef struct GEOS_PACKED {
    CDRequestHeader	SR_Header;
    byte		SR_addressMode;
    word		SR_transferOff, SR_transferSeg;
    word		SR_numSectors;
    dword		SR_startSector;
} SeekRequest;
typedef struct GEOS_PACKED {
    CDRequestHeader	PR_Header;
    byte		PR_addressMode;
    dword		PR_startSector;
    dword		PR_numSectors;
} PlayRequest;

static ghal_dos_mem cdBlock;		/* ptr NULL: no MSCDEX here */
static Boolean cdHave;

/*
 * CDRomEntry: the block of conventional memory when the library is
 * attached, freed when it ends.  The asm's entry was "clc; ret".
 */
Boolean _pascal CDRomEntry(LibraryCallType ty, GeodeHandle client)
{
    (void) client;
    if (ty == LCT_ATTACH) {
	cdHave = ghal_dos_mem_alloc(BLOCK_SIZE, 0, &cdBlock) == GHAL_OK;
    } else if (ty == LCT_DETACH && cdHave) {
	ghal_dos_mem_free(&cdBlock);
	cdHave = FALSE;
    }
    return FALSE;
}

/* the call: r into the real-mode registers, ES the segment of m (or 0) */
static Boolean Call(CDRegs *r, const ghal_dos_mem *m)
{
    ghal_dos_regs d;
    ghal_status st;

    memset(&d, 0, sizeof(d));
    d.eax = r->ax;
    d.ebx = r->bx;
    d.ecx = r->cx;
    d.edx = r->dx;
    d.esi = r->si;
    d.edi = r->di;
    d.es = m ? m->segment : 0;
    ghal_hostlock_enter();		/* SysLockBIOS */
    st = ghal_dos_int(MSCDEX_INT, &d);
    ghal_hostlock_leave();
    if (st != GHAL_OK)
	return TRUE;
    r->ax = (word) d.eax;
    r->bx = (word) d.ebx;
    r->cx = (word) d.ecx;
    r->dx = (word) d.edx;
    r->si = (word) d.esi;
    r->di = (word) d.edi;
    return d.flags & 1;
}

/* the error of a call that came back with the carry: the asm's AX */
static word Error(const CDRegs *r)
{
    return r->ax ? r->ax : CD_NOT_INSTALLED;
}

/*
 * A block of conventional memory for a buffer of size bytes: the
 * library's, when it fits, else one of its own (*own set, to free).
 */
static Boolean GetBuffer(word size, ghal_dos_mem *own, ghal_dos_mem **mp)
{
    own->ptr = NULL;
    if (!cdHave)
	return FALSE;
    if (size <= BLOCK_SIZE) {
	*mp = &cdBlock;
	return TRUE;
    }
    if (ghal_dos_mem_alloc(size, 0, own) != GHAL_OK)
	return FALSE;
    *mp = own;
    return TRUE;
}

static void PutBuffer(ghal_dos_mem *own)
{
    if (own->ptr)
	ghal_dos_mem_free(own);
}

Boolean Int2f(CDRegs *r, void *buf, word size)
{
    ghal_dos_mem own, *m = NULL;
    Boolean carry;

    if (!buf || !size) {
	return Call(r, NULL);
    }
    if (!GetBuffer(size, &own, &m)) {
	r->ax = CD_NOT_INSTALLED;
	return TRUE;
    }
    memcpy(m->ptr, buf, size);
    r->bx = 0;
    carry = Call(r, m);
    memcpy(buf, m->ptr, size);
    PutBuffer(&own);
    return carry;
}

/* a call that fills a buffer at ES:BX */
static word WithBuffer(word ax, word cx, word dx, void *buf, word size,
		       Boolean in)
{
    CDRegs r;

    memset(&r, 0, sizeof(r));
    r.ax = ax;
    r.cx = cx;
    r.dx = dx;
    if (in) {
	return Int2f(&r, buf, size) ? Error(&r) : 0;
    } else {
	ghal_dos_mem own, *m = NULL;
	word err;

	if (!GetBuffer(size, &own, &m))
	    return CD_NOT_INSTALLED;
	memset(m->ptr, 0, size);
	err = Call(&r, m) ? Error(&r) : 0;
	memcpy(buf, m->ptr, size);
	PutBuffer(&own);
	return err;
    }
}

word CDGetDriveNumbers(word *firstDrive)
{
    CDRegs r;

    memset(&r, 0, sizeof(r));
    r.ax = CD_GET_DRIVE_NUMBER;
    if (firstDrive)
	*firstDrive = 0;
    if (!cdHave || Call(&r, NULL))
	return 0;
    if (firstDrive)
	*firstDrive = r.cx;
    return r.bx;
}

word CDGetDriveList(void *buf, word size)
{
    return WithBuffer(CD_GET_DRIVE_LIST, 0, 0, buf, size, FALSE);
}

word CDGetCopyright(word drive, char *buf)
{
    return WithBuffer(CD_GET_COPYRIGHT, drive, 0, buf, 38, FALSE);
}

word CDGetAbstract(word drive, char *buf)
{
    return WithBuffer(CD_GET_ABSTRACT, drive, 0, buf, 38, FALSE);
}

word CDGetBibliography(word drive, char *buf)
{
    return WithBuffer(CD_GET_BIBLIOGRAPHY, drive, 0, buf, 38, FALSE);
}

word CDGetVTOC(word drive, word index, void *buf, word *type)
{
    CDRegs r;
    ghal_dos_mem own, *m = NULL;
    Boolean carry;

    memset(&r, 0, sizeof(r));
    r.ax = CD_READ_VTOC;
    r.cx = drive;
    r.dx = index;
    if (!GetBuffer(2048, &own, &m))
	return CD_NOT_INSTALLED;
    carry = Call(&r, m);
    memcpy(buf, m->ptr, 2048);
    PutBuffer(&own);
    if (carry)
	return Error(&r);
    if (type)
	*type = r.ax;
    return 0;
}

/* the sectors as 2048 byte blocks; si:di the first (high:low) */
static word DiskTransfer(word ax, word drive, dword start, word sectors,
			 void *buf, Boolean read)
{
    CDRegs r;
    ghal_dos_mem own, *m = NULL;
    Boolean carry;
    dword bytes = (dword) sectors * 2048UL;

    if (bytes > 0xffffUL * 8)
	return CD_NOT_INSTALLED;
    memset(&r, 0, sizeof(r));
    r.ax = ax;
    r.cx = drive;
    r.dx = sectors;
    r.si = (word) (start >> 16);
    r.di = (word) start;
    if (!cdHave)
	return CD_NOT_INSTALLED;
    if (bytes <= BLOCK_SIZE) {
	m = &cdBlock;
	own.ptr = NULL;
    } else if (ghal_dos_mem_alloc(bytes, 0, &own) == GHAL_OK) {
	m = &own;
    } else {
	return CD_NOT_INSTALLED;
    }
    if (!read)
	memcpy(m->ptr, buf, bytes);
    carry = Call(&r, m);
    if (read)
	memcpy(buf, m->ptr, bytes);
    PutBuffer(&own);
    return carry ? Error(&r) : 0;
}

word CDGetDiskRead(word drive, dword start, word sectors, void *buf)
{
    return DiskTransfer(CD_DISK_READ, drive, start, sectors, buf, TRUE);
}

word CDGetDiskWrite(word drive, dword start, word sectors, const void *buf)
{
    return DiskTransfer(CD_DISK_WRITE, drive, start, sectors, (void *) buf,
			FALSE);
}

Boolean CDGetDriveCheck(word drive)
{
    CDRegs r;

    memset(&r, 0, sizeof(r));
    r.ax = CD_DRIVE_CHECK;
    r.cx = drive;
    if (!cdHave || Call(&r, NULL))
	return FALSE;
    return r.bx == 0xadad && r.ax != 0;
}

word CDGetExtenVersion(void)
{
    CDRegs r;

    memset(&r, 0, sizeof(r));
    r.ax = CD_MSCDEX_VERSION;
    if (!cdHave || Call(&r, NULL))
	return 0;
    return r.bx;
}

word CDGetDriveLetters(byte *buf, word size)
{
    return WithBuffer(CD_DRIVE_LETTERS, 0, 0, buf, size, FALSE);
}

word CDGetVolDescriptor(CDRegs *r)
{
    CDRegs c = *r;

    c.ax = CD_VOLUME_DESCRIPTORS;
    if (!cdHave)
	return CD_NOT_INSTALLED;
    if (Call(&c, NULL))
	return Error(&c);
    *r = c;
    return 0;
}

word CDGetDirectoryEntry(word drive, word flags, const char *path, void *buf)
{
    CDRegs r;
    ghal_dos_mem own, *m = NULL;
    word len = 1;
    Boolean carry;

    while (path[len - 1])
	len++;			/* with the NUL */

    /* the buffer (285 bytes) at 0, the path after it */
    if (!GetBuffer(CTL_OFFSET + 285 + len, &own, &m))
	return CD_NOT_INSTALLED;
    memset(m->ptr, 0, 285);
    memcpy((byte *) m->ptr + 288, path, len);
    memset(&r, 0, sizeof(r));
    r.ax = CD_DIRECTORY_ENTRY;
    r.cx = (word) (((flags & 0xff) << 8) | (drive & 0xff));
    r.si = m->segment;
    r.di = 288;
    {
	ghal_dos_regs d;
	ghal_status st;

	memset(&d, 0, sizeof(d));
	d.eax = r.ax;
	d.ecx = r.cx;
	d.es = m->segment;
	d.ds = m->segment;
	d.esi = 288;
	ghal_hostlock_enter();
	st = ghal_dos_int(MSCDEX_INT, &d);
	ghal_hostlock_leave();
	carry = st != GHAL_OK || (d.flags & 1);
	r.ax = (word) d.eax;
    }
    memcpy(buf, m->ptr, 285);
    PutBuffer(&own);
    return carry ? Error(&r) : 0;
}

/* ------------------------------------------------------------------
 * the requests (CD_SEND_REQUEST): a request of size bytes in the
 * block, with the control block (control, length) after it for IOCTL.
 * ------------------------------------------------------------------ */

static word NotReady(void)
{
    return CDS_ERROR | DRIVE_NOT_READY;
}

/*
 * The request in req (reqSize bytes, the header's command and size set by
 * the caller): sent as it is; the status word of its header back.  If
 * control is not NULL it is the control block of an IOCTL request: copied
 * to the block, the request's transfer address set to it, copied back
 * when the drive filled it (input).
 */
static word Send(word drive, byte *req, word reqSize, void *control,
		 word ctlLength, Boolean input)
{
    CDRegs r;
    byte *blk;
    CDRequestHeader *h;
    word status;

    if (!cdHave)
	return NotReady();
    blk = cdBlock.ptr;
    memcpy(blk + REQ_OFFSET, req, reqSize);
    if (control) {
	IoctlRequest *io = (IoctlRequest *) (blk + REQ_OFFSET);

	memcpy(blk + CTL_OFFSET, control, ctlLength);
	io->IO_transferOff = CTL_OFFSET;
	io->IO_transferSeg = cdBlock.segment;
	io->IO_numBytes = ctlLength;
    }
    h = (CDRequestHeader *) (blk + REQ_OFFSET);
    h->CD_addressHeader = sizeof(CDRequestHeader);
    h->CD_subunit = 0;
    h->CD_status = 0;
    memset(&r, 0, sizeof(r));
    r.ax = CD_SEND_REQUEST;
    r.cx = drive;
    (void) Call(&r, &cdBlock);
    status = ((CDRequestHeader *) (blk + REQ_OFFSET))->CD_status;
    if (control && input)
	memcpy(control, blk + CTL_OFFSET, ctlLength);
    return status;
}

/* a request that is nothing but its header */
static word Header(word drive, byte code)
{
    CDRequestHeader h;

    memset(&h, 0, sizeof(h));
    h.CD_code = code;
    return Send(drive, (byte *) &h, sizeof(h), NULL, 0, FALSE);
}

word CDInit(word drive)
{
    /* InitStruct: the header, InitUnits, EndAddress, BPBPointer,
     * BlockNumber (the asm sends the header's size only) */
    return Header(drive, CDSR_INIT);
}

word CDInputFlush(word drive)
{
    return Header(drive, CDSR_INPUT_FLUSH);
}

word CDOutputFlush(word drive)
{
    return Header(drive, CDSR_OUTPUT_FLUSH);
}

word CDDeviceOpen(word drive)
{
    return Header(drive, CDSR_DEVICE_OPEN);
}

word CDDeviceClose(word drive)
{
    return Header(drive, CDSR_DEVICE_CLOSE);
}

word CDStopAudio(word drive)
{
    return Header(drive, CDSR_STOP_AUDIO);
}

word CDResumeAudio(word drive)
{
    return Header(drive, CDSR_RESUME_AUDIO);
}

static word Ioctl(word drive, byte code, void *control, word length,
		  Boolean input)
{
    IoctlRequest io;

    memset(&io, 0, sizeof(io));
    io.IO_Header.CD_code = code;
    if (length > CTL_MAX)
	return CDS_ERROR | GENERAL_FAILURE;
    return Send(drive, (byte *) &io, sizeof(io), control, length, input);
}

word CDIOCTLInput(word drive, void *control, word length)
{
    return Ioctl(drive, CDSR_IOCTL_INPUT, control, length, TRUE);
}

word CDIOCTLOutput(word drive, void *control, word length)
{
    return Ioctl(drive, CDSR_IOCTL_OUTPUT, control, length, FALSE);
}

word CDReadAddressDeviceHeader(word drive, Raddr *p)
{
    p->ReturnCode = CDI_RETURN_ADDRESS_DEVICE_HEADER;
    return CDIOCTLInput(drive, p, LENGTH_RETURN_ADDRESS);
}

word CDHeadLocation(word drive, byte addrMode, LocHead *p)
{
    p->AddrMode = addrMode;
    p->LocCode = CDI_HEAD_LOCATION;
    return CDIOCTLInput(drive, p, LENGTH_HEAD_LOCATION);
}

word CDAudioChannelInfo(word drive, AudInfo *p)
{
    p->AudInfoCode = CDI_AUDIO_CHANNEL_INFO;
    return CDIOCTLInput(drive, p, LENGTH_AUDIO_INFO);
}

word CDReadDriveBytes(word drive, RDrvBytes *p)
{
    p->RDrvCode = CDI_READ_DRIVE_BYTES;
    return CDIOCTLInput(drive, p, LENGTH_READ_DRIVE);
}

word CDDeviceStatus(word drive, DevStat *p)
{
    p->DevCode = CDI_DEVICE_STATUS;
    return CDIOCTLInput(drive, p, LENGTH_DEVICE_STATUS);
}

word CDSectorSize(word drive, SectSize *p)
{
    p->SectCode = CDI_RETURN_SECTOR_SIZE;
    return CDIOCTLInput(drive, p, LENGTH_SECTOR_SIZE);
}

word CDVolumeSize(word drive, VolSize *p)
{
    p->VolCode = CDI_RETURN_VOLUME_SIZE;
    return CDIOCTLInput(drive, p, LENGTH_VOLUME_SIZE);
}

word CDMediaChanged(word drive, MedChng *p)
{
    p->MediaCode = CDI_MEDIA_CHANGED;
    return CDIOCTLInput(drive, p, LENGTH_MEDIA_CHANGED);
}

word CDAudioDiskInfo(word drive, DiskInfo *p)
{
    p->DiskCode = CDI_AUDIO_DISK_INFO;
    return CDIOCTLInput(drive, p, LENGTH_AUDIO_DISK);
}

word CDAudioTrackInfo(word drive, byte track, TnoInfo *p)
{
    p->TnoCode = CDI_AUDIO_TRACK_INFO;
    p->TrackNum = track;
    return CDIOCTLInput(drive, p, LENGTH_AUDIO_TRACK);
}

word CDQChannelInfo(word drive, Qinfo *p)
{
    p->QCode = CDI_AUDIO_QCHANNEL_INFO;
    return CDIOCTLInput(drive, p, LENGTH_Q_CHANNEL);
}

word CDSubChannelInfo(word drive, SubChannelInfo *p)
{
    p->SubCode = CDI_AUDIO_SUBCHANNEL_INFO;
    return CDIOCTLInput(drive, p, LENGTH_SUB_CHANNEL);
}

word CDUpcCode(word drive, UPCCode *p)
{
    p->UPC_Code = CDI_UPC_CODE;
    return CDIOCTLInput(drive, p, LENGTH_UPC_CODE);
}

word CDAudioStatus(word drive, AudStat *p)
{
    p->AudCode = CDI_AUDIO_STATUS_INFO;
    return CDIOCTLInput(drive, p, LENGTH_AUDIO_STATUS);
}

word CDEjectDisk(word drive)
{
    EjectStruct e;

    e.EjectCode = EJECT_DISK;
    e.zero = 0;
    return CDIOCTLOutput(drive, &e, LENGTH_EJECT_DISK);
}

word CDLockDoor(word drive, Boolean lock)
{
    LockDoor l;

    l.LockCode = LOCK_DOOR;
    l.LockDr = lock ? 1 : 0;
    return CDIOCTLOutput(drive, &l, LENGTH_LOCK_DOOR);
}

word CDResetDrive(word drive)
{
    ResetDrv d;

    d.ResetCode = RESET_DRIVE;
    d.zero = 0;
    return CDIOCTLOutput(drive, &d, LENGTH_RESET_DRIVE);
}

word CDAudioChannelControl(word drive, byte chan0, byte chan1,
			   byte volume0, byte volume1)
{
    AudioOutInfo a;

    memset(&a, 0, sizeof(a));
    a.AOI_Code = AUDIO_CONTROL;
    a.AOI_InputChan0 = chan0;
    a.AOI_Volume0 = volume0;
    a.AOI_InputChan1 = chan1;
    a.AOI_Volume1 = volume1;
    return CDIOCTLOutput(drive, &a, LENGTH_AUDIO_CONTROL);
}

word CDCloseTray(word drive)
{
    byte code = CLOSE_TRAY;

    return CDIOCTLOutput(drive, &code, LENGTH_CLOSE_TRAY);
}

word CDSeek(word drive, byte addrMode, dword startSector)
{
    SeekRequest s;

    memset(&s, 0, sizeof(s));
    s.SR_Header.CD_code = CDSR_SEEK;
    s.SR_addressMode = addrMode;
    s.SR_startSector = startSector;
    return Send(drive, (byte *) &s, sizeof(s), NULL, 0, FALSE);
}

word CDPlayAudio(word drive, byte addrMode, dword startSector,
		 dword numSectors)
{
    PlayRequest p;

    memset(&p, 0, sizeof(p));
    p.PR_Header.CD_code = CDSR_PLAY_AUDIO;
    p.PR_addressMode = addrMode;
    p.PR_startSector = startSector;
    p.PR_numSectors = numSectors;
    return Send(drive, (byte *) &p, sizeof(p), NULL, 0, FALSE);
}

/*
 * The long reads and writes: the data in a block of its own, the
 * request's transfer address its far address.  ReadLong's RL_errorPtr
 * overlays MSCDEX's data read mode, interleave size and skip factor: its
 * low byte 1 is raw (2352 bytes a sector), else cooked (2048).
 */
static word LongTransfer(word drive, byte code, void *req, word reqSize,
			 word sectors, word sectorSize, void *data,
			 Boolean read)
{
    ghal_dos_mem m;
    byte *r = req;
    word status;
    dword bytes = (dword) sectors * sectorSize;

    if (!cdHave)
	return NotReady();
    if (bytes > 0x7fffUL * 16 ||
	ghal_dos_mem_alloc(bytes ? bytes : 1, 0, &m) != GHAL_OK)
	return CDS_ERROR | GENERAL_FAILURE;
    if (!read && data)
	memcpy(m.ptr, data, bytes);
    ((CDRequestHeader *) r)->CD_code = code;
    /* transfer address at 14: offset, then segment */
    r[14] = 0;
    r[15] = 0;
    r[16] = (byte) m.segment;
    r[17] = (byte) (m.segment >> 8);
    status = Send(drive, r, reqSize, NULL, 0, FALSE);
    if (read && data)
	memcpy(data, m.ptr, bytes);
    ghal_dos_mem_free(&m);
    return status;
}

word CDReadLong(word drive, ReadLong *req, void *data)
{
    word size = ((byte) req->RL_errorPtr == 1) ? 2352 : 2048;

    return LongTransfer(drive, CDSR_READ_LONG, req, sizeof(*req),
			req->RL_numSectors, size, data, TRUE);
}

word CDReadLongPrefetch(word drive, ReadLongPre *req)
{
    ((CDRequestHeader *) req)->CD_code = CDSR_READ_LONG_PRE;
    return Send(drive, (byte *) req, sizeof(*req), NULL, 0, FALSE);
}

word CDWriteLong(word drive, WriteL *req, const void *data)
{
    word size = req->RLP_readMode == 1 ? 2352 : 2048;

    return LongTransfer(drive, CDSR_WRITE_LONG, req, sizeof(*req),
			req->RLP_numSectors, size, (void *) data, FALSE);
}

word CDWriteLongVerify(word drive, WriteLV *req, const void *data)
{
    word size = req->RLP_readMode == 1 ? 2352 : 2048;

    return LongTransfer(drive, CDSR_WRITE_LONG_VERIFY, req, sizeof(*req),
			req->RLP_numSectors, size, (void *) data, FALSE);
}

/* ------------------------------------------------------------------ */

dword ConvertRedBookToAbsolute(dword redBook)
{
    RBStruct rb;

    memcpy(&rb, &redBook, sizeof(rb));
    return (dword) rb.Minute * 60UL * 75UL + (dword) rb.Second * 75UL +
	   rb.Frame - 150UL;
}

word CDPlayTrack(word drive, byte startTrack, byte endTrack)
{
    DiskInfo disk;
    TnoInfo start, end;
    dword endSector, startSector;

    memset(&disk, 0, sizeof(disk));
    memset(&start, 0, sizeof(start));
    memset(&end, 0, sizeof(end));
    (void) CDStopAudio(drive);			/* the drive must stop */
    (void) CDAudioDiskInfo(drive, &disk);	/* the last track, the
						   lead-out */
    (void) CDAudioTrackInfo(drive, startTrack, &start);
    startSector = start.StartPoint;		/* Red Book, as the asm */
    if (endTrack > disk.HiTrackNum) {
	endSector = disk.LeadOut;
    } else {
	(void) CDAudioTrackInfo(drive, endTrack, &end);
	endSector = end.StartPoint;
    }
    return CDPlayAudio(drive, RED_BOOK_MODE, startSector,
		       ConvertRedBookToAbsolute(endSector) -
		       ConvertRedBookToAbsolute(startSector));
}
