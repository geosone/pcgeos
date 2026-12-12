/*
 * ctm.c -- the device part of the CuteMouse wheel mouse driver
 * (ctm.asm), with Driver/Mouse/mouseCommon.c: the mouse of the CuteMouse
 * DOS driver with its wheel (bh of the event), through INT 33h.  dos32
 * only.  As genmouse.c otherwise.
 *
 * The DOS driver calls MouseDevHandler at every event, through the
 * real-mode callback of mouseInt33.c.  The handler only says that there
 * was motion (GEN_MOUSE_MAGIC as both deltas); the input monitor at
 * ML_DRIVER replaces it with the motion counters of the DOS driver
 * (function 000Bh), accelerated, or swallows the event if they are 0.
 * So the DOS driver's idea of the screen size does not limit the
 * pointer.
 *
 * MOUSE_HAS_WHEEL (the wheel as MSG_IM_MOUSE_WHEEL_VERTICAL after the
 * other events), MIDDLE_IS_DOUBLE_PRESS, * MOUSE_DONT_ACCELERATE (the monitor accelerates), MOUSE_CANT_SET_RATE.
 * As mouseCommon.c says, MOUSE_COMBINE_DISCARD has no counterpart.
 * Port32: MouseDevInit runs at DR_INIT and again at DRE_SET_DEVICE, as in
 * the asm; the monitor is added only once (the asm added it twice).  Not ported: the GEOS 2.x variant
 * (MOUSE_HAS_WHEEL_KEYS, the wheel as keys).
 * The device table (MouseExtendedInfoSeg) is not there yet.
 */
#include "../mouseInt33.h"

#include <ghal.h>

MOUSE_DRIVER_TABLE(3, 0);		/* MOUSE_NUM_BUTTONS, set at init */

static Boolean mouseSet;		/* the device was initialized */
static Monitor mouseMonitor;
static Boolean monitorOn;

/* MouseDevHandler: the state of the mouse; bh the wheel (wheelData) */
static void MouseDevHandler(word events, word bx, word x, word y)
{
    sword d = 0;

    (void) x;
    (void) y;
    if (events & ME_MOTION)
	d = (sword) GEN_MOUSE_MAGIC;
    MouseSendEvents(MouseInt33Buttons(bx), d, d, FALSE);
    MouseSendWheel((sbyte) (bx >> 8));
}

/*
 * MouseMonitor: a pointer change of ours gets the motion the DOS driver
 * counted, accelerated; none, and it is swallowed.
 */
static byte MouseMonitor(Monitor *mon, ImEvent *ev)
{
    word cx = 0, dx = 0;

    (void) mon;
    if (ev->IE_message != MSG_IM_PTR_CHANGE ||
	ev->IE_cx != GEN_MOUSE_MAGIC || ev->IE_dx != GEN_MOUSE_MAGIC)
	return MF_DATA;
    (void) MouseInt33(MF_READ_MOTION, NULL, &cx, &dx);
    if (!(cx | dx))
	return 0;
    ev->IE_cx = (word) MouseAccelerate((sword) cx);
    ev->IE_dx = (word) MouseAccelerate((sword) dx);
    return MF_DATA;
}

/* MouseDevInit: the DOS driver reset, our handler, the monitor */
Boolean MouseDevInit(void)
{
    word buttons = 3;		/* early Logitech drivers keep bx */

    mouseSet = TRUE;
    (void) MouseInt33Reset(&buttons, TRUE);
    /* two-button drivers get upset by events of a third button; with
     * three, the wheel too (bit 7) */
    DriverTable.MDI_numButtons = buttons;
    (void) MouseInt33SetHandler(buttons == 2 ? 0x1f : 0xff,
				MouseDevHandler);
    if (!monitorOn) {
	(void) ImAddMonitor(&mouseMonitor, ML_DRIVER, MouseMonitor);
	monitorOn = TRUE;
    }
    return FALSE;
}

Boolean MouseDevExit(void)
{
    if (!mouseSet)
	return FALSE;
    (void) MouseInt33Reset(NULL, TRUE);	/* takes our handler out */
    MouseInt33FreeHandler();
    if (monitorOn) {
	ImRemoveMonitor(&mouseMonitor, MF_REMOVE_IMMEDIATE);
	monitorOn = FALSE;
    }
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
    return MouseInt33Reset(&buttons, TRUE) ? DP_PRESENT : DP_NOT_PRESENT;
}
