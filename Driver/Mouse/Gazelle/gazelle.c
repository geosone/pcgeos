/*
 * gazelle.c -- the device part of the Gazelle pen digitizer driver
 * (gazelle.asm), with Driver/Mouse/mouseCommon.c and mouseSerCommon.c:
 * the digitizer on a serial port, read through the serial driver.
 *
 * 9600 baud, 8 data bits, odd parity; a packet is five bytes:
 *   0   sync (bit 7), near (bit 6), tip (bit 0), barrel switch (bit 1)
 *   1   X low 7 bits       2  X high       3  Y low 7 bits   4  Y high
 * (the bytes after the first have bit 7 clear).  The pad is rotated, so
 * the digitizer's Y is the screen's X.  Positions are corrected by the
 * scale factors and offsets of [mouse] in geos.ini (as candtpen.c) to
 * the 256 x 320 screen.  Pen down is B0, the barrel switch B2.
 *
 * As the asm no test of the device beyond opening the port (DP_PRESENT);
 * the rate cannot be set (one rate, 0).
 */
#include "../mouseSerCommon.h"

#include <initfile.h>
#include <string.h>

MOUSE_DRIVER_TABLE(2, 0);		/* MOUSE_NUM_BUTTONS */

static const char *const mouseNames[] = { "Gazelle Pen (Serial)" };
static const word mouseInfo[] = { MEI_SERIAL };
const DriverDeviceTable DriverDevices = { 1, mouseNames, mouseInfo, 0 };

const byte mouseRates[] = { 0 };
const word mouseNumRates = 1;

#define DEF_PORT	SERIAL_COM1
#define DEF_BAUDRATE	SB_9600
#define DEF_FORMAT	SERIAL_FORMAT(SERIAL_PARITY_ODD, 0, SL_8BITS)
#define MOUSE_INBUF_SIZE	16
#define MOUSE_OUTBUF_SIZE	16

#define SCREEN_MAX_X	255
#define SCREEN_MAX_Y	319

#define GB_SYNC		0x80
#define GB_NEAR		0x40
#define GB_BARREL	0x02
#define GB_TIP		0x01

/* InStates */
#define IS_START	1
#define IS_X_LO		2
#define IS_X_HI		4
#define IS_Y_LO		8
#define IS_Y_HI		0x10
#define IS_ERR		0x80
static byte inState = IS_START;

static word coordX, coordY, offsetX, offsetY;
static dword scaleX, scaleY;		/* WWFixed as 16.16 */
static byte buttons;

static word FetchIniData(const char *key, word def)
{
    word v = def;

    (void) InitFileReadInteger("mouse", key, &v);
    return v;
}

/* GazelleCalibrate: the scale factors and offsets of geos.ini */
static void Calibrate(void)
{
    scaleX = ((dword) FetchIniData("scaleX", 7) << 16) |
	FetchIniData("scaleXfrac", 8192);
    scaleY = ((dword) FetchIniData("scaleY", 7) << 16) |
	FetchIniData("scaleYfrac", 26214);
    offsetX = FetchIniData("offsetX", 0x2a0);
    offsetY = FetchIniData("offsetY", 0x2f0);
}

/* one axis: translate, scale down (GrUDivWWFixed), turn around */
static word Correct(word raw, word offset, dword scale, word max)
{
    sword d = (sword) (raw - offset);
    dword q;

    if (d < 0)
	d = 0;
    q = ((dword) (word) d << 16) / scale;
    return q > max ? 0 : (word) (max - q);
}

/* MouseDevHandler: a byte of a packet; consumed */
static word _pascal MouseDevHandler(word data, word c, word side)
{
    byte al = (byte) c;

    (void) data;
    (void) side;
    if (inState == IS_START) {
	if (!(al & GB_SYNC) || !(al & GB_NEAR))
	    return TRUE;
	inState = IS_X_LO;
	buttons = MOUSE_BUTTONS_UP;
	if (al & GB_TIP)
	    buttons &= (byte) ~MOUSE_B0;
	if (al & GB_BARREL)
	    buttons &= (byte) ~MOUSE_B2;
	return TRUE;
    }
    if (al & GB_SYNC) {			/* a first byte: out of step */
	inState = IS_START;
	return TRUE;
    }
    switch (inState) {
    case IS_X_LO:
	inState = IS_X_HI;
	coordX = al;
	return TRUE;
    case IS_X_HI:
	inState = IS_Y_LO;
	coordX |= (word) (al << 7);
	return TRUE;
    case IS_Y_LO:
	inState = IS_Y_HI;
	coordY = al;
	return TRUE;
    case IS_Y_HI: {
	word cx, dx;

	coordY |= (word) (al << 7);
	/* the pad is rotated: x and y are switched */
	cx = Correct(coordY, offsetX, scaleX, SCREEN_MAX_X);
	dx = Correct(coordX, offsetY, scaleY, SCREEN_MAX_Y);
	MouseSendEvents(buttons, (sword) cx, (sword) dx, TRUE);
	break;
    }
    }
    inState = IS_START;			/* done, or IS_ERR */
    return TRUE;
}

static void _pascal MouseDevError(word data, word error, word bp)
{
    (void) data;
    (void) error;
    (void) bp;
    inState = IS_ERR;
}

/* MouseDevInit of the asm: the format, the routines, the calibration */
static Boolean MouseDevOpen(void)
{
    DriverRegs r;

    if (mouseUnit == 0xffff)
	return TRUE;			/* MOUSE_TEST_DEVICE_NOT_CALLED */
    memset(&r, 0, sizeof(r));
    r.DR_ax = (word) ((SM_RAW << 8) | DEF_FORMAT);
    r.DR_cx = DEF_BAUDRATE;
    (void) CallSer(DR_SERIAL_SET_FORMAT, &r);
    inState = IS_START;
    MouseSetNotify(SNE_DATA, (void *) MouseDevHandler);
    MouseSetNotify(SNE_ERROR, (void *) MouseDevError);
    Calibrate();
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

/* the port opens: the device is taken to be there */
word MouseTestDevice(DriverRegs *r)
{
    (void) r;
    if (mouseUnit == 0xffff &&
	MouseOpenPort(DEF_PORT, MOUSE_INBUF_SIZE, MOUSE_OUTBUF_SIZE))
	return DP_NOT_PRESENT;
    return DP_PRESENT;
}

void MouseDevSetRate(word index)
{
    (void) index;			/* the rate cannot be set */
}
