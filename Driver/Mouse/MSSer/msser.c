/*
 * msser.c -- the device part of the Microsoft serial mouse driver
 * (msser.asm), with Driver/Mouse/mouseCommon.c and mouseSerCommon.c:
 * the mouse on a serial port, read through the serial driver, so on
 * every host that has the port.
 *
 * 1200 baud, 7 data bits; a packet is three bytes:
 *   byte  b6 b5 b4 b3 b2 b1 b0
 *   0      1  L  R Y7 Y6 X7 X6
 *   1      0 X5 X4 X3 X2 X1 X0
 *   2      0 Y5 Y4 Y3 Y2 Y1 Y0
 * read byte by byte by the state machine of MouseDevHandler (the data
 * routine of the stream); an error drops the packet.  After
 * ERRORS_BEFORE_CHANGE framing or parity errors the next of
 * otherFormats is tried.
 *
 * No test for the mouse (MOUSE_CANT_TEST_DEVICE: DP_CANT_TELL);
 * CHECK_FOR_MOUSE (the 'M' of the mouse when DTR comes up) was not on
 * in the asm either.  The device table (MouseExtendedInfoSeg) is not
 * there yet (no C driver has one).
 */
#include "../mouseSerCommon.h"

#include <string.h>

MOUSE_DRIVER_TABLE(2, 0);		/* MOUSE_NUM_BUTTONS */

/* the device names of the asm's MouseExtendedInfoSeg (not PZ_PCGEOS), all
 * serial; the kernel makes the resource of them (CInclude/geosdriver.h) */
static const char *const mouseNames[] = {
    "Microsoft Serial",
    "Kraft Serial Mouse (Microsoft Mode)",
    "Genius Serial (Microsoft Mode)",
    "Acer Serial",
    "Tandy Serial",
    "Dexxa Serial",
    "Microsoft-compatible Serial",
    "Other 2-button Serial",
    "Logitech 2-button Serial",
    "Mouse Systems 2-button Serial",
    "Mouse Systems Serial Trackball",
    "Kensington Serial Trackball",
    "Laser 3-button (Microsoft Mode)",
    "Artec AM-21 Plus (Microsoft Mode)",
    "CH Products RollerMouse",
    "Commax Witty Mouse (Microsoft Mode)",
    "Commax Fancy Mouse (Microsoft Mode)",
    "Commax Witty Ball (Microsoft Mode)",
    "Dell Serial Mouse",
    "DMS-200 Mouse (Microsoft Mode)",
    "DMS-200H Mouse (Microsoft Mode)",
    "Focus FT-100 Tracker (Microsoft Mode)",
    "Fulcrum Trackball Plus (Microsoft Mode)",
    "IMCS The MousePen (Serial)",
    "IMSI Mechanical Mouse (Microsoft Mode)",
    "ITAC Mouse-trak Serial (Microsoft Mode)",
    "Marconi Marcus RB2-305",
    "Marconi Marcus RB2-306",
    "MicroSpeed PC-Trac Serial (Microsoft Mode)",
    "MicroSpeed FastTRAP Serial (Microsoft Mode)",
    "Mouse Systems OmniMouse II Serial",
    "The White Mouse Serial (Microsoft Mode)",
    "Mouse Systems PC Trackball Serial",
    "Logitech MouseMan (Serial)",
    "Logitech TrackMan Portable (Serial)",
    "Logitech First Mouse (Serial)",
    "Philips Serial"
};
#define NUM_NAMES	(sizeof(mouseNames) / sizeof(mouseNames[0]))
static const word mouseInfo[NUM_NAMES] = {
    [0 ... NUM_NAMES - 1] = MEI_SERIAL
};
const DriverDeviceTable DriverDevices = {
    NUM_NAMES, mouseNames, mouseInfo, 0
};

#define DEF_PORT	SERIAL_COM1
#define DEF_FORMAT	SERIAL_FORMAT(SERIAL_PARITY_NONE, 0, SL_7BITS)
#define MOUSE_INBUF_SIZE	16
#define MOUSE_OUTBUF_SIZE	16
#define ERRORS_BEFORE_CHANGE	15

