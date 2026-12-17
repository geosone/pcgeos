/*
 * modemDr.h -- the interface of the modem driver (Driver/Modem; the C
 * form of Include/Internal/modemDr.def), for its clients (the PPP driver)
 * and its own files.  Port32.
 *
 * A client is any geode that uses the modem driver; there is one at a
 * time.  DR_MODEM_OPEN opens the serial port (through the serial driver
 * the client loaded: DR_si) and gives the client the modem; the client
 * configures the port, reads and writes the data of a connection at the
 * serial driver directly.  The modem driver sees all serial data: in
 * command mode it parses the modem's responses, in data mode (after a
 * CONNECT, until DR_MODEM_HANGUP or DR_MODEM_RESET) it passes a data
 * notification on to the client's notifier, and flushes the input if
 * there is none.  A command returns when the modem has answered or the
 * response timed out (MRC_TIMEOUT).
 *
 * The result of each function is a ModemResultCode in DR_ax; TRUE (carry
 * set) is back when the command failed (DIAL and ANSWER_CALL: when there
 * is no connection).
 *
 * Registers (the asm's, a pointer is DR_farPtr instead of cx:dx):
 *   DR_MODEM_OPEN	ax StreamOpenFlags, bx port, cx input buffer size,
 *			dx output buffer size, bp timeout (SOF_TIMEOUT),
 *			si handle of the serial driver
 *   DR_MODEM_CLOSE	ax STREAM_LINGER or STREAM_DISCARD, bx port
 *   DR_MODEM_SET_NOTIFY ax StreamNotifyType (only the reader's, the event
 *			SNE_DATA, SNE_MODEM_RESPONSE or SNE_MODEM_SIGNAL),
 *			bx port, a routine: DR_farPtr, a message: cx handle and
 *			dx chunk of the destination; bp the data or message
 *   DR_MODEM_DIAL	bx port, DR_farPtr the dial string (no null), ax its
 *			size
 *   DR_MODEM_INIT_MODEM	the same with the initialization string ("AT" is
 *			put before it if it does not begin with an A)
 *   DR_MODEM_AUTO_ANSWER al the number of rings (0: no auto answer)
 *   DR_MODEM_CHECK_DIAL_TONE cx the timeout in ticks
 *   DR_MODEM_GET_BAUD_RATE ax the rate of the last CONNECT (0: none)
 *   DR_MODEM_GRAB_SERIAL_PORT bx port (the data notification of the port
 *			to the modem driver again, if another driver used it)
 *   DR_MODEM_ABORT_DIAL	none; TRUE if it is too late (connected)
 * The others take bx the port.
 *
 * The notifiers (called in the modem driver's thread):
 *   SNE_DATA (SNM_ROUTINE)	StreamGeneralNotifyRoutine of the serial
 *			driver's notification (SN_data, count, side); a message
 *			gets the StreamNotifyMessageParams of the serial driver
 *   SNE_MODEM_RESPONSE	a routine ModemResponseRoutine; a message gets
 *			ModemResponseParams (a block of the response,
 *			MemAlloc'd for the client, who frees it)
 *   SNE_MODEM_SIGNAL	a routine ModemSignalRoutine; a message gets one
 *			word, the ModemLineStatus
 */
#ifndef MODEMDR_H
#define MODEMDR_H

#include <geos.h>
#include <driver.h>

#define MODEM_PROTO_MAJOR	(DRIVER_EXT_PROTO_MAJOR + 1)
#define MODEM_PROTO_MINOR	(DRIVER_EXT_PROTO_MINOR + 3)

/* ModemResultCode (etype word, 1: 0 is "no result") */
#define MRC_NOT_SUPPORTED	1
#define MRC_DRIVER_IN_USE	2
#define MRC_TIMEOUT		3
#define MRC_UNKNOWN_RESPONSE	4
#define MRC_OK			5
#define MRC_ERROR		6
#define MRC_BUSY		7
#define MRC_NO_DIALTONE		8
#define MRC_NO_ANSWER		9
#define MRC_NO_CARRIER		10
#define MRC_CONNECT		11
#define MRC_CONNECT_1200	12
#define MRC_CONNECT_2400	13
#define MRC_CONNECT_4800	14
#define MRC_CONNECT_9600	15
#define MRC_BLACKLISTED		16	/* GSM */
#define MRC_DELAYED		17	/* GSM */
#define MRC_DIAL_ABORTED	18

/* ModemFunction (DriverExtendedFunction, 2: after DRE_SET_DEVICE) */
#define DR_MODEM_OPEN			12
#define DR_MODEM_CLOSE			14
#define DR_MODEM_SET_NOTIFY		16
#define DR_MODEM_DIAL			18
#define DR_MODEM_ANSWER_CALL		20
#define DR_MODEM_HANGUP			22
#define DR_MODEM_RESET			24
#define DR_MODEM_FACTORY_RESET		26
#define DR_MODEM_INIT_MODEM		28
#define DR_MODEM_AUTO_ANSWER		30
#define DR_MODEM_GRAB_SERIAL_PORT	32
#define DR_MODEM_GET_BAUD_RATE		34
#define DR_MODEM_CHECK_DIAL_TONE	36
#define DR_MODEM_ABORT_DIAL		38

/* StreamNotifyEvent: after the serial driver's (serialDr.def resets the
 * counter to SNE_MODEM) */
#define SNE_MODEM_RESPONSE	2
#define SNE_MODEM_SIGNAL	3

/* ModemLineStatus (the bits of SerialModemStatus) */
#define MLS_DCD			0x80
#define MLS_RING		0x40
#define MLS_DCD_CHANGED		0x08
#define MLS_RING_CHANGED	0x04

typedef void ModemResponseRoutine(word data, word size, const char *response);
typedef void ModemSignalRoutine(word data, word lineStatus);

typedef struct {
    word	MRP_size;
    MemHandle	MRP_block;
} ModemResponseParams;

#endif /* MODEMDR_H */
