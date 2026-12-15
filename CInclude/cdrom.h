/*
 * cdrom.h -- the CD-ROM library (cdrom.geo, Library/CDRom): the MSCDEX
 * calls (INT 2Fh, AH 15h) for the CD player and the CD-ROM drivers.  The
 * C API of the 16-bit library's register interface (Include/cdrom.def,
 * Library/CDRom/cdextensions.asm); Port32/ABI.md 13cz.
 *
 *   - The buffers and request blocks are host memory.  The library
 *     copies them to conventional memory for the real-mode call and
 *     back (the asm passed them as ES:BX and DS:DI), so they need no
 *     special allocation.
 *   - The drive is the CD-ROM drive number (0 = A:), as the asm's CX.
 *   - The request functions (those over CD_SEND_REQUEST) return the
 *     status word of the request header, as the asm's AX: CDS_ERROR
 *     (bit 15) on an error, its code in the low byte, CDS_DONE (bit 8)
 *     when the drive did it.
 *   - The INT 2Fh calls return the error code of the asm's AX when it
 *     set the carry, else 0.
 *   - Where the host has no MSCDEX (not dos32, or no CD-ROM driver in
 *     DOS) CDGetDriveNumbers is 0 and every other call fails: the
 *     request functions with CDS_ERROR | DRIVE_NOT_READY, the others
 *     with CD_NOT_INSTALLED.
 */
#ifndef _CDROM_H_
#define _CDROM_H_

#include <geos.h>

/* the MSCDEX calls, AX of INT 2Fh */
#define CD_GET_DRIVE_NUMBER	0x1500
#define CD_GET_DRIVE_LIST	0x1501
#define CD_GET_COPYRIGHT	0x1502
#define CD_GET_ABSTRACT		0x1503
#define CD_GET_BIBLIOGRAPHY	0x1504
#define CD_READ_VTOC		0x1505
#define CD_DISK_READ		0x1508
#define CD_DISK_WRITE		0x1509
#define CD_DRIVE_CHECK		0x150b
#define CD_MSCDEX_VERSION	0x150c
#define CD_DRIVE_LETTERS	0x150d
#define CD_VOLUME_DESCRIPTORS	0x150e
#define CD_DIRECTORY_ENTRY	0x150f
#define CD_SEND_REQUEST		0x1510

/* the command codes of CD_SEND_REQUEST (CDSendRequestCode) */
#define CDSR_INIT		0
#define CDSR_IOCTL_INPUT	3
#define CDSR_INPUT_FLUSH	7
#define CDSR_OUTPUT_FLUSH	11
#define CDSR_IOCTL_OUTPUT	12
#define CDSR_DEVICE_OPEN	13
#define CDSR_DEVICE_CLOSE	14
#define CDSR_READ_LONG		128
#define CDSR_READ_LONG_PRE	130
#define CDSR_SEEK		131
#define CDSR_PLAY_AUDIO		132
#define CDSR_STOP_AUDIO		133
#define CDSR_WRITE_LONG		134
#define CDSR_WRITE_LONG_VERIFY	135
#define CDSR_RESUME_AUDIO	136

/* the addressing modes (CDAddressType) */
#define HSG_MODE		0
#define RED_BOOK_MODE		1

/* the disk types (CDDiskType) */
#define DISK_NOT_AUDIO		0
#define DISK_AUDIO		1

/* the error codes of the status word (Int2fError) */
#define WRITE_PROTECT		0
#define UNKNOWN_UNIT		1
#define DRIVE_NOT_READY		2
#define UNKNOWN_COMMAND		3
#define CRC_ERROR		4
#define SEEK_ERROR		6
#define UNKNOWN_MEDIA		7
#define SECTOR_NOT_FOUND	8
#define PRINTER_OUT		9
#define WRITE_FAULT		10
#define READ_FAULT		11
#define GENERAL_FAILURE		12
#define BAD_DISK_CHANGE		15

