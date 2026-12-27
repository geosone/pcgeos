/*
 * spooltdInt.h -- the Print Spool Transport Driver in C (after
 * spooltdConstant.def and spooltdVariable.def; Port32/ABI.md 13he): the
 * transport that sends a message to a printer.  The body of the message is
 * a spool file (the file data driver, format GMDFID_STREAM_GSTRING), the
 * address is [printer name padded to MAXIMUM_PRINTER_NAME_LENGTH][the job
 * parameters] (MailboxSpoolAddressControl made it), the medium is the
 * printer (GMID_PRINTER, the unit a block with the printer name).
 * The functions get the registers of Library/Mailbox/mailboxInt.h in
 * DriverRegs (a pointer is DR_farPtr, the message DR_cx ...); TRUE (the
 * carry) is an error, with the MailboxError in DR_ax and a text in
 * DR_farPtr.
 */
#ifndef _SPOOLTDINT_H_
#define _SPOOLTDINT_H_

#include <geos.h>
#include <geode.h>
#include <driver.h>
#include <file.h>
#include <heap.h>
#include <string.h>
#include <geosdriver.h>
#include <medium.h>
#include "mailboxInt.h"
#ifndef SPOOLTD_GOC
#include <spoolC.h>
#endif

#ifndef MBTC_REQUIRES_TRANSPORT_HINT
#define MBTC_REQUIRES_TRANSPORT_HINT	0x0200
#endif

/* the strings of the driver (spooltdStrings.goc), localized */
typedef enum {
    STS_VERB,
    STS_ABBREV,
    STS_MONIKER,
    STS_UNSUPPORTED_FORMAT,
    STS_CANCELED,
    STS_INSUFFICIENT_MEMORY,
    STS_CANNOT_OPEN,
    STS_BAD_BODY,
    STS_CANNOT_COPY,
    STS_PRINTER_ERROR
} SpoolTDString;
extern const char *SpoolTDLocalString(SpoolTDString id);
extern Message SpoolTDStatusChangeMessage(void);
extern Message SpoolTDCancelMessage(void);
extern void SpoolTDListen(QueueHandle q, Boolean on);

/* PrintStatusChangeType (gcnlist.goh: the goc side) */
#define PSCT_NEW_PAGE	0
#define PSCT_COMPLETE	1
#define PSCT_CANCELED	2
#define PSCT_ERROR	3

/* the parameters of MSG_PRINT_STATUS_CHANGE (gcnlist.goh: the type, the job, the page) */
typedef struct {
    int		type;
    word	jobID;
    word	data;
} StatusChangeParams;

/* the library's: the data is the optr of the string on Port32 */
extern void MailboxReportProgress(word type, unsigned long long data,
				  word action);

/* spooltdMedium.c */
extern Boolean SpoolTDCheckMedium(DriverRegs *r);
extern Boolean SpoolTDGetMaxAddressSize(DriverRegs *r);
extern Boolean SpoolTDGetAddressMedium(DriverRegs *r);
extern Boolean SpoolTDGetMediumParams(DriverRegs *r);
/* spooltdMisc.c */
extern Boolean SpoolTDChooseFormat(DriverRegs *r);
extern Boolean SpoolTDGetFormats(DriverRegs *r);
/* spooltdAddress.c */
extern Boolean SpoolTDGetAddressController(DriverRegs *r);
/* spooltdTransmit.goc */
extern Boolean SpoolTDPrepareForTransport(DriverRegs *r);
extern Boolean SpoolTDConnect(DriverRegs *r);
extern Boolean SpoolTDTransmitMessage(DriverRegs *r);
extern Boolean SpoolTDEndConnect(DriverRegs *r);

#endif
