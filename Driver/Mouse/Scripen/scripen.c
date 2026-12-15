/*
 * scripen.c -- the device part of the Scriptel pen digitizer driver
 * (scripen.asm), with Driver/Mouse/mouseCommon.c and mouseSerCommon.c:
 * the digitizer on a serial port, read through the serial driver.
 *
 * ASCII packets (the binary ones were too jittery): LF, five digits of
 * X, a comma, five digits of Y, a comma, the pen button (0 or 1) --
 * "LF xxxxx , yyyyy , b".  Y is scaled by PAD_Y_SCALE_FACTOR (0.616) to
 * the display.  The pen is B0; a pen-up packet is only sent when the pen
 * was down.  The digitizer is set up at DRE_SET_DEVICE with the commands
 * of initBlock and the rate with "R1=<n>" CR LF.
 *
 * As the asm: MouseTestDevice only opens the port at 9600 baud
 * (DP_PRESENT); framing and parity errors change the format.
 */
#include "../mouseSerCommon.h"

#include <string.h>

MOUSE_DRIVER_TABLE(1, 0);		/* MOUSE_NUM_BUTTONS */

static const char *const mouseNames[] = { "Scriptel Pen (Serial)" };
static const word mouseInfo[] = { MEI_SERIAL };
const DriverDeviceTable DriverDevices = { 1, mouseNames, mouseInfo, 0 };

const byte mouseRates[] = { 1, 5, 10, 20, 40, 75, 100, 200 };
const word mouseNumRates = sizeof(mouseRates);

#define DEF_PORT	SERIAL_COM1
#define DEF_FORMAT	SERIAL_FORMAT(SERIAL_PARITY_NONE, 1, SL_8BITS)
#define MOUSE_INBUF_SIZE	16
#define MOUSE_OUTBUF_SIZE	16
#define PAD_Y_SCALE_FACTOR	40375	/* 16.16 */
#define ERRORS_BEFORE_CHANGE	5

#define CR	"\r"
#define LF	"\n"
static const char initBlock[] =
    "R2=0" CR LF "R0=4" CR LF "R1=2" CR LF "R3=0" CR LF "R4=1" CR LF
    "RA=0" CR LF "RB=94" CR LF "RC=1" CR LF;

static const byte otherFormats[] = {
    SERIAL_FORMAT(SERIAL_PARITY_ODD, 1, SL_8BITS),
    SERIAL_FORMAT(SERIAL_PARITY_EVEN, 1, SL_8BITS),
    SERIAL_FORMAT(SERIAL_PARITY_NONE, 1, SL_8BITS),
    SERIAL_FORMAT(SERIAL_PARITY_ODD, 0, SL_8BITS),
    SERIAL_FORMAT(SERIAL_PARITY_EVEN, 0, SL_8BITS),
    SERIAL_FORMAT(SERIAL_PARITY_NONE, 0, SL_8BITS)
};
static word nextFormat;
static byte errCount = ERRORS_BEFORE_CHANGE;
static word mouseErrors;
static word mouseBaud = SB_9600;

/* the position of the state machine: 0 waiting for the LF, 1-5 the digits
 * of X, 6 the comma, 7-11 the digits of Y, 12 the comma, 13 the button */
#define POS_X1		1
#define POS_COMMA1	6
#define POS_Y1		7
#define POS_COMMA2	12
#define POS_BUTTON	13
static byte pos;
static word coordX, coordY;
static byte buttons;			/* MouseButtonBits of the last packet */

static void SetFormat(byte format, word baud)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = (word) ((SM_RAW << 8) | format);
    r.DR_cx = baud;
    (void) CallSer(DR_SERIAL_SET_FORMAT, &r);
}

static void WriteBlock(const void *buf, word size)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = STREAM_BLOCK;
    r.DR_cx = size;
    r.DR_dsSi = (void *) buf;
    (void) CallSer(DR_STREAM_WRITE, &r);
}