/* the audio status (CDRomAudioStatus) */
#define CAS_INVALID		0
#define CAS_STOPPED		1
#define CAS_PAUSED		2
#define CAS_PLAYING		3

/* the status word of a request (CDStatus) */
#define CDS_ERROR		0x8000
#define CDS_BUSY		0x0200
#define CDS_DONE		0x0100
#define CDS_ERROR_CODE		0x00ff

/* the error of the INT 2Fh calls and the request functions when MSCDEX is
 * not there (not an MSCDEX error: it does not fit the low byte) */
#define CD_NOT_INSTALLED	0x0100

/* the request header */
typedef struct GEOS_PACKED {
    byte	CD_addressHeader;	/* its length */
    byte	CD_subunit;
    byte	CD_code;		/* the command (CDSR_...) */
    word	CD_status;
    byte	CD_Reserved[8];
} CDRequestHeader;

/* the length of the control blocks of IOCTL input */
#define LENGTH_RETURN_ADDRESS	5
#define LENGTH_HEAD_LOCATION	6
#define LENGTH_AUDIO_INFO	9
#define LENGTH_READ_DRIVE	130
#define LENGTH_DEVICE_STATUS	5
#define LENGTH_SECTOR_SIZE	4
#define LENGTH_VOLUME_SIZE	5
#define LENGTH_MEDIA_CHANGED	2
#define LENGTH_AUDIO_DISK	7
#define LENGTH_AUDIO_TRACK	7
#define LENGTH_Q_CHANNEL	11
#define LENGTH_SUB_CHANNEL	13
#define LENGTH_UPC_CODE		11
#define LENGTH_AUDIO_STATUS	11

/* the codes of the control blocks of IOCTL input (CDInputEquate) */
#define CDI_RETURN_ADDRESS_DEVICE_HEADER 0
#define CDI_HEAD_LOCATION	1
#define CDI_AUDIO_CHANNEL_INFO	4
#define CDI_READ_DRIVE_BYTES	5
#define CDI_DEVICE_STATUS	6
#define CDI_RETURN_SECTOR_SIZE	7
#define CDI_RETURN_VOLUME_SIZE	8
#define CDI_MEDIA_CHANGED	9
#define CDI_AUDIO_DISK_INFO	10
#define CDI_AUDIO_TRACK_INFO	11
#define CDI_AUDIO_QCHANNEL_INFO	12
#define CDI_AUDIO_SUBCHANNEL_INFO 13
#define CDI_UPC_CODE		14
#define CDI_AUDIO_STATUS_INFO	15

/* the control blocks of IOCTL output: codes and lengths */
#define EJECT_DISK		0
#define LOCK_DOOR		1
#define RESET_DRIVE		2
#define AUDIO_CONTROL		3
#define WRITE_DEVICE_CONTROL	4
#define CLOSE_TRAY		5
#define LENGTH_EJECT_DISK	1
#define LENGTH_LOCK_DOOR	2
#define LENGTH_RESET_DRIVE	1
#define LENGTH_AUDIO_CONTROL	9
#define LENGTH_CLOSE_TRAY	1

/* DevStat.Parameters (DevTypeStatus) */
#define DTS_DOOR_OPEN		0x00000001L
#define DTS_DOOR_LOCKED		0x00000002L	/* sic: 0 = locked */
#define DTS_RAW_COOKED		0x00000004L
#define DTS_READ_WRITE		0x00000008L
#define DTS_DATA_AUDIO		0x00000010L
#define DTS_INTERLEAVE		0x00000020L
#define DTS_PREFETCH		0x00000080L
#define DTS_MANIPULATION	0x00000100L
#define DTS_HSG_REDBOOK		0x00000200L
#define DTS_DISK_ABSENT		0x00000800L

/* AudStat.AudStatus: the paused bit */
#define AUDIO_PAUSED		0x0001

/* the media-changed answer (MediaChanged) */
#define MEDIA_CHANGED		((byte) -1)
#define DONT_KNOW		0
#define MEDIA_NOT_CHANGED	1

