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

/*
 * The transmit side: every call is a line in PRIVDATA/dmtrans.log (P<addr>
 * prepare, C connect, T<addr> transmit, E end connect, D done with
 * transport); PRIVDATA/dmtrans.mode says what goes wrong: three lines (prepare,
 * connect, transmit), one character for each call of that kind so far: o ok;
 * prepare: u unsendable, c canceled, d no room; connect: f fails; transmit:
 * x canceled, l lost connection, f fails.  The mode of a call beyond its
 * line is o.
 */
/* a line of the log: the kind and a digit */
static void Log(const char *line);
static void LogNum(char kind, int n)
{
    char line[4];

    line[0] = kind;
    line[1] = (char) ('0' + n % 10);
    line[2] = '\n';
    line[3] = 0;
    Log(line);
}

static void Log(const char *line)
{
    FileHandle fh;

    FileSetStandardPath(SP_PRIVATE_DATA);
    fh = FileOpen("dmtrans.log", FILE_ACCESS_RW | FILE_DENY_NONE);
    if (!fh)
	fh = FileCreate("dmtrans.log", FILE_CREATE_TRUNCATE | FCF_NATIVE |
				       FILE_ACCESS_RW | FILE_DENY_NONE, 0);
    FilePos(fh, 0, FILE_POS_END);
    {
	word n = 0;

	while (line[n])
	    n++;
	FileWrite(fh, line, n, FALSE);
    }
    FileClose(fh, FALSE);
}

/* the number of lines of the log that start with `kind' */
static int LogCount(char kind)
{
    FileHandle fh;
    char buf[512];
    int n = 0, got, i, start = 1;

    FileSetStandardPath(SP_PRIVATE_DATA);
    fh = FileOpen("dmtrans.log", FILE_ACCESS_R | FILE_DENY_NONE);
    if (!fh)
	return 0;
    got = FileRead(fh, buf, sizeof(buf), TRUE);
    FileClose(fh, FALSE);
    for (i = 0; i < got; i++) {
	if (start && buf[i] == kind)
	    n++;
	start = buf[i] == '\n';
    }
    return n;
}

/* the mode character for the nth call of the line's kind */
static char Mode(int line, int nth)
{
    FileHandle fh;
    char buf[256];
    int got, i, l = 0, col = 0;

    FileSetStandardPath(SP_PRIVATE_DATA);
    fh = FileOpen("dmtrans.mode", FILE_ACCESS_R | FILE_DENY_NONE);
    if (!fh)
	return 'o';
    got = FileRead(fh, buf, sizeof(buf), TRUE);
    FileClose(fh, FALSE);
    for (i = 0; i < got; i++) {
	if (buf[i] == '\n') {
	    l++;
	    col = 0;
	    continue;
	}
	if (l == line && col++ == nth)
	    return buf[i];
    }
    return 'o';
}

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
    case DR_MBTD_PREPARE_FOR_TRANSPORT: {
	char m = Mode(0, LogCount('P'));

	LogNum('P', (int) r->DR_ax);
	if (m == 'u') { r->DR_ax = MBTDPE_UNSENDABLE; return TRUE; }
	if (m == 'c') { r->DR_ax = MBTDPE_USER_CANCELED; return TRUE; }
	if (m == 'd') { r->DR_ax = MBTDPE_TRY_LATER; return TRUE; }
	return FALSE;
    }
    case DR_MBTD_CONNECT: {
	char m = Mode(1, LogCount('C'));

	Log("C\n");
	if (m == 'f') {
	    r->DR_ax = 0x30;
	    r->DR_farPtr = (void *) "no connection";
	    return TRUE;
	}
	r->DR_si = 77;
	return FALSE;
    }
    case DR_MBTD_TRANSMIT_MESSAGE: {
	char m = Mode(2, LogCount('T'));

	LogNum('T', (int) r->DR_ax);
	if (m == 'x') {
	    r->DR_ax = ME_USER_CANCELED;
	    r->DR_farPtr = (void *) "stopped";
	    return TRUE;
	}
	if (m == 'l') {
	    r->DR_ax = ME_LOST_CONNECTION;
	    r->DR_farPtr = (void *) "line dropped";
	    return TRUE;
	}
	if (m == 'f') {
	    r->DR_ax = 0x31;
	    r->DR_farPtr = (void *) "rejected";
	    return TRUE;
	}
	return FALSE;
    }
    case DR_MBTD_END_CONNECT:
	Log("E\n");
	return FALSE;
    case DR_MBTD_DONE_WITH_TRANSPORT:
	Log("D\n");
	return FALSE;
    case DR_MBTD_GET_TRANSPORT_OPTIONS_INFO:
	r->DR_cx = 2;
	return FALSE;
    case DR_MBTD_CHECK_MEDIUM:
	/* the carry set: the option uses the medium; option 0 the medium 7,
	 * option 1 the medium 8 (manufacturer 4) */
	return (word) r->DR_cx == 4 &&
	       (word) r->DR_dx == (r->DR_ax ? 8 : 7);
    case DR_MBTD_GET_MEDIUM_PARAMS: {
	MBTDGetMediumParamsArgs *p = r->DR_farPtr;

	if (r->DR_ax) {
	    p->MBTDGMPA_verb = "Beep";
	    p->MBTDGMPA_moniker = "Beep (send)";
	    p->MBTDGMPA_abbrev = "B";
	    p->MBTDGMPA_significantAddrBytes = 1;
	} else {
	    p->MBTDGMPA_verb = "Test";
	    p->MBTDGMPA_abbrev = "T";
	    p->MBTDGMPA_significantAddrBytes = MBTD_ALL_BYTES_SIGNIFICANT;
	}
	return FALSE;
    }
    case DR_MBTD_DELETE:
	FileSetStandardPath(SP_PRIVATE_DATA);
	FileClose(FileCreate("dmtrans.deleted",
			     FILE_CREATE_TRUNCATE | FCF_NATIVE |
			     FILE_ACCESS_RW | FILE_DENY_NONE, 0), FALSE);
	return FALSE;
    }
    return FALSE;
}
