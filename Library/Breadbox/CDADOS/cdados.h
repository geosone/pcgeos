/*
 * cdados.h -- the interface of the CD audio driver (cdados.geo), shared
 * by the driver and Library/Breadbox/CDAudio (Port32/ABI.md 13eh).
 *
 * The driver is the pass-through to MSCDEX of the 16-bit build: the
 * strategy routine has the four standard functions and five of its own
 * (the asm's jump table).  The library keeps the MSCDEX request header
 * (a CDARequest, the packed layout of the device request) and hands it
 * over with the control block of an IOCTL request; the driver puts the
 * address of the block into the header where the host needs one (on dos32
 * a block of conventional memory, the real-mode far pointer).
 *
 * Where there is no MSCDEX (every host but dos32) the driver can run a
 * file-backed mock drive instead (cdaMock.c): the environment variable
 * GEOS_CDAUDIO_MOCK names a text file that describes the disk
 *	drive <letter>		the drive letter (default D)
 *	speed <n>		time runs n times faster while playing
 *	upc <14 digits>		the UPC of the disk (default none)
 *	audio <seconds>		a track (any number up to 99, in order)
 *	data <seconds>		a data track
 * The disk can be changed: eject, rewrite the file, close the tray.  No
 * real CD drive or block device is ever opened.
 */
#ifndef CDADOS_H
#define CDADOS_H

#include <geos.h>
#include <geosdriver.h>

/* the driver functions of the strategy routine (after DR_UNSUSPEND) */
#define CDA_GET_NUM_DRIVES	8	/* DR_ax: the number of drives */
#define CDA_GET_VERSION		10	/* DR_ax: MSCDEX version (major<<8|minor) */
#define CDA_GET_DRIVES		12	/* DR_farPtr: 27 bytes for the letters */
#define CDA_GET_DRIVER_INFO	14	/* the asm's internal one: no longer used */
#define CDA_CALL_DRIVER		16	/* DR_cx: the drive letter (A = 0),
					 * DR_farPtr: the CDARequest,
					 * DR_dsSi: the IOCTL block, DR_dx: its
					 * size (0: none) */

/* the request header of the device (26 bytes) */
typedef struct GEOS_PACKED {
    byte	size;		/* 00 */
    byte	subunit;	/* 01 */
    byte	function;	/* 02 */
    word	status;		/* 03 */
    byte	reserved[8];	/* 05 */
    byte	mode;		/* 0d */
    union {
	struct GEOS_PACKED {
	    dword	address;	/* 0e (the library leaves it to the driver) */
	    word	length;		/* 12 */
	    word	reserved1;	/* 14 */
	    dword	reserved2;	/* 16 */
	} table;
	struct GEOS_PACKED {
	    dword	reserved1;	/* 0e */
	    word	reserved2;	/* 12 */
	    dword	position;	/* 14 */
	} seek;
	struct GEOS_PACKED {
	    dword	start;		/* 0e */
	    dword	number;		/* 12 */
	    word	reserved1;	/* 16 */
	} play;
    } values;
} CDARequest;

/* the device request commands */
#define CDA_RQ_INIT		0
#define CDA_RQ_IOCTL_INPUT	3
#define CDA_RQ_IOCTL_OUTPUT	12
#define CDA_RQ_OPEN		13
#define CDA_RQ_CLOSE		14
#define CDA_RQ_READ_LONG	128
#define CDA_RQ_SEEK		131
#define CDA_RQ_PLAY		132
#define CDA_RQ_STOP		133
#define CDA_RQ_RESUME		136

/* the status word of a request */
#define CDA_ST_DONE		0x0100
#define CDA_ST_BUSY		0x0200
#define CDA_ST_ERROR		0x8000

/* the strategy routine and the two backends (cdaMock.c, the MSCDEX
 * calls of CDAMain.c) */
Boolean CDAStrategy(word function, DriverRegs *r);

#define CDA_MAX_DRIVES		26

/* a backend: the drives, the MSCDEX version, a request */
typedef struct {
    byte	(*numDrives)(void);
    word	(*version)(void);
    void	(*letters)(byte *buf);		/* 0..25, zero ended */
    void	(*call)(byte letter, CDARequest *rq, void *data, word size);
} CDABackend;

extern const CDABackend cdaMockBackend;
extern const CDABackend cdaMscdexBackend;

/* TRUE if the mock is asked for (the file is read and is a disk) */
Boolean CDAMockWanted(void);

#endif