/* MouseDevHandler: a byte of a packet; consumed */
static word _pascal MouseDevHandler(word data, word c, word side)
{
    byte al = (byte) c, d;
    static const word weight[5] = { 10000, 1000, 100, 10, 1 };

    (void) data;
    (void) side;
    if (pos == 0) {
	if (al == '\n') {
	    pos = POS_X1;
	    coordX = coordY = 0;
	}
	return TRUE;
    }
    if (pos < POS_COMMA1 || (pos >= POS_Y1 && pos < POS_COMMA2)) {
	d = (byte) (al - '0');
	if (d >= 10)
	    goto error;
	if (pos < POS_COMMA1)
	    coordX = (word) (coordX + d * weight[pos - POS_X1]);
	else
	    coordY = (word) (coordY + d * weight[pos - POS_Y1]);
	pos++;
	return TRUE;
    }
    if (pos == POS_COMMA1 || pos == POS_COMMA2) {
	if (al != ',')
	    goto error;
	pos++;
	return TRUE;
    }
    if (pos == POS_BUTTON) {
	byte bh = (byte) ~MOUSE_B0;	/* pen down: B0 down */

	d = (byte) (al - '0');
	if (d >= 2)
	    goto error;
	if (!(d & 1)) {
	    if (buttons & MOUSE_B0)
		goto error;		/* up again: nothing to tell */
	    bh |= MOUSE_B0;
	}
	buttons = bh;
	MouseSendEvents(bh, (sword) coordX,
			(sword) (((dword) coordY * PAD_Y_SCALE_FACTOR) >> 16),
			TRUE);
    }
error:
    pos = 0;
    return TRUE;
}

/* MouseDevError: the packet lost; framing or parity errors: the next
 * format, round and round */
static void _pascal MouseDevError(word data, word error, word bp)
{
    (void) data;
    (void) bp;
    pos = 0;
    mouseErrors++;
    if (!(error & (SERIAL_ERROR_FRAME | SERIAL_ERROR_PARITY)))
	return;
    if (--errCount)
	return;
    if (nextFormat == sizeof(otherFormats))
	nextFormat = 0;
    else
	SetFormat(otherFormats[nextFormat++], mouseBaud);
    errCount = ERRORS_BEFORE_CHANGE;
}

/* MouseDevInit of the asm: the format, the digitizer's setup, the routines */
static Boolean MouseDevOpen(void)
{
    if (mouseUnit == 0xffff)
	return TRUE;			/* MOUSE_TEST_DEVICE_NOT_CALLED */
    SetFormat(DEF_FORMAT, mouseBaud);
    WriteBlock(initBlock, sizeof(initBlock) - 1);
    pos = 0;
    MouseSetNotify(SNE_DATA, (void *) MouseDevHandler);
    MouseSetNotify(SNE_ERROR, (void *) MouseDevError);
    return FALSE;
}

/* DR_INIT: the port is opened by DRE_TEST_DEVICE */
Boolean MouseDevInit(void)
{
    return FALSE;
}

Boolean MouseDevExit(void)
{
    MouseClosePort();
    return FALSE;
}

Boolean MouseSetDevice(DriverRegs *r)
{
    (void) r;
    return MouseDevOpen();
}

/* MouseRealTestDevice: the port opens at 9600; the device is taken to be
 * there */
word MouseTestDevice(DriverRegs *r)
{
    (void) r;
    if (mouseUnit == 0xffff &&
	MouseOpenPort(DEF_PORT, MOUSE_INBUF_SIZE, MOUSE_OUTBUF_SIZE))
	return DP_NOT_PRESENT;
    mouseBaud = SB_9600;
    return DP_PRESENT;
}

/* "R1=" the rate's digit CR LF */
void MouseDevSetRate(word index)
{
    char cmd[6] = { 'R', '1', '=', (char) ('0' + index), '\r', '\n' };

    WriteBlock(cmd, sizeof(cmd));
}
