/*
 * CDAStrat.c -- the CD audio driver (cdados.geo) in C, beside
 * CDAStrat.asm: the strategy routine and the standard driver functions.
 * A simple pass-through of requests for a CD-ROM drive to MSCDEX (or to
 * the mock drive, see cdados.h).  The driver never fails to load, even
 * if there is no drive.
 */
#include "cdados.h"

#include <string.h>

extern byte CDAGetNumDrives(void);
extern word CDAGetVersion(void);
extern void CDAGetDrives(byte *buf);
extern void CDAInit(void);
extern void CDAExit(void);
extern void CDACallDriver(byte letter, CDARequest *rq, void *data, word size);

DriverInfoStruct DriverTable = {
    DRIVER_STRATEGY(CDAStrategy), 0, DRIVER_TYPE_OUTPUT
};

/* the carry of the asm: TRUE if the function failed */
Boolean CDAStrategy(word function, DriverRegs *r)
{
    switch (function) {
    case DR_INIT:
	CDAInit();
	break;
    case DR_EXIT:
	CDAExit();
	break;
    case DR_SUSPEND:
    case DR_UNSUSPEND:
	break;
    case CDA_GET_NUM_DRIVES:
	r->DR_ax = CDAGetNumDrives();
	break;
    case CDA_GET_VERSION:
	r->DR_ax = CDAGetVersion();
	break;
    case CDA_GET_DRIVES:
	if (r->DR_farPtr)
	    CDAGetDrives(r->DR_farPtr);
	break;
    case CDA_GET_DRIVER_INFO:		/* the asm's internal one, unused */
	break;
    case CDA_CALL_DRIVER:
	if (!r->DR_farPtr)
	    return TRUE;
	CDACallDriver((byte) r->DR_cx, r->DR_farPtr, r->DR_dsSi,
		      (word) r->DR_dx);
	break;
    default:
	return TRUE;
    }
    return FALSE;
}
