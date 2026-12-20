/*
 * CDAMain.c -- the CD audio driver (cdados.geo) in C, beside CDAMain.asm:
 * the drive data the driver reads at its start and the pass-through of a
 * request to MSCDEX (INT 2Fh, AX=1510h) through the GHAL.  See cdados.h
 * for what Port32 changed (Port32/ABI.md section 13eh).
 *
 * Where the host has no MSCDEX (every host but dos32) the MSCDEX backend
 * finds no drive; the mock drive (cdaMock.c) can stand in for one.
 */
#include "cdados.h"
#include "ghal.h"

#include <string.h>

/* the drive data (the asm's udata) */
static byte numDrives;
static word mscdexVersion;
static byte mscdexValid;		/* MSCDEX >= 2.1: requests are passed on */
static byte driverHeads[CDA_MAX_DRIVES + 1];	/* the subunit numbers */
static byte driveLetters[CDA_MAX_DRIVES + 1];	/* zero ended */
static const CDABackend *backend;

/* ------------------------------------------------------ the MSCDEX backend */

#define MSCDEX_INT	0x2f
#define BLOCK_SIZE	4096
#define DATA_OFFSET	64

static ghal_dos_mem block;
static Boolean haveBlock;

/* AX=15xxh with the registers r; the carry is TRUE on failure */
static Boolean Int2f(ghal_dos_regs *d)
{
    ghal_status st;

    ghal_hostlock_enter();			/* SysLockBIOS */
    st = ghal_dos_int(MSCDEX_INT, d);
    ghal_hostlock_leave();
    return st != GHAL_OK;
}

static Boolean BlockAlloc(void)
{
    if (!haveBlock)
	haveBlock = ghal_dos_mem_alloc(BLOCK_SIZE, 0, &block) == GHAL_OK;
    return haveBlock;
}

static byte MscdexNumDrives(void)
{
    ghal_dos_regs d;

    memset(&d, 0, sizeof(d));
    d.eax = 0x1500;
    d.ebx = 0;
    if (Int2f(&d))
	return 0;
    return (byte) d.ebx;
}

static word MscdexVersion(void)
{
    ghal_dos_regs d;

    memset(&d, 0, sizeof(d));
    d.eax = 0x150c;
    d.ebx = 0x0100;
    if (Int2f(&d))
	return 0;
    return (word) d.ebx;
}

/* AL=0Dh, the drive letters, or AL=01h, the 5 bytes of each drive */
static void MscdexList(word ax, byte *buf, word size)
{
    ghal_dos_regs d;

    if (!BlockAlloc())
	return;
    memset(block.ptr, 0, size);
    memset(&d, 0, sizeof(d));
    d.eax = ax;
    d.ebx = 0;
    d.es = block.segment;
    if (!Int2f(&d))
	memcpy(buf, block.ptr, size);
}

static void MscdexLetters(byte *buf)
{
    MscdexList(0x150d, buf, CDA_MAX_DRIVES);
}

static void MscdexCall(byte letter, CDARequest *rq, void *data, word size)
{
    ghal_dos_regs d;

    if (!BlockAlloc() || size > BLOCK_SIZE - DATA_OFFSET)
	return;
    if (data && size) {
	memcpy((byte *) block.ptr + DATA_OFFSET, data, size);
	/* the real-mode far pointer to the control block */
	rq->values.table.address = DATA_OFFSET | (dword) block.segment << 16;
    }
    memcpy(block.ptr, rq, sizeof(*rq));
    memset(&d, 0, sizeof(d));
    d.eax = 0x1510;
    d.ecx = letter;
    d.ebx = 0;
    d.es = block.segment;
    if (Int2f(&d))
	return;
    memcpy(rq, block.ptr, sizeof(*rq));
    if (data && size)
	memcpy(data, (byte *) block.ptr + DATA_OFFSET, size);
}

const CDABackend cdaMscdexBackend = {
    MscdexNumDrives, MscdexVersion, MscdexLetters, MscdexCall
};

/* ------------------------------------------------------------ the routines */

/* CDAGetNumDrives, CDAGetVersion: what the init function stored */
byte CDAGetNumDrives(void)
{
    return numDrives;
}

word CDAGetVersion(void)
{
    return mscdexVersion;
}

/* CDAGetDrives: up to 26 letters, zero ended, into buf (27 bytes) */
void CDAGetDrives(byte *buf)
{
    memcpy(buf, driveLetters, sizeof(driveLetters));
}

/*
 * CDAInit: the number of drives and the version (loading always works:
 * the application has to see that there is no drive); with MSCDEX 2.1 or
 * later the letters and the subunit numbers (the OpenDOS NWCDEX bug).
 */
void CDAInit(void)
{
    byte heads[5 * CDA_MAX_DRIVES];
    int i;

    numDrives = 0;
    mscdexVersion = 0;
    mscdexValid = 0;
    memset(driverHeads, 0, sizeof(driverHeads));
    memset(driveLetters, 0, sizeof(driveLetters));
    backend = CDAMockWanted() ? &cdaMockBackend : &cdaMscdexBackend;
    numDrives = backend->numDrives();
    if (!numDrives)
	return;
    mscdexVersion = backend->version();
    if ((mscdexVersion >> 8) < 2 || (mscdexVersion & 0xff) == 0)
	return;				/* not 2.1: no calls through MSCDEX */
    mscdexValid = 1;
    backend->letters(driveLetters);
    if (backend == &cdaMscdexBackend) {
	memset(heads, 0, sizeof(heads));
	MscdexList(0x1501, heads, sizeof(heads));
	for (i = 0; i < CDA_MAX_DRIVES; i++)
	    driverHeads[i] = heads[i * 5];
    }
}

void CDAExit(void)
{
    if (haveBlock) {
	ghal_dos_mem_free(&block);
	haveBlock = FALSE;
    }
    numDrives = 0;
    mscdexValid = 0;
}

/* CDACallDriver: the request for the drive of the letter (A = 0) */
void CDACallDriver(byte letter, CDARequest *rq, void *data, word size)
{
    int i = 0;

    while (driveLetters[i] && driveLetters[i] != letter)
	i++;
    if (!driveLetters[i])
	i = 0;
    rq->subunit = driverHeads[i];		/* the subunit number */
    if (mscdexValid)
	backend->call(letter, rq, data, size);
}