/* the formats tried after framing or parity errors */
static const byte otherFormats[] = {
    SERIAL_FORMAT(SERIAL_PARITY_NONE, 0, SL_8BITS),
    SERIAL_FORMAT(SERIAL_PARITY_ODD, 0, SL_7BITS),
    SERIAL_FORMAT(SERIAL_PARITY_EVEN, 0, SL_7BITS),
    SERIAL_FORMAT(SERIAL_PARITY_NONE, 1, SL_7BITS),
    SERIAL_FORMAT(SERIAL_PARITY_NONE, 1, SL_8BITS),
    SERIAL_FORMAT(SERIAL_PARITY_ODD, 1, SL_7BITS),
    SERIAL_FORMAT(SERIAL_PARITY_EVEN, 1, SL_7BITS)
};
static word nextFormat;
static byte errCount = ERRORS_BEFORE_CHANGE;
static word mouseErrors;

/* InStates */
#define IS_START	1
#define IS_X		2
#define IS_Y		4
#define IS_ERR		8
static byte inState = IS_START;
static byte inputBuf[2];

static void SetFormat(byte format)
{
    DriverRegs r;

    memset(&r, 0, sizeof(r));
    r.DR_ax = (word) ((SM_RAW << 8) | format);
    r.DR_cx = SB_1200;
    (void) CallSer(DR_SERIAL_SET_FORMAT, &r);
}

/* MouseDevHandler: a byte of a packet; consumed */
static word _pascal MouseDevHandler(word data, word c, word side)
{
    byte al = (byte) c, b0, bh;
    sbyte dx, dy;

    (void) data;
    (void) side;
    if (inState & IS_START) {
	if (al & 0x40) {
	    inputBuf[0] = al;
	    inState = IS_X;
	}
	return TRUE;
    }
    if (al & 0x40) {			/* a first byte: out of step */
	inState = IS_START;
	return TRUE;
    }
    if (inState & IS_X) {
	inputBuf[1] = al;
	inState = IS_Y;
	return TRUE;
    }
    if (inState & IS_Y) {
	b0 = inputBuf[0];
	/* L to MOUSE_B0, R to MOUSE_B2, 1 = up; the middle one up */
	bh = (byte) (((b0 & 0x20) ? 0 : MOUSE_B0) |
		     ((b0 & 0x10) ? 0 : MOUSE_B2));
	bh |= (byte) ~(MOUSE_B0 | MOUSE_B2);
	dx = (sbyte) (((b0 & 0x03) << 6) | (inputBuf[1] & 0x3f));
	dy = (sbyte) (((b0 & 0x0c) << 4) | (al & 0x3f));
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
	SetFormat(otherFormats[nextFormat++]);
    errCount = ERRORS_BEFORE_CHANGE;
}

/* MouseDevInit of the asm: the port at 1200 baud, raw, the routines */
static Boolean MouseDevOpen(void)
{
    DriverRegs r;

    if (MouseOpenPort(DEF_PORT, MOUSE_INBUF_SIZE, MOUSE_OUTBUF_SIZE))
	return TRUE;
    SetFormat(DEF_FORMAT);
    /* (the asm had the interrupts off meanwhile; the serial driver's
     * functions may block here) */
    memset(&r, 0, sizeof(r));
    r.DR_ax = (word) STREAM_READ;
    (void) CallSer(DR_STREAM_FLUSH, &r);
    inState = IS_START;
    MouseSetNotify(SNE_DATA, (void *) MouseDevHandler);
    MouseSetNotify(SNE_ERROR, (void *) MouseDevError);
    return FALSE;
}

/* DR_INIT: the port is opened by DRE_SET_DEVICE */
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

word MouseTestDevice(DriverRegs *r)
{
    (void) r;
    return DP_CANT_TELL;		/* MOUSE_CANT_TEST_DEVICE */
}
