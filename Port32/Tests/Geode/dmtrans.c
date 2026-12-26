/*
 * dmtrans.c -- a mailbox transport driver (token chars "MBTD", id 5,
 * manufacturer 4) for the test of the Message layer: it accepts only the
 * body format with id 2, and makes the file PRIVDATA/dmtrans.deleted
 * when a message is deleted.
 */
#include <geos.h>
#include <geode.h>
#include <driver.h>
#include <file.h>
#include <geosdriver.h>
#include "mailboxInt.h"

static Boolean TransStrategy(word function, DriverRegs *r);

struct {
    DriverInfoStruct	info;
    dword		token;
    word		attrs;
    word		maxAddressSize;
} DriverTable = {
    { DRIVER_STRATEGY(TransStrategy), 0, DRIVER_TYPE_MAILBOX_TRANSPORT },
    0x00040005, MBTC_MESSAGE_RETRIEVE, 0
};

static Boolean TransStrategy(word function, DriverRegs *r)
{
    switch (function) {
    case DR_MBTD_CHOOSE_FORMAT:
	r->DR_ax = ((MailboxDataFormat *) r->DR_farPtr)[0].MDF_id == 2
		   ? 0 : (dword) -1;
	return FALSE;
    case DR_MBTD_RETRIEVE_MESSAGES:
	FileSetStandardPath(SP_PRIVATE_DATA);
	FileClose(FileCreate("dmtrans.retrieved",
			     FILE_CREATE_TRUNCATE | FCF_NATIVE |
			     FILE_ACCESS_RW | FILE_DENY_NONE, 0), FALSE);
	return FALSE;
    case DR_MBTD_GET_ADDRESS_MEDIUM: {
	MBTDMediumMapArgs *a = r->DR_farPtr;
	const byte *addr = a->MBTDMMA_transAddr;

	/* an address starting with x is no address; the medium is 7 of
	 * manufacturer 4, the unit the first byte */
	if (!a->MBTDMMA_transAddrLen || addr[0] == 'x')
	    return TRUE;
	a->MBTDMMA_medium.MET_id = 7;
	a->MBTDMMA_medium.MET_manuf = 4;
	a->MBTDMMA_unitType = MUT_INT;
	a->MBTDMMA_unit = addr[0];
	return FALSE;
    }
    case DR_MBTD_GET_MAX_ADDRESS_SIZE:
	r->DR_ax = 8;
	return FALSE;
    case DR_MBTD_DELETE:
	FileSetStandardPath(SP_PRIVATE_DATA);
	FileClose(FileCreate("dmtrans.deleted",
			     FILE_CREATE_TRUNCATE | FCF_NATIVE |
			     FILE_ACCESS_RW | FILE_DENY_NONE, 0), FALSE);
	return FALSE;
    }
    return FALSE;
}
