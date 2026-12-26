/*
 * dmbody.c -- a mailbox data driver (token chars "MBDD", storage id 1,
 * manufacturer 4) for the test of the Message layer: the reference to
 * the body is the body itself.  Deleting a body makes the file
 * PRIVDATA/dmbody.deleted; a reference that starts with 'X' fails the
 * integrity check.
 */
#include <geos.h>
#include <geode.h>
#include <driver.h>
#include <file.h>
#include <lmem.h>
#include <string.h>
#include <geosdriver.h>
#include "mailboxInt.h"

static Boolean BodyStrategy(word function, DriverRegs *r);

struct {
    DriverInfoStruct	info;
    dword		token;
    word		attrs;
    word		mboxRefSize;
    word		appRefSize;
} DriverTable = {
    { DRIVER_STRATEGY(BodyStrategy), 0, DRIVER_TYPE_MAILBOX_DATA },
    0x00040001, 0, 8, 64
};

static Boolean BodyStrategy(word function, DriverRegs *r)
{
    MBDDBodyRefs *refs;

    switch (function) {
    case DR_MBDD_STORE_BODY:
	refs = r->DR_farPtr;
	if (refs->MBDDBR_appRefLen > 64) {
	    r->DR_ax = ME_DATA_DRIVER_CANNOT_STORE_MESSAGE_BODY;
	    return TRUE;
	}
	LMemReAlloc(refs->MBDDBR_mboxRef, refs->MBDDBR_appRefLen);
	memcpy(LMemDeref(refs->MBDDBR_mboxRef), refs->MBDDBR_appRef,
	       refs->MBDDBR_appRefLen);
	return FALSE;
    case DR_MBDD_GET_BODY:
    case DR_MBDD_STEAL_BODY:
	refs = r->DR_farPtr;
	if (refs->MBDDBR_mboxRefLen > refs->MBDDBR_appRefLen) {
	    r->DR_ax = ME_APP_REF_BUF_TOO_SMALL;
	    return TRUE;
	}
	memcpy(refs->MBDDBR_appRef, refs->MBDDBR_mboxPtr,
	       refs->MBDDBR_mboxRefLen);
	refs->MBDDBR_appRefLen = refs->MBDDBR_mboxRefLen;
	return FALSE;
    case DR_MBDD_DELETE_BODY:
	FileSetStandardPath(SP_PRIVATE_DATA);
	FileClose(FileCreate("dmbody.deleted",
			     FILE_CREATE_TRUNCATE | FCF_NATIVE |
			     FILE_ACCESS_RW | FILE_DENY_NONE, 0), FALSE);
	return FALSE;
    case DR_MBDD_DONE_WITH_BODY:
	return FALSE;
    case DR_MBDD_CHECK_INTEGRITY:
	return *(char *) r->DR_farPtr == 'X';
    }
    return FALSE;
}
