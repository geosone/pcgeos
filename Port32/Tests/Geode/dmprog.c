/*
 * dmprog.c -- a mailbox transport driver (token chars "MBTD", id 6,
 * manufacturer 4) for the display test of the Mailbox library's progress
 * boxes (Tests/Appl/test_mbui.c): it accepts the body format 2, takes
 * the medium 7 of manufacturer 4 (the unit is the address's first byte)
 * and reports progress while it "transmits": 30 percent, page 1 of 3, 512
 * bytes, a string; then it waits until the file PRIVDATA/dmprog.go is there
 * (the test looks at the box meanwhile), and ends the transmission with
 * what PRIVDATA/dmprog.mode says: o ok, l lost connection.
 */
#include <geos.h>
#include <geode.h>
#include <driver.h>
#include <file.h>
#include <timer.h>
#include <geosdriver.h>
#include "mailboxInt.h"

static Boolean TransStrategy(word function, DriverRegs *r);

/* the library's: the data is the optr of the string on Port32 */
extern void MailboxReportProgress(word type, unsigned long long data,
				  word action);

struct {
    DriverInfoStruct	info;
    dword		token;
    word		attrs;
    word		maxAddressSize;
} DriverTable = {
    { DRIVER_STRATEGY(TransStrategy), 0, DRIVER_TYPE_MAILBOX_TRANSPORT },
    0x00040006, MBTC_REPORTS_PROGRESS | MBTC_MESSAGE_RETRIEVE, 0
};

static int FileThere(const char *name)
{
    FileHandle fh;

    FileSetStandardPath(SP_PRIVATE_DATA);
    fh = FileOpen(name, FILE_ACCESS_R | FILE_DENY_NONE);
    if (!fh)
	return 0;
    FileClose(fh, FALSE);
    return 1;
}

static char ModeChar(void)
{
    FileHandle fh;
    char c = 'o';

    FileSetStandardPath(SP_PRIVATE_DATA);
    fh = FileOpen("dmprog.mode", FILE_ACCESS_R | FILE_DENY_NONE);
    if (!fh)
	return c;
    if (FileRead(fh, &c, 1, TRUE) != 1)
	c = 'o';
    FileClose(fh, FALSE);
    return c;
}

static void Mark(const char *name)
{
    FileSetStandardPath(SP_PRIVATE_DATA);
    FileClose(FileCreate(name, FILE_CREATE_TRUNCATE | FCF_NATIVE |
			       FILE_ACCESS_RW | FILE_DENY_NONE, 0), FALSE);
}

static Boolean TransStrategy(word function, DriverRegs *r)
{
    int i;
    switch (function) {
    case DR_MBTD_CHOOSE_FORMAT:
	r->DR_ax = ((MailboxDataFormat *) r->DR_farPtr)[0].MDF_id == 2
		   ? 0 : (dword) -1;
	return FALSE;
    case DR_MBTD_GET_ADDRESS_MEDIUM: {
	MBTDMediumMapArgs *a = r->DR_farPtr;
	const byte *addr = a->MBTDMMA_transAddr;

	if (!a->MBTDMMA_transAddrLen)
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
    case DR_MBTD_PREPARE_FOR_TRANSPORT:
	if (FileThere("dmprog.unsend")) {
	    r->DR_ax = MBTDPE_UNSENDABLE;
	    return TRUE;
	}
	return FALSE;
    case DR_MBTD_CONNECT:
	r->DR_si = 77;
	return FALSE;
    case DR_MBTD_TRANSMIT_MESSAGE:
	Mark("dmprog.started");
	MailboxReportProgress(2 /* MPT_PERCENTAGE */, 30, 0);
	MailboxReportProgress(4 /* MPT_PAGES */, (3ULL << 16) | 1, 0);
	/* (waits for the test, a tenth of a second at a time, 30 s at most) */
	for (i = 0; i < 300 && !FileThere("dmprog.go"); i++)
	    TimerSleep(6);
	MailboxReportProgress(2, 100, 0);
	MailboxReportProgress(8 /* MPT_BYTES */, 512, 0);
	if (ModeChar() == 'l') {
	    r->DR_ax = ME_LOST_CONNECTION;
	    r->DR_farPtr = (void *) "line dropped";
	    return TRUE;
	}
	return FALSE;
    case DR_MBTD_GET_TRANSPORT_OPTIONS_INFO:
	r->DR_cx = 1;
	return FALSE;
    case DR_MBTD_CHECK_MEDIUM:
	return (word) r->DR_cx == 4 && (word) r->DR_dx == 7;
    case DR_MBTD_GET_MEDIUM_PARAMS: {
	MBTDGetMediumParamsArgs *p = r->DR_farPtr;

	p->MBTDGMPA_verb = "Progress";
	p->MBTDGMPA_moniker = "Progress (send)";
	p->MBTDGMPA_abbrev = "P";
	p->MBTDGMPA_significantAddrBytes = MBTD_ALL_BYTES_SIGNIFICANT;
	return FALSE;
    }
    case DR_MBTD_RETRIEVE_MESSAGES:
	Mark("dmprog.retrieved");
	return FALSE;
    case DR_MBTD_DELETE:
	Mark("dmprog.deleted");
	return FALSE;
    }
    return FALSE;
}
