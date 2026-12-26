/*
 * vmtreeEntry.c -- after vmtreeEntry.asm and vmtreeVariable.def: the driver
 * table and the strategy routine (the registers: see fileddEntry.c and
 * Port32/ABI.md 13gl, 13gm).
 */
#include "vmtreeInt.h"

static Boolean VMTreeStrategy(word function, DriverRegs *r);

/* the storage id GMSID_VM_TREE of the manufacturer MANUFACTURER_ID_GEOWORKS */
const MBDDInfo DriverTable = {
    { DRIVER_STRATEGY(VMTreeStrategy), 0, DRIVER_TYPE_MAILBOX_DATA },
    ((dword) MANUFACTURER_ID_GEOWORKS << 16) | GMSID_VM_TREE,
    0,
    VMTMR_CHAIN_SIZE + FILE_LONGNAME_BUFFER_SIZE,
    sizeof(VMTreeAppRef)
};

static Boolean VMTreeStrategy(word function, DriverRegs *r)
{
    switch (function) {
    case DR_MBDD_STORE_BODY:			return VMTreeStoreBody(r);
    case DR_MBDD_READ_INITIALIZE:		return VMTreeReadInitialize(r);
    case DR_MBDD_READ_NEXT_BLOCK:		return VMTreeReadNextBlock(r);
    case DR_MBDD_READ_COMPLETE:			return VMTreeReadComplete(r);
    case DR_MBDD_WRITE_INITIALIZE:		return VMTreeWriteInitialize(r);
    case DR_MBDD_WRITE_NEXT_BLOCK:		return VMTreeWriteNextBlock(r);
    case DR_MBDD_WRITE_COMPLETE:		return VMTreeWriteComplete(r);
    case DR_MBDD_DELETE_BODY:			return VMTreeDeleteBody(r);
    case DR_MBDD_GET_BODY:			return VMTreeGetBody(r);
    case DR_MBDD_STEAL_BODY:			return VMTreeGetBody(r);
    case DR_MBDD_DONE_WITH_BODY:		return VMTreeDoneWithBody(r);
    case DR_MBDD_BODY_SIZE:			return VMTreeBodySize(r);
    case DR_MBDD_WRITE_CANCEL:			return VMTreeWriteCancel(r);
    case DR_MBDD_DONE_WITH_BODY_AND_DELETE:	return VMTreeDeleteBodyAppRef(r);
    case DR_MBDD_CHECK_INTEGRITY:		return VMTreeCheckIntegrity(r);
    }
    /* init, exit, suspend, unsuspend */
    return FALSE;
}
