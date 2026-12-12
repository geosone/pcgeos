/*
 * mouseInt33.c -- the DOS mouse driver (INT 33h) for GenMouse, ctm and
 * ctmabs: the int 51 calls, MouseReset, the event handler as a real-mode
 * callback, the button mangling of their MouseDevHandler.  See
 * mouseInt33.h.  dos32 only.
 */
#include "mouseInt33.h"

#include <ghal.h>
#include <string.h>
#include <Internal/videoDr.h>
#include <Internal/grWinInt.h>

/* winIndividual.c: not in the C API of win.h (screen coordinates) */
void WinInvalTree(Handle win, const Region *reg, word axParam,
		  word bxParam, word cxParam, word dxParam);

#define DOS_MOUSE_INT	0x33		/* int 51 */
#define FAKE_GSTATE	1		/* the bogus exclusive GState */

static MouseInt33Handler *handler;
static uint16_t cbSeg, cbOff;
static Boolean cbAllocated;

word MouseInt33(word ax, word *bx, word *cx, word *dx)
{
    ghal_dos_regs r;

    memset(&r, 0, sizeof(r));
    r.eax = ax;
    r.ebx = bx ? *bx : 0;
    r.ecx = cx ? *cx : 0;
    r.edx = dx ? *dx : 0;
    if (ghal_dos_int(DOS_MOUSE_INT, &r) != GHAL_OK)
	return 0;
    if (bx)
	*bx = (word) r.ebx;
    if (cx)
	*cx = (word) r.ecx;
    if (dx)
	*dx = (word) r.edx;
    return (word) r.eax;
}

word MouseInt33Reset(word *buttons, Boolean checkSuspend)
{
    GeodeHandle vid = GeodeGetDefaultDriver(GDDT_VIDEO);
    DriverInfoStruct *dis = vid ? GeodeInfoDriver(vid) : NULL;
    DriverRegs v;
    GeodeHandle ptrDriver;
    WindowHandle root;
    word ax;

    /* no video driver: nothing to hold up (the asm's bogusStrategy) */
    if (dis) {
	memset(&v, 0, sizeof(v));
	v.DR_bx = FAKE_GSTATE;
	(void) DriverCall(dis, DR_VID_START_EXCLUSIVE, &v);
    }
    ax = MouseInt33(MF_RESET, buttons, NULL, NULL);
    if (!dis)
	return ax;
    memset(&v, 0, sizeof(v));
    v.DR_bx = FAKE_GSTATE;
    (void) DriverCall(dis, DR_VID_END_EXCLUSIVE, &v);
    if (!(word) v.DR_ax)		/* nothing was held up */
	return ax;
    root = ImGetPtrWin(&ptrDriver);
    if (!root || (checkSuspend && mouseSuspending))
	return ax;
    /* the bounds the exclusive held up: si, di, cx, dx */
    WinInvalTree(root, NULL, (word) v.DR_si, (word) v.DR_di, (word) v.DR_cx,
		 (word) v.DR_dx);
    return ax;
}

/* the DOS driver's far call: its registers */
static void Callback(ghal_dos_regs *r, void *ctx)
{
    (void) ctx;
    if (handler)
	handler((word) r->eax, (word) r->ebx, (word) r->ecx, (word) r->edx);
}

/* GEOS ends without DR_EXIT: the DOS driver forgets the handler */
static void ResetAtEnd(void *ctx)
{
    (void) ctx;
    (void) MouseInt33(MF_RESET, NULL, NULL, NULL);
}

Boolean MouseInt33SetHandler(word mask, MouseInt33Handler *h)
{
    ghal_dos_regs r;

    handler = h;
    if (!cbAllocated) {
	if (ghal_dos_callback_alloc(Callback, NULL, &cbSeg, &cbOff) !=
	    GHAL_OK)
	    return TRUE;
	cbAllocated = TRUE;
	(void) ghal_cleanup_add(ResetAtEnd, NULL);
    }
    memset(&r, 0, sizeof(r));
    r.eax = MF_DEFINE_EVENT_HANDLER;
    r.ecx = mask;
    r.es = cbSeg;
    r.edx = cbOff;
    return ghal_dos_int(DOS_MOUSE_INT, &r) != GHAL_OK;
}

void MouseInt33FreeHandler(void)
{
    handler = NULL;
    if (!cbAllocated)
	return;
    ghal_cleanup_remove(ResetAtEnd, NULL);
    ghal_dos_callback_free(cbSeg, cbOff);
    cbAllocated = FALSE;
}

/*
 * <M,R,L> with 1 = pressed becomes <L,M,R> with 0 = pressed, and the
 * bits the DOS driver does not give appear up (MouseDevHandler)
 */
byte MouseInt33Buttons(word bx)
{
    byte b = (byte) (bx & 7);
    byte l = (byte) (b & 1);

    return (byte) ~((l << 2) | (b >> 1));
}
