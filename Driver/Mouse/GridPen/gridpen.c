/*
 * gridpen.c -- the device part of the GRiDPAD pen driver (gridpen.asm),
 * with Driver/Mouse/mouseCommon.c.  dos32 only (the pad's BIOS).
 *
 * The pen is the GRiD pen overlay of the pad's BIOS: int 15h, ah = e4h,
 * al = the overlay function.  The BIOS fills a buffer of conventional
 * memory with the points; a kernel timer polls it every MOUSE_DELAY
 * ticks (the BIOS interrupt of the original was never used: "if 0").
 * Points are absolute, calibrated by the overlay's own calibration, and
 * scaled to the 640 x 400 display.  One button: the pen.
 */
#include "../mouseCommon.h"

#include <ghal.h>
#include <timer.h>
#include <string.h>

MouseDriverInfo DriverTable = {
    { { DRIVER_STRATEGY(MouseStrategy), DA_HAS_EXTENDED_INFO,
	DRIVER_TYPE_INPUT }, 0 },
    1, 0, 0, 0 };

static const char *const mouseNames[] = { "GRiDPAD Pen" };
static const word mouseInfo[] = { 0 };
const DriverDeviceTable DriverDevices = { 1, mouseNames, mouseInfo, 0 };

#define GRID_DISPLAY_X		640
#define GRID_DISPLAY_Y		400
#define GRID_MAX_OVERLAY_COORD	0x3ff
#define GRID_INTERRUPT		0x15
#define GRID_SUBSYSTEM_INT	0xe4
#define MOUSE_DELAY		4	/* ticks between polls */
#define OVERLAY_BUFFER_SIZE	256

#define GSF_TEST_OVERLAY	0x60
#define GSF_INIT_OVERLAY	0x61
#define GSF_EXIT_OVERLAY	0x62
#define GSF_GET_POINT		0x64
#define GSF_READ_CALIBRATION	0x66

static TimerHandle timerHandle;
static word timerID;
static ghal_dos_mem overlay;		/* the BIOS's buffer */
static word upperLeftX, upperLeftY, mouseScaleX, mouseScaleY;
static word lastXPos, lastYPos, lastXOverlay, lastYOverlay;
static volatile int inHandler;

/* CallGrid: returns the carry; the registers as the BIOS leaves them */
static Boolean CallGrid(byte function, ghal_dos_regs *r)
{
    r->eax = (word) ((GRID_SUBSYSTEM_INT << 8) | function);
    if (ghal_dos_int(GRID_INTERRUPT, r) != GHAL_OK)
	return TRUE;
    return (r->flags & 1) != 0;
}

/* MouseDevHandler (the timer's): every point the BIOS has */
static void MouseDevHandler(word data, dword tickCount)
{
    ghal_dos_regs r;

    (void) data;
    (void) tickCount;
    if (inHandler)
	return;
    inHandler = 1;
    for (;;) {
	word ax, bx, cx;
	sword x, y;
	byte bh;

	memset(&r, 0, sizeof(r));
	if (CallGrid(GSF_GET_POINT, &r))
	    break;			/* no more points */
	ax = (word) r.eax;
	bx = (word) r.ebx;
	cx = (word) r.ecx;
	if (ax != 1) {			/* the pen is up */
	    MouseSendEvents(MOUSE_BUTTONS_UP, (sword) lastXPos,
			    (sword) lastYPos, TRUE);
	    continue;
	}
	if (lastXOverlay == bx && lastYOverlay == cx)
	    continue;			/* (x, y) did not change */
	lastXOverlay = bx;
	if (bx >= GRID_MAX_OVERLAY_COORD)
	    continue;
	lastYOverlay = cx;
	if (cx >= GRID_MAX_OVERLAY_COORD)
	    continue;
	/* calibration: (position - upper left) * display / scale */
	x = (sword) (((dword) (word) (bx - upperLeftX) * GRID_DISPLAY_X) /
		     mouseScaleX);
	y = (sword) (((dword) (word) (cx - upperLeftY) * GRID_DISPLAY_Y) /
		     mouseScaleY);
	if (x < 0 || y < 0)
	    continue;
	bh = (byte) ~MOUSE_B0;		/* B0 down, the others up */
	lastXPos = (word) x;
	lastYPos = (word) y;
	MouseSendEvents(bh, x, y, TRUE);
    }
    inHandler = 0;
}

/* DR_INIT: the overlay is taken by DRE_SET_DEVICE */
Boolean MouseDevInit(void)
{
    return FALSE;
}

/* MouseDevInit of the asm: the overlay on, its calibration, the poll */
static Boolean OverlayOn(void)
{
    ghal_dos_regs r;
    word ax, bx, cx, dx;

    if (timerHandle)
	return FALSE;
    if (ghal_dos_mem_alloc(OVERLAY_BUFFER_SIZE + 2, 0, &overlay) != GHAL_OK)
	return TRUE;
    *(word *) overlay.ptr = OVERLAY_BUFFER_SIZE;
    memset(&r, 0, sizeof(r));
    r.ecx = overlay.segment;		/* cx:bx the buffer */
    r.ebx = 0;
    if (CallGrid(GSF_INIT_OVERLAY, &r)) {
	ghal_dos_mem_free(&overlay);
	return TRUE;
    }
    memset(&r, 0, sizeof(r));
    (void) CallGrid(GSF_READ_CALIBRATION, &r);
    ax = (word) r.eax;
    bx = (word) r.ebx;
    cx = (word) r.ecx;
    dx = (word) r.edx;
    upperLeftX = ax;
    upperLeftY = bx;
    mouseScaleX = (word) (cx - ax);
    mouseScaleY = (word) (dx - bx);
    if (!mouseScaleX || !mouseScaleY) {	/* (the asm would divide by 0) */
	memset(&r, 0, sizeof(r));
	(void) CallGrid(GSF_EXIT_OVERLAY, &r);
	ghal_dos_mem_free(&overlay);
	return TRUE;
    }
    timerHandle = TimerStart(TIMER_ROUTINE_CONTINUAL,
			     TimerRoutineOptr(MouseDevHandler), MOUSE_DELAY,
			     0, MOUSE_DELAY, &timerID);
    return FALSE;
}

Boolean MouseDevExit(void)
{
    ghal_dos_regs r;

    if (timerHandle) {
	TimerStop(timerHandle, timerID);
	timerHandle = 0;
	memset(&r, 0, sizeof(r));
	(void) CallGrid(GSF_EXIT_OVERLAY, &r);
	ghal_dos_mem_free(&overlay);
    }
    return FALSE;
}

/* the overlay answers GSF_TEST_OVERLAY (carry clear) when it is there */
word MouseTestDevice(DriverRegs *r)
{
    ghal_dos_regs g;

    (void) r;
    memset(&g, 0, sizeof(g));
    return CallGrid(GSF_TEST_OVERLAY, &g) ? DP_NOT_PRESENT : DP_PRESENT;
}

Boolean MouseSetDevice(DriverRegs *r)
{
    (void) r;
    return OverlayOn();
}
