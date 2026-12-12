/*
 * ps2.c -- the device part of the PS/2 mouse driver (ps2.asm), with
 * Driver/Mouse/mouseCommon.c: any mouse in the IBM PS/2 port.  dos32
 * only (the PC's keyboard controller).
 *
 * As DOS16 the driver trusts the PS/2 BIOS (int 15h, ah = c2h) with the
 * protocol of the mouse; that is mousePS2Bios.c here, on the 8042 (a
 * 32-bit driver cannot be called back by the real-mode BIOS).  The order
 * of the calls is the asm's, which is the Microsoft PS/2 driver's.
 *
 * Not ported: CHECK_MOUSE_AFTER_POWER_RESUME (the dialogs when the mouse
 * is not connected, a product option), LOG_EVENTS.  The device table
 * (MouseExtendedInfoSeg) is not there yet (no C driver has one).
 */
#include "../mouseCommon.h"
#include "../mousePS2Bios.h"

#include <ghal.h>

MOUSE_DRIVER_TABLE(2, 0);		/* MOUSE_NUM_BUTTONS */

/* the device names of the asm's MouseExtendedInfoSeg (not PZ_PCGEOS),
 * MouseExtendedInfo 0 each; the kernel makes the resource of them
 * (CInclude/geosdriver.h) */
static const char *const mouseNames[] = {
    "IBM PS/2 Mouse",
    "Interrupt-12-type Mouse",
    "Auxiliary Port Mouse",
    "PS/2-style Mouse",
    "Logitech PS/2 Mouse",
    "Logitech Series 2 Mouse",
    "Microsoft PS/2 Mouse",
    "Logitech TrackMan Portable (PS/2-style)"
};
static const word mouseInfo[] = { 0, 0, 0, 0, 0, 0, 0, 0 };
const DriverDeviceTable DriverDevices = {
    sizeof(mouseNames) / sizeof(mouseNames[0]), mouseNames, mouseInfo, 0
};

const byte mouseRates[] = { 10, 20, 40, 60, 80, 100, 200, 255 };
const word mouseNumRates = sizeof(mouseRates);
static const byte mouseRateCmds[] = {
    MOUSE_RATE_10, MOUSE_RATE_20, MOUSE_RATE_40, MOUSE_RATE_60,
    MOUSE_RATE_80, MOUSE_RATE_100, MOUSE_RATE_200, MOUSE_RATE_200
};

static byte Bios(word ax, byte bh)
{
    return MouseBios(ax, &bh, NULL, NULL, NULL);
}

/*
 * MouseDevHandler: a packet.  One that overflowed, or whose deltas do
 * not have the signs of its status byte, is dropped.  The buttons as
 * MouseButtonBits: 0000LMR0 shifted right once, 1 = up; y down.
 */
static void MouseDevHandler(byte status, sbyte deltaX, sbyte deltaY,
			    sbyte deltaZ)
{
    byte bh;

    (void) deltaZ;
    if (status & (MDHS_Y_OVERFLOW | MDHS_X_OVERFLOW))
	return;
    if (((status & MDHS_Y_NEGATIVE) != 0) != (deltaY < 0) ||
	((status & MDHS_X_NEGATIVE) != 0) != (deltaX < 0))
	return;
    bh = (byte) ((status & (MDHS_MIDDLE_DOWN | MDHS_RIGHT_DOWN)) |
		 ((status & MDHS_LEFT_DOWN) << 3));
    bh = (byte) ~(bh >> 1);
    MouseSendEvents(bh, deltaX, (sword) -deltaY, FALSE);
}

/* MouseDevInit of the asm: the mouse on; MouseStatus */
static byte MouseDevOn(void)
{
    byte s;

    ghal_hostlock_enter();		/* SysLockBIOS */
    /* in the Microsoft PS/2 driver's order; the rate of 60 keeps resend
     * bytes out of the packets */
    (void) Bios(MOUSE_SET_RESOLUTION, MOUSE_RES_8_PER_MM);
    MouseBiosSetHandler(MouseDevHandler);
    s = Bios(MOUSE_ENABLE_DISABLE, MOUSE_ENABLE);
    (void) Bios(MOUSE_EXTENDED_CMD, MOUSE_EXTC_SINGLE_SCALE);
    (void) Bios(MOUSE_SET_RATE, MOUSE_RATE_60);
    ghal_hostlock_leave();
    return s;
}

/* DR_INIT: the mouse is turned on by DRE_SET_DEVICE */
Boolean MouseDevInit(void)
{
    return FALSE;
}

Boolean MouseDevExit(void)
{
    (void) Bios(MOUSE_ENABLE_DISABLE, MOUSE_DISABLE);
    MouseBiosSetHandler(NULL);
    return FALSE;
}

Boolean MouseSetDevice(DriverRegs *r)
{
    (void) r;
    (void) MouseDevOn();
    return FALSE;
}

/*
 * MouseTestDevice: the BIOS found a mouse, and it answers a reset
 * (3-byte packets), resent as often as it asks, up to MAX_NUM_RESETS.
 */
word MouseTestDevice(DriverRegs *r)
{
    int n;
    byte s;

    (void) r;
    if (!MouseBiosHasPointer())
	return DP_NOT_PRESENT;
    (void) Bios(MOUSE_INIT, 3);
    for (n = 0; n < MAX_NUM_RESETS; n++) {
	s = Bios(MOUSE_RESET, 0);
	if (s == MS_SUCCESSFUL)
	    return DP_PRESENT;
	if (s != MS_NEED_TO_RESEND)
	    break;
    }
    return DP_NOT_PRESENT;
}

void MouseDevSetRate(word index)
{
    (void) Bios(MOUSE_SET_RATE, mouseRateCmds[index]);
}
