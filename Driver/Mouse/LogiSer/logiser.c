/*
 * logiser.c -- the device part of the Logitech serial mouse driver
 * (logiser.asm), with Driver/Mouse/mouseCommon.c and mouseSerCommon.c:
 * the mouse on a serial port, read through the serial driver, so on
 * every host that has the port.
 *
 * MouseTestDevice opens the port and looks for the mouse at 9600, 4800,
 * 2400 and 1200 baud: the status request 's' must get a status byte
 * (0fh, the mode bit aside) within ACK_DELAY ticks.  MouseSetDevice then
 * tells it the MM Series format ('S') and 70 reports a second ('M').  A
 * packet is three bytes:
 *   byte  b7 b6 b5 b4 b3 b2 b1 b0
 *   0      1  0  0 SX SY  L  M  R
 *   1      0 X6 X5 X4 X3 X2 X1 X0
 *   2      0 Y6 Y5 Y4 Y3 Y2 Y1 Y0
 * SX, SY: the delta is positive (y: north).  After ERRORS_BEFORE_CHANGE
 * framing or parity errors the next of otherFormats is tried.  The
 * report rate can be set (mouseRateCmds).
 *
 * The device table (MouseExtendedInfoSeg) is not there yet (no C driver
 * has one).
 */
#include "../mouseSerCommon.h"

#include <timer.h>
#include <string.h>

MOUSE_DRIVER_TABLE(3, 0);		/* MOUSE_NUM_BUTTONS */

/* the device names of the asm's MouseExtendedInfoSeg, all serial; the
 * kernel makes the resource of them (CInclude/geosdriver.h) */
static const char *const mouseNames[] = {
    "Logitech C-7, 3-button Serial",
    "Logitech Series 9, 3-button Serial",
    "Logitech Serial Trackball",
    "Logitech Hi-Rez Serial",
    "NewIdea Beetle Mouse (Serial)"
};
#define NUM_NAMES	(sizeof(mouseNames) / sizeof(mouseNames[0]))
static const word mouseInfo[NUM_NAMES] = {
    MEI_SERIAL, MEI_SERIAL, MEI_SERIAL, MEI_SERIAL, MEI_SERIAL
};
const DriverDeviceTable DriverDevices = {
    NUM_NAMES, mouseNames, mouseInfo, 0
};

#define DEF_PORT	SERIAL_COM1
#define DEF_FORMAT	SERIAL_FORMAT(SERIAL_PARITY_ODD, 1, SL_8BITS)
#define INIT_FORMAT	DEF_FORMAT
#define DEF_REPORT	'M'		/* 70 reports a second */
#define DEF_REPFORM	'S'		/* MM Series format */
#define HELLO		's'		/* asks for a status byte */
#define ACK_DELAY	10		/* ticks */
#define MOUSE_INBUF_SIZE	16
#define MOUSE_OUTBUF_SIZE	16
#define ERRORS_BEFORE_CHANGE	5

static const word mouseBauds[] = { SB_9600, SB_4800, SB_2400, SB_1200 };

const byte mouseRates[] = { 10, 20, 35, 50, 70, 100, 150, 255 };
const word mouseNumRates = sizeof(mouseRates);
static const byte mouseRateCmds[] = {
    'J', 'K', 'L', 'R', 'M', 'Q', 'N', 'O'
};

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
static word mouseBaud;			/* found by MouseTestDevice */
/* the status byte came (the asm: a timed semaphore, mouseAckSem; a flag
 * here, set in the interrupt and polled each tick) */
static volatile Boolean mouseAcked;

/* InStates */
#define IS_START	1
#define IS_X		2
#define IS_Y		4
#define IS_ERR		8
static byte inState = IS_START;

/* LTButtons */
#define XPOSITIVE	0x10
#define YPOSITIVE	0x08
static byte buttons, deltaX;

static void SetFormat(byte format, word baud)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = (word) ((SM_RAW << 8) | format);
    r.DR_cx = baud;
    (void) CallSer(DR_SERIAL_SET_FORMAT, &r);
}

static void WriteByte(byte b)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = STREAM_BLOCK;
    r.DR_cx = b;
    (void) CallSer(DR_STREAM_WRITE_BYTE, &r);
}

/* MouseDevAck: a byte while MouseTestDevice waits; a status byte wakes
 * it */
static word _pascal MouseDevAck(word data, word c, word side)
{
    (void) data;
    (void) side;
    if (((byte) c & 0xbf) == 0x0f)
	mouseAcked = TRUE;
    return TRUE;
}

/* MouseDevHandler: a byte of a packet; consumed */
static word _pascal MouseDevHandler(word data, word c, word side)
{
    byte al = (byte) c, bh;
    sbyte dx, dy;

    (void) data;
    (void) side;
    if (inState & IS_START) {
	if (al & 0x80) {
	    buttons = al;
	    inState = IS_X;
	}
	return TRUE;
    }
    if (inState & IS_X) {
	deltaX = al;
	inState = IS_Y;
	return TRUE;
    }
    if (inState & IS_Y) {
	dx = (sbyte) ((buttons & XPOSITIVE) ? deltaX : -deltaX);
	/* north is positive for the mouse, south for GEOS */
	dy = (sbyte) ((buttons & YPOSITIVE) ? -al : al);
	bh = (byte) ~(buttons & 0x07);	/* L M R, 1 = up */
	MouseSendEvents(bh, dx, dy, FALSE);
    }
    inState = IS_START;			/* IS_ERR: the byte dropped */
    return TRUE;
}

/* MouseDevError: the packet lost; framing or parity errors: the next
 * format, round and round */
static void _pascal MouseDevError(word data, word error, word bp)
{
    (void) data;
    (void) bp;
    inState = IS_ERR;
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

/* MouseRealTestDevice: the port opened, the mouse looked for at each
 * baud rate */
word MouseTestDevice(DriverRegs *r)
{
    DriverRegs s;
    word i, t;

    (void) r;
    if (mouseUnit == 0xffff &&
	MouseOpenPort(DEF_PORT, MOUSE_INBUF_SIZE, MOUSE_OUTBUF_SIZE))
	return DP_NOT_PRESENT;
    MouseSetNotify(SNE_DATA, (void *) MouseDevAck);
    memset(&s, 0, sizeof(s));
    s.DR_ax = (word) STREAM_READ;
    (void) CallSer(DR_STREAM_FLUSH, &s);
    for (i = 0; i < sizeof(mouseBauds) / sizeof(mouseBauds[0]); i++) {
	SetFormat(INIT_FORMAT, mouseBauds[i]);
	mouseAcked = FALSE;
	WriteByte(HELLO);
	for (t = 0; t < ACK_DELAY && !mouseAcked; t++)
	    TimerSleep(1);
	if (mouseAcked) {
	    mouseBaud = mouseBauds[i];
	    return DP_PRESENT;
	}
    }
    MouseClosePort();
    return DP_NOT_PRESENT;
}

/* MouseDevInit of the asm: the baud rate found, the format and the rate
 * told to the mouse, the routines */
Boolean MouseSetDevice(DriverRegs *r)
{
    (void) r;
    if (mouseUnit == 0xffff)
	return TRUE;			/* MOUSE_TEST_DEVICE_NOT_CALLED */
    SetFormat(DEF_FORMAT, mouseBaud);
    WriteByte(DEF_REPFORM);
    WriteByte(DEF_REPORT);
    inState = IS_START;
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

void MouseDevSetRate(word index)
{
    WriteByte(mouseRateCmds[index]);
}
