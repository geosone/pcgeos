/*
 * irlapSerial.c -- the line of an IRLAP station on the serial driver (the
 * serial part of irlapUtil.asm / irlapInitExit.asm: open the port, set the
 * format, write, read, close), done as the PPP driver does it (Port32/ABI.md
 * 13dn): serial.geo is loaded by name, the port is opened for a driver, 8N1 at
 * the baud rate, the input is polled.
 */
#include <geos.h>
#include <stdlib.h>
#include <string.h>
#include <heap.h>
#include <sem.h>
#include <thread.h>
#include <sysstats.h>
#include <timer.h>
#include <geode.h>
#include <driver.h>
#include <geosdriver.h>
#include <file.h>
#include <streamC.h>
#include <serialDr.h>
#include <Internal/strDrInt.h>
#include <Internal/streamDr.h>
#include <Internal/serialDrFn.h>
#include "irlapInt.h"

#define SERIAL_PROTO_MAJOR	(DRIVER_PROTO_MAJOR + 2)
#define SERIAL_PROTO_MINOR	0
#define IRLAP_SERIAL_BUFFER_SIZE	2400

typedef struct {
    GeodeHandle	dr;
    word	port;
    Boolean	open;
} SerialLine;

static Boolean
Call(SerialLine *s, word function, DriverRegs *r)
{
    return DriverCall(GeodeInfoDriver(s->dr), function, r);
}

static word
Format(SerialLine *s, word baud)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = (SERIAL_PARITY_NONE << SERIAL_FORMAT_PARITY_OFFSET) |
	      (SERIAL_LENGTH_8 << SERIAL_FORMAT_LENGTH_OFFSET) |
	      ((word) SM_RAW << 8);
    r.DR_bx = s->port;
    r.DR_cx = baud;
    return (word) Call(s, DR_SERIAL_SET_FORMAT, &r);
}

static int
LineWrite(void *ctx, const byte *buf, word len)
{
    SerialLine *s = ctx;
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = STREAM_BLOCK;
    r.DR_bx = s->port;
    r.DR_cx = len;
    r.DR_dsSi = (void *) buf;
    return Call(s, DR_STREAM_WRITE, &r) ? -1 : 0;
}

static int
LineRead(void *ctx, byte *buf, word max)
{
    SerialLine *s = ctx;
    DriverRegs r;
    word n;

    memset(&r, 0, sizeof(r));
    r.DR_ax = STREAM_READ;
    r.DR_bx = s->port;
    if (Call(s, DR_STREAM_QUERY, &r) || !(n = (word) r.DR_ax)) {
	return 0;
    }
    if (n > max) {
	n = max;
    }
    memset(&r, 0, sizeof(r));
    r.DR_ax = STREAM_NO_BLOCK;
    r.DR_bx = s->port;
    r.DR_cx = n;
    r.DR_dsSi = buf;
    (void) Call(s, DR_STREAM_READ, &r);
    return (int) (word) r.DR_cx;
}

static void
LineSetBaud(void *ctx, word baud)
{
    (void) Format((SerialLine *) ctx, baud);
}

/* IrlapSerialOpen: the port (SerialPortNum, 0 = COM1) at the baud rate
 * (SerialBaud); fills the line; FALSE if there is no serial driver or the
 * port is taken */
Boolean
IrlapSerialOpen(IrlapLine *line, word port, word baud)
{
    GeodeLoadError err;
    SerialLine *s = calloc(1, sizeof(SerialLine));
    DriverRegs r;

    if (!s) {
	return FALSE;
    }
    FilePushDir();
    FileSetStandardPath(SP_SYSTEM);
    s->dr = GeodeUseDriver("serial.geo", SERIAL_PROTO_MAJOR,
			   SERIAL_PROTO_MINOR, &err);
    FilePopDir();
    if (!s->dr) {
	free(s);
	return FALSE;
    }
    s->port = port;
    memset(&r, 0, sizeof(r));
    r.DR_ax = STREAM_OPEN_NO_BLOCK;
    r.DR_bx = port;
    r.DR_cx = r.DR_dx = IRLAP_SERIAL_BUFFER_SIZE;
    r.DR_si = GeodeGetCodeProcessHandle();
    if (Call(s, DR_SERIAL_OPEN_FOR_DRIVER, &r)) {
	GeodeFreeDriver(s->dr);
	free(s);
	return FALSE;
    }
    s->open = TRUE;
    (void) Format(s, baud);
    line->ctx = s;
    line->write = LineWrite;
    line->read = LineRead;
    line->setBaud = LineSetBaud;
    return TRUE;
}

void
IrlapSerialClose(IrlapLine *line)
{
    SerialLine *s = line->ctx;
    DriverRegs r;

    if (!s) {
	return;
    }
    if (s->open) {
	memset(&r, 0, sizeof(r));
	r.DR_ax = STREAM_DISCARD;
	r.DR_bx = s->port;
	(void) Call(s, DR_STREAM_CLOSE, &r);
    }
    GeodeFreeDriver(s->dr);
    free(s);
    memset(line, 0, sizeof(*line));
}
