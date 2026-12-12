/*
 * ctmabs.c -- the device part of the absolute CuteMouse wheel mouse
 * driver (ctmabs.asm), with Driver/Mouse/mouseCommon.c: the position the
 * DOS mouse driver keeps (INT 33h), not its motion, for Basebox (a
 * DOSBox) and CuteMouse; the wheel in bh of the event.  dos32 only.
 *
 * The DOS driver calls MouseDevHandler at every event, through the
 * real-mode callback of mouseInt33.c; the position goes to the input
 * manager as it is (MOUSE_USES_ABSOLUTE_DELTAS).  The DOS driver's
 * limits are the default video driver's screen.
 *
 * MOUSE_HAS_WHEEL, MIDDLE_IS_DOUBLE_PRESS, MOUSE_CANT_SET_RATE.  Not
 * ported: the GEOS 2.x variant (MOUSE_HAS_WHEEL_KEYS).  The device table
 * (MouseExtendedInfoSeg) is not there yet.
 */
#include "../mouseInt33.h"

#include <ghal.h>
#include <Internal/videoDr.h>

MOUSE_DRIVER_TABLE(3, 0);		/* MOUSE_NUM_BUTTONS, set at init */

static Boolean mouseSet;		/* the device was initialized */

/* MouseDevHandler: the state of the mouse; bh the wheel (wheelData) */
static void MouseDevHandler(word events, word bx, word x, word y)
{
    (void) events;
    MouseSendEvents(MouseInt33Buttons(bx), (sword) x, (sword) y, TRUE);
    MouseSendWheel((sbyte) (bx >> 8));
}

/*
 * MouseDevInit: the DOS driver reset, our handler, the limits of the
 * screen
 */
Boolean MouseDevInit(void)
{
    word buttons = 3;		/* early Logitech drivers keep bx */
    GeodeHandle vid;
    VideoDriverInfo *vdi;
    word lo, hi;

    mouseSet = TRUE;
    (void) MouseInt33Reset(&buttons, FALSE);
    /* two-button drivers get upset by events of a third button; with
     * three, the wheel too (bit 7) */
    DriverTable.MDI_numButtons = buttons;
    (void) MouseInt33SetHandler(buttons == 2 ? 0x1f : 0xff,
				MouseDevHandler);
    vid = GeodeGetDefaultDriver(GDDT_VIDEO);
    if (!vid)
	return FALSE;
    vdi = (VideoDriverInfo *) GeodeInfoDriver(vid);
    lo = 0;
    hi = vdi->VDI_pageH;
    (void) MouseInt33(MF_SET_Y_LIMITS, NULL, &lo, &hi);
    lo = 0;
    hi = vdi->VDI_pageW;
    (void) MouseInt33(MF_SET_X_LIMITS, NULL, &lo, &hi);
    return FALSE;
}

Boolean MouseDevExit(void)
{
    if (!mouseSet)
	return FALSE;
    (void) MouseInt33Reset(NULL, FALSE);	/* takes our handler out */
    MouseInt33FreeHandler();
    return FALSE;
}

Boolean MouseSetDevice(DriverRegs *r)
{
    (void) r;
    return MouseDevInit();
}

/* MouseTestDevice: the DOS driver answers the reset */
word MouseTestDevice(DriverRegs *r)
{
    word buttons = 3;

    (void) r;
    return MouseInt33Reset(&buttons, FALSE) ? DP_PRESENT : DP_NOT_PRESENT;
}
