/*
 * spooltdMedium.c -- after spooltdMedium.asm: the medium of the transport,
 * the printer.
 */
#include "spooltdInt.h"

/* DR_cx, DR_dx = the medium: carry (TRUE) if it is the printer */
Boolean SpoolTDCheckMedium(DriverRegs *r)
{
    return (word) r->DR_cx == MANUFACTURER_ID_GEOWORKS &&
	   (word) r->DR_dx == GMID_PRINTER;
}

Boolean SpoolTDGetMaxAddressSize(DriverRegs *r)
{
    r->DR_ax = MAXIMUM_PRINTER_NAME_LENGTH + sizeof(JobParameters);
    return FALSE;
}

/* the medium of an address: the printer, the unit a block with its name
 * (the first MAXIMUM_PRINTER_NAME_LENGTH bytes of the address); the library
 * frees the block */
Boolean SpoolTDGetAddressMedium(DriverRegs *r)
{
    MBTDMediumMapArgs *a = r->DR_farPtr;
    MemHandle mh;
    byte *p;

    if (a->MBTDMMA_transAddrLen < MAXIMUM_PRINTER_NAME_LENGTH)
	return TRUE;
    a->MBTDMMA_medium.MET_manuf = MANUFACTURER_ID_GEOWORKS;
    a->MBTDMMA_medium.MET_id = GMID_PRINTER;
    a->MBTDMMA_unitType = MUT_MEM_BLOCK;
    mh = MemAlloc(MAXIMUM_PRINTER_NAME_LENGTH, HF_DYNAMIC, HAF_ZERO_INIT);
    if (!mh)
	return TRUE;
    p = MemLock(mh);
    memcpy(p, a->MBTDMMA_transAddr, MAXIMUM_PRINTER_NAME_LENGTH);
    MemUnlock(mh);
    a->MBTDMMA_unit = mh;
    return FALSE;
}

Boolean SpoolTDGetMediumParams(DriverRegs *r)
{
    MBTDGetMediumParamsArgs *p = r->DR_farPtr;

    p->MBTDGMPA_verb = SpoolTDLocalString(STS_VERB);
    p->MBTDGMPA_abbrev = SpoolTDLocalString(STS_ABBREV);
    p->MBTDGMPA_moniker = SpoolTDLocalString(STS_MONIKER);
    p->MBTDGMPA_significantAddrBytes = MAXIMUM_PRINTER_NAME_LENGTH;
    return FALSE;
}
