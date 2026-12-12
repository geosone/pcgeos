/*
 * msys.c -- the device part of the Mouse Systems serial mouse driver
 * (msys.asm), with Driver/Mouse/mouseCommon.c and mouseSerCommon.c: the
 * mouse on a serial port, read through the serial driver, so on every
 * host that has the port.
 *
 * 1200 baud, 8 data bits, OUT2 on.  A packet is five bytes: a sync byte
 * (80h-87h, its low three bits the buttons L M R, 0 = down), then delta
 * X and Y, then delta X and Y again (the motion since the first pair):
 * both pairs are added up; y is up.  An error drops the packet.
 *
 * Every device of the asm's table is a serial one (the bus versions were
 * commented out), so the bus path (MouseMapDevice, the [mouse] irq and
 * DR_SERIAL_DEFINE_PORT at 238h/338h) is not ported, and
 * MouseTestDevice says DP_CANT_TELL as the asm did for a serial device.
 * The device table (MouseExtendedInfoSeg) is not there yet (no C driver
 * has one).
 */
#include "../mouseSerCommon.h"

#include <string.h>

MOUSE_DRIVER_TABLE(3, 0);		/* MOUSE_NUM_BUTTONS */

/* the device names of the asm's MouseExtendedInfoSeg (the bus mice are
 * commented out there too), all serial; the kernel makes the resource of
 * them (CInclude/geosdriver.h) */
static const char *const mouseNames[] = {
    "Mouse Systems Serial",
    "PC-Mouse Serial",
    "Mouse Systems-compatible Serial",
    "Other 3-button Serial",
    "IMSI OptiMouse",
    "Artec AM-21 Plus (Mouse Systems Mode)",
    "CMS Mini Mouse Serial",
    "CMS Hi-res Mini Mouse Serial",
    "Commax Witty Mouse (Mouse Systems Mode)",
    "Commax Fancy Mouse (Mouse Systems Mode)",
    "Commax Witty Ball (Mouse Systems Mode)",
    "DFI DMS-200 Mouse (Mouse Systems Mode)",
    "DFI DMS-200H Mouse (Mouse Systems Mode)",
    "Focus FT-100 Tracker (Mouse Systems Mode)",
    "Fulcrum Trackball Plus (Mouse Systems Mode)",
    "ITAC Mouse-trak Serial (Mouse Systems Mode)",
    "Genius Serial (Mouse Systems Mode)",
    "MicroSpeed PC-Trac Serial (Mouse Systems Mode)",
    "MicroSpeed FastTRAP Serial (Mouse Systems Mode)",
    "The White Mouse Serial (Mouse Systems Mode)",
    "Laser 3-button Serial (Mouse Systems Mode)",
    "Qtronix Mighty Cat"
};
#define NUM_NAMES	(sizeof(mouseNames) / sizeof(mouseNames[0]))
static const word mouseInfo[NUM_NAMES] = {
    [0 ... NUM_NAMES - 1] = MEI_SERIAL
};
const DriverDeviceTable DriverDevices = {
    NUM_NAMES, mouseNames, mouseInfo, 0
};

#define DEF_PORT	SERIAL_COM1
#define DEF_FORMAT	SERIAL_FORMAT(SERIAL_PARITY_NONE, 0, SL_8BITS)
#define DEF_MODEM	SMC_OUT2
#define MOUSE_INBUF_SIZE	16
#define MOUSE_OUTBUF_SIZE	16
#define SYNC_MIN	0x80
#define SYNC_MAX	0x87

/* InStates */
#define IS_START	1
#define IS_X1		2
#define IS_Y1		4
#define IS_X2		8
#define IS_Y2		16
#define IS_ERR		128
static byte inState = IS_START;
static sword deltaX, deltaY;
static byte buttons;
static word mouseErrors;

/* MouseDevHandler: a byte of a packet; consumed */
static word _pascal MouseDevHandler(word data, word c, word side)
{
    byte al = (byte) c;

    (void) data;
    (void) side;
    if (inState & IS_START) {
	if (al >= SYNC_MIN && al <= SYNC_MAX) {
	    buttons = al;
	    inState = IS_X1;
	}
	return TRUE;
    }
    if (inState & IS_X1) {
	deltaX = (sbyte) al;
	inState = IS_Y1;
	return TRUE;
    }
    if (inState & IS_Y1) {
	deltaY = (sbyte) al;
	inState = IS_X2;
	return TRUE;
    }
    if (inState & IS_X2) {
	deltaX = (sword) (deltaX + (sbyte) al);
	inState = IS_Y2;
	return TRUE;
    }
    if (inState & IS_Y2)		/* the mouse counts y up */
	MouseSendEvents((byte) (buttons | ~7), deltaX,
			(sword) -(deltaY + (sbyte) al), FALSE);
    inState = IS_START;			/* IS_ERR: the byte dropped */
    return TRUE;
}

/* MouseDevError: the packet lost */
static void _pascal MouseDevError(word data, word error, word bp)
{
    (void) data;
    (void) error;
    (void) bp;
    inState = IS_ERR;
    mouseErrors++;
}

/* MouseDevInit of the asm: the port at 1200 baud, raw, OUT2, the
 * routines */
Boolean MouseSetDevice(DriverRegs *r)
{
    DriverRegs s;

    (void) r;
    if (MouseOpenPort(DEF_PORT, MOUSE_INBUF_SIZE, MOUSE_OUTBUF_SIZE))
	return TRUE;
    memset(&s, 0, sizeof(s));
    s.DR_ax = (word) ((SM_RAW << 8) | DEF_FORMAT);
    s.DR_cx = SB_1200;
    (void) CallSer(DR_SERIAL_SET_FORMAT, &s);
    memset(&s, 0, sizeof(s));
    s.DR_ax = DEF_MODEM;
    (void) CallSer(DR_SERIAL_SET_MODEM, &s);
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

/* MouseDevTest: a serial device cannot be told */
word MouseTestDevice(DriverRegs *r)
{
    (void) r;
    return DP_CANT_TELL;
}