/* the control blocks of IOCTL input */
typedef struct GEOS_PACKED { byte ReturnCode; dword HeaderAddress; } Raddr;
typedef struct GEOS_PACKED { byte LocCode; byte AddrMode; dword HeadPosition; }
    LocHead;
typedef struct GEOS_PACKED {
    byte AudInfoCode;
    byte InputChan0, Volume0, InputChan1, Volume1;
    byte InputChan2, Volume2, InputChan3, Volume3;
} AudInfo;
typedef struct GEOS_PACKED { byte RDrvCode; byte count; byte Buffer[128]; }
    RDrvBytes;
typedef struct GEOS_PACKED { byte DevCode; dword Parameters; } DevStat;
typedef struct GEOS_PACKED { byte SectCode; byte SS_readMode;
			     word SS_sectorSize; } SectSize;
typedef struct GEOS_PACKED { byte VolCode; dword VolumeSize; } VolSize;
typedef struct GEOS_PACKED { byte MediaCode; byte CDMedia; } MedChng;
typedef struct GEOS_PACKED { byte DiskCode; byte LowTrackNum; byte HiTrackNum;
			     dword LeadOut; } DiskInfo;
typedef struct GEOS_PACKED { byte TnoCode; byte TrackNum; dword StartPoint;
			     byte TrackControl; } TnoInfo;
typedef struct GEOS_PACKED {
    byte QCode, Q_control, Q_trackNum, Q_index;
    byte Q_minutes, Q_seconds, Q_frame, Q_zero;
    byte Q_amin, Q_asec, Q_aframe;
} Qinfo;
typedef struct GEOS_PACKED { byte SubCode; dword SBFrame; dword SBTransfer;
			     dword SBNumSecs; } SubChannelInfo;
typedef struct GEOS_PACKED { byte UPC_Code; byte control; byte UpcString[7];
			     byte zero; byte Aframe; } UPCCode;
typedef struct GEOS_PACKED { byte AudCode; word AudStatus; dword StartLast;
			     dword EndLast; } AudStat;

/* the control blocks of IOCTL output */
typedef struct GEOS_PACKED { byte EjectCode; byte zero; } EjectStruct;
typedef struct GEOS_PACKED { byte LockCode; byte LockDr; } LockDoor;
typedef struct GEOS_PACKED { byte ResetCode; byte zero; } ResetDrv;
typedef struct GEOS_PACKED {
    byte AOI_Code;
    byte AOI_InputChan0, AOI_Volume0, AOI_InputChan1, AOI_Volume1;
    byte AOI_InputChan2, AOI_Volume2, AOI_InputChan3, AOI_Volume3;
} AudioOutInfo;

/* the requests of the long reads, writes and the seek: the transfer
 * address is the library's (the data goes to and from the caller's
 * buffer) */
typedef struct GEOS_PACKED {
    CDRequestHeader RL_Header;
    byte	RL_addressMode;
    dword	RL_transferAddr;
    word	RL_numSectors;
    dword	RL_startSector;
    dword	RL_errorPtr;
} ReadLong;
typedef struct GEOS_PACKED {
    CDRequestHeader RLP_Header;
    byte	RLP_addressMode;
    dword	RLP_transferAddr;
    word	RLP_numSectors;
    dword	RLP_startSector;
    byte	RLP_readMode;
    byte	RLP_interleaveSize;
    byte	RLP_skipFactor;
} ReadLongPre, WriteL, WriteLV;

/* a Red Book address as a dword: frame, second, minute, 0 */
typedef struct GEOS_PACKED { byte Frame, Second, Minute, filler; } RBStruct;

/* the registers of an INT 2Fh call (Int2f) */
typedef struct {
    word	ax, bx, cx, dx, si, di;
} CDRegs;

/*
 * Int2f: INT 2Fh with r in and out.  buf, size: the buffer ES:BX points
 * to (copied there and back; NULL for none).  Returns TRUE when the
 * carry came back set.
 */
