/*
 * fileddEntry.c -- after fileddEntry.asm and fileddVariable.def: the driver
 * table and the strategy routine.  The functions get the registers of
 * mbDataDr.def in DriverRegs (a pointer is DR_farPtr, a dword DR_cx, ...;
 * Library/Mailbox/mailboxInt.h has the description of each); TRUE (the
 * carry) is an error, with the MailboxError in DR_ax.
 */
#include "fileddInt.h"

static Boolean FileDDStrategy(word function, DriverRegs *r);

/* the storage id GMSID_FILE of the manufacturer MANUFACTURER_ID_GEOWORKS,
 * as a token (manufacturer, id); the app-ref and the mbox-ref are the largest
 * that fit; the mbox-ref is made larger by the driver (the chunk is resized) */
const MBDDInfo DriverTable = {
    { DRIVER_STRATEGY(FileDDStrategy), 0, DRIVER_TYPE_MAILBOX_DATA },
    ((dword) MANUFACTURER_ID_GEOWORKS << 16) | GMSID_FILE,
    0,
    sizeof(FileDDMboxRef),
    sizeof(FileDDMaxAppRef)
};

static Boolean FileDDStrategy(word function, DriverRegs *r)
{
    switch (function) {
    case DR_MBDD_STORE_BODY:			return FileDDStoreBody(r);
    case DR_MBDD_READ_INITIALIZE:		return FileDDReadInitialize(r);
    case DR_MBDD_READ_NEXT_BLOCK:		return FileDDReadNextBlock(r);
    case DR_MBDD_READ_COMPLETE:			return FileDDReadComplete(r);
    case DR_MBDD_WRITE_INITIALIZE:		return FileDDWriteInitialize(r);
    case DR_MBDD_WRITE_NEXT_BLOCK:		return FileDDWriteNextBlock(r);
    case DR_MBDD_WRITE_COMPLETE:		return FileDDWriteComplete(r);
    case DR_MBDD_DELETE_BODY:			return FileDDDeleteBody(r);
    case DR_MBDD_GET_BODY:			return FileDDGetBody(r);
    case DR_MBDD_STEAL_BODY:			return FileDDGetBody(r);
    case DR_MBDD_BODY_SIZE:			return FileDDBodySize(r);
    case DR_MBDD_WRITE_CANCEL:			return FileDDWriteCancel(r);
    case DR_MBDD_DONE_WITH_BODY_AND_DELETE:	return FileDDDoneWithBodyAndDelete(r);
    case DR_MBDD_CHECK_INTEGRITY:		return FileDDCheckIntegrity(r);
    }
    /* init, exit, suspend, unsuspend and DR_MBDD_DONE_WITH_BODY: nothing */
    return FALSE;
}
