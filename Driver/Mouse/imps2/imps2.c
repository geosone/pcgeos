/*
 * imps2.c -- the device part of the IntelliMouse PS/2 wheel mouse driver
 * (imps2.asm), with Driver/Mouse/mouseCommon.c (compiled with
 * MIDDLE_IS_DOUBLE_PRESS: the middle button double-clicks).  dos32 only
 * (the PC's keyboard controller).
 *
 * As DOS16 the driver goes through the PS/2 BIOS (int 15h, ah = c2h),
 * here mousePS2Bios.c on the 8042: 4-byte packets, and the sample rates
 * 200, 100, 80 that turn the wheel on (Bret E. Johnson's
 * InitializeWheel); the mouse is there if it then says it is an
 * IntelliMouse (ID 3).  The fourth byte is the wheel: > 0 down, sent
 * after the motion and the buttons (MouseSendWheelEventNative).
 *
 * The native wheel only (MOUSE_HAS_WHEEL); the GEOS 2.x version with
 * the wheel as keys (MOUSE_HAS_WHEEL_KEYS, MouseSetWheelAction) is not
 * ported.  The device table (MouseExtendedInfoSeg) is not there yet (no
 * C driver has one).
 */
#include "../mouseCommon.h"
#include "../mousePS2Bios.h"

#include <ghal.h>

#define MOUSE_PACKET_SIZE	4	/* a wheel: 4 bytes */

MOUSE_DRIVER_TABLE(3, 0);		/* MOUSE_NUM_BUTTONS */

/* the device names of the asm's MouseExtendedInfoSeg (MOUSE_HAS_WHEEL);
 * the kernel makes the resource of them (CInclude/geosdriver.h) */
static const char *const mouseNames[] = {
    "Intellimouse-compatible PS/2 Wheel Mouse"
};
static const word mouseInfo[] = { MEI_WHEEL };
const DriverDeviceTable DriverDevices = { 1, mouseNames, mouseInfo, 0 };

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

/* the wheel on: the rates 200, 100, 80 */
static void KnockWheel(void)
{
    (void) Bios(MOUSE_SET_RATE, MOUSE_RATE_200);
    (void) Bios(MOUSE_SET_RATE, MOUSE_RATE_100);
    (void) Bios(MOUSE_SET_RATE, MOUSE_RATE_80);
}

/*
 * MouseDevHandler: a packet, as ps2.asm's, and the wheel.  A packet that
 * overflowed, or whose deltas do not have the signs of its status byte,
 * is dropped with its wheel.
 */
static void MouseDevHandler(byte status, sbyte deltaX, sbyte deltaY,
			    sbyte deltaZ)
{
    byte bh;

    if (status & (MDHS_Y_OVERFLOW | MDHS_X_OVERFLOW))
	return;
    if (((status & MDHS_Y_NEGATIVE) != 0) != (deltaY < 0) ||
	((status & MDHS_X_NEGATIVE) != 0) != (deltaX < 0))
	return;
    bh = (byte) ((status & (MDHS_MIDDLE_DOWN | MDHS_RIGHT_DOWN)) |
		 ((status & MDHS_LEFT_DOWN) << 3));
    bh = (byte) ~(bh >> 1);
    MouseSendEvents(bh, deltaX, (sword) -deltaY, FALSE);
    MouseSendWheel(deltaZ);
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

/* MouseSetDevice: 4-byte packets (which resets the mouse) first, the
 * wheel, the handler, then the mode and on */
Boolean MouseSetDevice(DriverRegs *r)
{
    (void) r;
    ghal_hostlock_enter();		/* SysLockBIOS */
    (void) Bios(MOUSE_INIT, MOUSE_PACKET_SIZE);
    KnockWheel();
    MouseBiosSetHandler(MouseDevHandler);
    (void) Bios(MOUSE_SET_RATE, MOUSE_RATE_60);
    (void) Bios(MOUSE_SET_RESOLUTION, MOUSE_RES_8_PER_MM);
    (void) Bios(MOUSE_EXTENDED_CMD, MOUSE_EXTC_SINGLE_SCALE);
    (void) Bios(MOUSE_ENABLE_DISABLE, MOUSE_ENABLE);
    ghal_hostlock_leave();
    return FALSE;
}

/*
 * MouseTestDevice: the BIOS found a mouse, it says it is an IntelliMouse
 * once the wheel is knocked on, and it answers a reset, resent as often
 * as it asks, up to MAX_NUM_RESETS.
 */
word MouseTestDevice(DriverRegs *r)
{
    word ret = DP_NOT_PRESENT;
    byte bh = 0, s;
    int n;

    (void) r;
    ghal_hostlock_enter();		/* SysLockBIOS */
    if (!MouseBiosHasPointer())
	goto done;
    (void) Bios(MOUSE_INIT, MOUSE_PACKET_SIZE);
    KnockWheel();
    if (MouseBios(MOUSE_GET_TYPE, &bh, NULL, NULL, NULL) ||
	bh != MOUSE_ONE_WHEEL)
	goto done;
    for (n = 0; n < MAX_NUM_RESETS; n++) {
	s = Bios(MOUSE_RESET, 0);
	if (s == MS_SUCCESSFUL) {
	    ret = DP_PRESENT;
	    break;
	}
	if (s != MS_NEED_TO_RESEND)
	    break;
    }
done:
    ghal_hostlock_leave();
    return ret;
}

void MouseDevSetRate(word index)
{
    (void) Bios(MOUSE_SET_RATE, mouseRateCmds[index]);
}