extern Boolean Int2f(CDRegs *r, void *buf, word size);

/* the MSCDEX calls: 0 or the error code of the carry */
extern word CDGetDriveNumbers(word *firstDrive);	/* returns the count */
extern word CDGetDriveList(void *buf, word size);	/* 5 bytes a drive */
extern word CDGetCopyright(word drive, char *buf);	/* 38 bytes */
extern word CDGetAbstract(word drive, char *buf);	/* 38 bytes */
extern word CDGetBibliography(word drive, char *buf);	/* 38 bytes */
extern word CDGetVTOC(word drive, word index, void *buf, word *type);
extern word CDGetDiskRead(word drive, dword start, word sectors, void *buf);
extern word CDGetDiskWrite(word drive, dword start, word sectors,
			   const void *buf);
extern Boolean CDGetDriveCheck(word drive);		/* an MSCDEX drive */
extern word CDGetExtenVersion(void);			/* 0, or major:minor */
extern word CDGetDriveLetters(byte *buf, word size);	/* drive numbers */
extern word CDGetVolDescriptor(CDRegs *r);
extern word CDGetDirectoryEntry(word drive, word flags, const char *path,
				void *buf);		/* 285 bytes */

/* the requests: the status word of the request header */
extern word CDInit(word drive);
extern word CDInputFlush(word drive);
extern word CDOutputFlush(word drive);
extern word CDDeviceOpen(word drive);
extern word CDDeviceClose(word drive);
extern word CDIOCTLInput(word drive, void *control, word length);
extern word CDIOCTLOutput(word drive, void *control, word length);
extern word CDReadAddressDeviceHeader(word drive, Raddr *p);
extern word CDHeadLocation(word drive, byte addrMode, LocHead *p);
extern word CDAudioChannelInfo(word drive, AudInfo *p);
extern word CDReadDriveBytes(word drive, RDrvBytes *p);
extern word CDDeviceStatus(word drive, DevStat *p);
extern word CDSectorSize(word drive, SectSize *p);
extern word CDVolumeSize(word drive, VolSize *p);
extern word CDMediaChanged(word drive, MedChng *p);
extern word CDAudioDiskInfo(word drive, DiskInfo *p);
extern word CDAudioTrackInfo(word drive, byte track, TnoInfo *p);
extern word CDQChannelInfo(word drive, Qinfo *p);
extern word CDSubChannelInfo(word drive, SubChannelInfo *p);
extern word CDUpcCode(word drive, UPCCode *p);
extern word CDAudioStatus(word drive, AudStat *p);
extern word CDEjectDisk(word drive);
extern word CDLockDoor(word drive, Boolean lock);
extern word CDResetDrive(word drive);
extern word CDAudioChannelControl(word drive, byte chan0, byte chan1,
				  byte volume0, byte volume1);
extern word CDCloseTray(word drive);
extern word CDSeek(word drive, byte addrMode, dword startSector);
extern word CDPlayAudio(word drive, byte addrMode, dword startSector,
			dword numSectors);
extern word CDStopAudio(word drive);
extern word CDResumeAudio(word drive);
/* data is the buffer (numSectors * the sector size of the mode) */
extern word CDReadLong(word drive, ReadLong *req, void *data);
extern word CDReadLongPrefetch(word drive, ReadLongPre *req);
extern word CDWriteLong(word drive, WriteL *req, const void *data);
extern word CDWriteLongVerify(word drive, WriteLV *req, const void *data);

/* a Red Book address (RBStruct as a dword) as an absolute sector:
 * 4500 * minutes + 75 * seconds + frames - 150 */
extern dword ConvertRedBookToAbsolute(dword redBook);
/* plays from startTrack to the start of endTrack (to the end of the disk
 * when endTrack is past the last track) */
extern word CDPlayTrack(word drive, byte startTrack, byte endTrack);

#endif
