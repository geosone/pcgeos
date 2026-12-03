/*
 * imPen.c -- pen mode of the input manager (after imPen.asm):
 * ImStartPenMode, ImEndPenMode, ImInkReply and the ink monitor.
 *
 * In pen mode ([system] penBased) the UI starts the ink monitor
 * (ML_INK).  A press of the first button starts to collect the points
 * of the pointer; the UI asks the object under the press whether it
 * takes ink and answers with ImInkReply.  No ink: the points of that
 * stroke go.  Ink: the collected points are drawn (through the gstate
 * the object gave, else on a root window over the screen), and from
 * then on every move is drawn, until the pen stays up longer than
 * [system] inkTimeout (ticks, 54 if not given).  Then the points go to
 * the output in an InkHeader block (MSG_META_NOTIFY_WITH_DATA_BLOCK of
 * GWNT_INK), the drawn ink is taken away (by the save under area, else
 * by the UI redrawing its bounds: MSG_IM_REDRAW_AREA), and the monitor
 * waits for the next press.  A gesture callback may take strokes as a
 * gesture first (it gets the points and the number of strokes); a
 * GWNT_INK without a block then tells the flow object that the ink is
 * done.
 *
 * The points: a circular buffer of MAX_INK_POINTS, the older ones in
 * a block (inkHandle) once it is full, at most TOTAL_MAX_INK_POINTS;
 * the x of the last point of a stroke has IXC_TERMINATE_STROKE.
 *
 * The states (InkCollectionState):
 *   SKIP_UNTIL_START_SELECT         the events go on; a press of the
 *                                   first button alone is the first
 *                                   point
 *   COLLECT_UNTIL_END_SELECT        the points kept, not drawn (the UI
 *                                   has not said yet)
 *   COLLECT_AND_DRAW_UNTIL_END_SELECT  ink: kept and drawn
 *   COLLECT_AND_DRAW_AFTER_START_SELECT  ink, the pen up: the timeout
 *                                   runs; a press goes on drawing
 *   EAT_EVENTS_UNTIL_END_SELECT     the buffer was full at a press
 *   SEND_INK_ON_END_SELECT          full while drawing: sent at the
 *                                   release
 *   JUST_SEND_INK, SEND_CACHED_START_SELECT, SEND_CLEAR  sent as the
 *                                   next event (MF_MORE_TO_DO)
 *
 * Port32: the buffer of the points is static (the asm allocated a fixed
 * block and copied the monitor's code into one); the window and the
 * gstate of the ink are locked for each line that is drawn (the asm
 * kept them P-locked while ink was drawn), the window system's lock
 * being one for all windows (Library/Kernel/Win/winInt.h).  The height
 * of the save under area starts at the height of the ink window (the
 * asm subtracted a word of kdata at the offset of W_winRect.R_top).
 * No digitizer coordinates (INK_DIGITIZER_COORDS is FALSE in DOS16).
 */
#include "kernelC.h"
#include "imConstant.h"
#include "imInt.h"
#include "../Win/winInt.h"
#include "../Graphics/graphicsInt.h"

#include <input.h>
#include <timer.h>
#include <win.h>
#include <system.h>
#include <Internal/window.h>
#include <Internal/gstate.h>
#include <Internal/videoDr.h>
#include <Internal/mouseDr.h>

/* GWNT_INK of geoworks.h (whose GCN list names kernelC.h has as
 * macros) */
#define IM_GWNT_INK	0

#define MAX_INK_POINTS		500
#define TOTAL_MAX_INK_POINTS	7000

/* InkCollectionState */
enum {
    ICS_SKIP_UNTIL_START_SELECT,
    ICS_COLLECT_UNTIL_END_SELECT,
    ICS_COLLECT_AND_DRAW_UNTIL_END_SELECT,
    ICS_COLLECT_AND_DRAW_AFTER_START_SELECT,
    ICS_EAT_EVENTS_UNTIL_END_SELECT,
    ICS_SEND_INK_ON_END_SELECT,
    ICS_JUST_SEND_INK,
    ICS_SEND_CACHED_START_SELECT,
    ICS_SEND_CLEAR
};

/* CircularBufferStruct */
typedef struct {
    word	CBS_count;
    word	CBS_start;	/* the first point */
    word	CBS_last;	/* the last point stored */
    Point	CBS_data[MAX_INK_POINTS];
} CircularBuffer;

#define IH_DATA_OFFSET	((word) offsetof(InkHeader, IH_data))

static struct {
    Boolean		penMode;	/* inkData */
    word		status;		/* InkCollectionState */
    CircularBuffer	buf;
    MemHandle		inkHandle;	/* the points before the buffer's */
    word		numStrokes;
    Monitor		monitor;
    TimerHandle		timerHan;
    word		timerID;
    WindowHandle	inkWin;
    GStateHandle	defaultGState;
    GStateHandle	lockedGState;	/* the gstate the ink is drawn by */
    word		brushSize;	/* width high, height low */
    ImGestureCallback	*gestureCallback;
    Boolean		haveCalledGestureCallback;
    Point		curPoint;
    Point		upperLeft, lowerRight;	/* of the ink drawn */
    Boolean		winHasSaveUnder;
    sword		saveUnderUpper, saveUnderLower;
    word		savedCX, savedDX, savedBP;
} ink;

/* ---------------------------------------------------------------------
 * The point buffer
 * ------------------------------------------------------------------- */

/* a routine called with each point; TRUE stops */
typedef Boolean PointEnumCallback(word x, word y, void *data);

static void PointBufferInit(void)
{
    ink.buf.CBS_count = 0;
    ink.numStrokes = 0;
}

static word PointBufferGetCount(void)
{
    return ink.buf.CBS_count;
}

/*
 * PointBufferEnum: the points of the block, then of the buffer; TRUE
 * if the callback stopped it
 */
static Boolean PointBufferEnum(PointEnumCallback *cb, void *data)
{
    word i, n;

    if (ink.inkHandle) {
	InkHeader *h = MemLock(ink.inkHandle);
	InkPoint *p = (InkPoint *) ((byte *) h + IH_DATA_OFFSET);
	Boolean stop = FALSE;

	for (i = 0, n = h->IH_count; i < n && !stop; i++)
	    stop = cb(p[i].IP_x, p[i].IP_y, data);
	MemUnlock(ink.inkHandle);
	if (stop)
	    return TRUE;
    }
    if (!ink.buf.CBS_count)
	return FALSE;
    for (i = ink.buf.CBS_start;; ) {
	if (cb((word) ink.buf.CBS_data[i].P_x, (word) ink.buf.CBS_data[i].P_y,
	       data))
	    return TRUE;
	if (i == ink.buf.CBS_last)
	    return FALSE;
	if (++i == MAX_INK_POINTS)
	    i = 0;
    }
}

/* StoreInkCallback */
static Boolean StoreInk(word x, word y, void *data)
{
    InkPoint **p = data;

    (*p)->IP_x = x;
    (*p)->IP_y = y;
    (*p)++;
    return FALSE;
}

/*
 * AppendPointsToInkBlock: the points of the buffer added to the block
 * (made if there is none); the block locked, or 0 (it is freed) if it
 * cannot be had; *added the points added
 */
static InkHeader *AppendPointsToInkBlock(word *added)
{
    word n = PointBufferGetCount();
    InkHeader *h;
    InkPoint *dst;
    MemHandle mh;

    *added = n;
    if (!ink.inkHandle) {
	mh = MemAllocSetOwner(kernelCurrentGeode,
			      (word) (n * sizeof(InkPoint) + IH_DATA_OFFSET),
			      HF_DYNAMIC | HF_SHARABLE, HAF_LOCK);
	if (!mh)
	    return NULL;
	ink.inkHandle = mh;
	h = MemDeref(mh);
	h->IH_count = 0;
    } else {
	mh = ink.inkHandle;
	h = MemLock(mh);
	if (!MemReAlloc(mh, (word) ((h->IH_count + n) * sizeof(InkPoint) +
				    IH_DATA_OFFSET), 0)) {
	    ink.inkHandle = 0;
	    MemFree(mh);
	    return NULL;
	}
	h = MemDeref(mh);
    }
    /* the buffer's points only: the block is out of the way */
    dst = (InkPoint *) ((byte *) h + IH_DATA_OFFSET) + h->IH_count;
    ink.inkHandle = 0;
    (void) PointBufferEnum(StoreInk, &dst);
    ink.inkHandle = mh;
    h->IH_count = (word) (h->IH_count + n);
    return h;
}

/*
 * PointBufferAppend: a point; a full buffer goes into the block first;
 * TRUE if it cannot be kept (no memory, too many points)
 */
static Boolean PointBufferAppend(word x, word y)
{
    word i;

    if (ink.buf.CBS_count == MAX_INK_POINTS) {
	word added;
	InkHeader *h = AppendPointsToInkBlock(&added);
	Boolean tooMany;

	if (!h)
	    return TRUE;
	tooMany = h->IH_count >= TOTAL_MAX_INK_POINTS;
	MemUnlock(ink.inkHandle);
	ink.buf.CBS_count = 0;
	if (tooMany)
	    return TRUE;
    }
    if (!ink.buf.CBS_count)
	i = ink.buf.CBS_start = 0;
    else if ((i = (word) (ink.buf.CBS_last + 1)) == MAX_INK_POINTS)
	i = 0;
    ink.buf.CBS_last = i;
    ink.buf.CBS_count++;
    ink.buf.CBS_data[i].P_x = (sword) x;
    ink.buf.CBS_data[i].P_y = (sword) y;
    return FALSE;
}

/*
 * PointBufferDelete: the first n points, of the block first, then of
 * the buffer
 */
static void PointBufferDelete(word n)
{
    if (!n)
	return;
    if (ink.inkHandle) {
	InkHeader *h = MemLock(ink.inkHandle);

	if (n < h->IH_count) {
	    InkPoint *p = (InkPoint *) ((byte *) h + IH_DATA_OFFSET);

	    h->IH_count = (word) (h->IH_count - n);
	    memmove(p, p + n, h->IH_count * sizeof(InkPoint));
	    MemUnlock(ink.inkHandle);
	    return;
	}
	n = (word) (n - h->IH_count);
	MemFree(ink.inkHandle);
	ink.inkHandle = 0;
	if (!n)
	    return;
    }
    if (n != ink.buf.CBS_count) {
	ink.buf.CBS_start = (word) (ink.buf.CBS_start + n);
	if (ink.buf.CBS_start >= MAX_INK_POINTS)
	    ink.buf.CBS_start = (word) (ink.buf.CBS_start - MAX_INK_POINTS);
    }
    ink.buf.CBS_count = (word) (ink.buf.CBS_count - n);
}

/* PointBufferTerminate: the last point ends a stroke (the buffer could
 * not take more) */
static void PointBufferTerminate(void)
{
    if (ink.inkHandle) {
	InkHeader *h = MemLock(ink.inkHandle);

	if (h->IH_count)
	    ((InkPoint *) ((byte *) h + IH_DATA_OFFSET))[h->IH_count - 1].IP_x
		|= IXC_TERMINATE_STROKE;
	MemUnlock(ink.inkHandle);
	return;
    }
    if (ink.buf.CBS_count)
	ink.buf.CBS_data[ink.buf.CBS_last].P_x =
	    (sword) ((word) ink.buf.CBS_data[ink.buf.CBS_last].P_x |
		     IXC_TERMINATE_STROKE);
}

/* GetWidthAndHeightAdjustment: half the brush (less one), to center
 * it on the pen */
static void BrushAdjust(word *w, word *h)
{
    word b = (word) (ink.brushSize - 0x101);

    *w = (word) ((b >> 8) >> 1);
    *h = (word) ((b & 0xff) >> 1);
}

/* the point moved by the adjustment, the terminate bit kept */
static void ModifyPoint(word *x, word *y, word w, word h)
{
    word term = (word) (*x & IXC_TERMINATE_STROKE);
    sword v = (sword) (word) (*x << 1) >> 1;

    *y = (word) (*y - h);
    *x = (word) ((((word) (v - (sword) w)) & ~IXC_TERMINATE_STROKE) | term);
}

/* PointBufferModify: every point centered on the brush */
static void PointBufferModify(void)
{
    word w, h, i, n;

    BrushAdjust(&w, &h);
    if (!w && !h)
	return;
    if (ink.inkHandle) {
	InkHeader *hd = MemLock(ink.inkHandle);
	InkPoint *p = (InkPoint *) ((byte *) hd + IH_DATA_OFFSET);

	for (i = 0, n = hd->IH_count; i < n; i++)
	    ModifyPoint(&p[i].IP_x, &p[i].IP_y, w, h);
	MemUnlock(ink.inkHandle);
    }
    if (!ink.buf.CBS_count)
	return;
    for (i = ink.buf.CBS_start;; ) {
	ModifyPoint((word *) &ink.buf.CBS_data[i].P_x,
		    (word *) &ink.buf.CBS_data[i].P_y, w, h);
	if (i == ink.buf.CBS_last)
	    return;
	if (++i == MAX_INK_POINTS)
	    i = 0;
    }
}

/* FindLengthOfSegmentCallback: the points up to the end of the first
 * stroke */
static Boolean CountSegment(word x, word y, void *data)
{
    (void) y;
    (*(word *) data)++;
    return (x & IXC_TERMINATE_STROKE) != 0;
}

/* PointBufferGetNumStrokes: the strokes of the first n points of the
 * block */
static word PointBufferGetNumStrokes(word n)
{
    InkHeader *h;
    InkPoint *p;
    word i, strokes = 0;

    if (!ink.inkHandle)
	return 0;
    h = MemLock(ink.inkHandle);
    p = (InkPoint *) ((byte *) h + IH_DATA_OFFSET);
    for (i = 0; i < n; i++)
	if (p[i].IP_x & IXC_TERMINATE_STROKE)
	    strokes++;
    MemUnlock(ink.inkHandle);
    return strokes;
}

/* ---------------------------------------------------------------------
 * Drawing the ink
 * ------------------------------------------------------------------- */

/* the pointer's video driver with the window (the save under areas) */
static Boolean CallPtrDriverWin(word function, DriverRegs *r, Window *w)
{
    DriverStrategy *s = (DriverStrategy *) im.ptrStrategy;

    if (!s)
	return TRUE;
    r->DR_esDi = w;
    return s(function, r);
}

/* the mouse driver's combine mode (none while the points are kept) */
static void SetMouseCombineMode(byte mode)
{
    GeodeHandle gh = GeodeGetDefaultDriver(GDDT_MOUSE);
    DriverInfoStruct *dis;
    DriverRegs r;

    if (!gh || !(dis = GeodeInfoDriver(gh)))
	return;
    memset(&r, 0, sizeof(r));
    r.DR_cx = mode;
    (void) DriverCall(dis, DR_MOUSE_SET_COMBINE_MODE, &r);
}

/*
 * DrawInkLine: from the current point to x, y (the terminate bit
 * cleared); the bounds of the ink grow by the brush
 */
static void DrawInkLine(word x, word y)
{
    sword px = (sword) (word) (x << 1) >> 1, py = (sword) y;
    sword bw = (sword) (((ink.brushSize >> 8) >> 1) + 1);
    sword bh = (sword) (((ink.brushSize & 0xff) >> 1) + 1);
    sword sep[6];
    GrDraw d;

    if (ink.upperLeft.P_x == 0x7fff) {
	ink.upperLeft.P_x = (sword) (px - bw);
	ink.upperLeft.P_y = (sword) (py - bh);
	ink.lowerRight.P_x = (sword) (px + bw);
	ink.lowerRight.P_y = (sword) (py + bh);
    } else {
	if (px - bw < ink.upperLeft.P_x)
	    ink.upperLeft.P_x = (sword) (px - bw);
	if (py - bh < ink.upperLeft.P_y)
	    ink.upperLeft.P_y = (sword) (py - bh);
	if (px + bw > ink.lowerRight.P_x)
	    ink.lowerRight.P_x = (sword) (px + bw);
	if (py + bh > ink.lowerRight.P_y)
	    ink.lowerRight.P_y = (sword) (py + bh);
    }
    sep[0] = ink.curPoint.P_x;
    sep[1] = ink.curPoint.P_y;
    sep[2] = px;
    sep[3] = py;
    sep[4] = (sword) 0x8000;
    sep[5] = (sword) 0x8000;
    ink.curPoint.P_x = px;
    ink.curPoint.P_y = py;
    GrEnterGraphics(ink.lockedGState, &d);
    if (d.GD_w && !(d.GD_w->W_grFlags & WGF_MASK_NULL))
	GrDrawSeparatorFormat(&d, sep, ink.brushSize);
    GrExitGraphics(&d);
}

/* DrawInkCallback: the strokes, a new one after a terminated point */
static Boolean DrawInkCallback(word x, word y, void *data)
{
    word *prev = data;

    if (*prev & 0x8000) {
	ink.curPoint.P_x = (sword) (x & 0x7fff);
	ink.curPoint.P_y = (sword) y;
    }
    DrawInkLine(x, y);
    *prev = x;
    return FALSE;
}

/*
 * TrySaveUnder: a save under area of the ink window's width and the
 * height, centered on the first point, kept on the window; TRUE (and
 * its top and bottom) if it could be made
 */
static Boolean TrySaveUnder(sword left, sword right, sword height,
			    sword maxY, sword *top, sword *bottom)
{
    sword t, b;
    Window *w;
    DriverRegs r;
    Boolean failed;

    t = (sword) (ink.buf.CBS_data[ink.buf.CBS_start].P_y - (height >> 1));
    if (t < 0)
	t = 0;
    b = (sword) (t + height);
    if ((word) b > (word) maxY) {
	b = maxY;
	t = (sword) (b - height);
	if (t < 0)
	    t = 0;
    }
    memset(&r, 0, sizeof(r));
    r.DR_ax = (word) left;
    r.DR_bx = (word) t;
    r.DR_cx = (word) right;
    r.DR_dx = (word) b;
    w = MemLock(ink.inkWin);
    failed = CallPtrDriverWin(DR_VID_SAVE_UNDER, &r, w);
    if (!failed)
	w->W_saveUnder = (WinUnderFlags) r.DR_ax;
    MemUnlock(ink.inkWin);
    if (failed)
	return FALSE;
    *top = t;
    *bottom = b;
    return TRUE;
}

/* SetupSaveUnder: for ink on the ink window, the largest of four
 * heights (each half the one before) */
static void SetupSaveUnder(void)
{
    Window *w;
    sword left, right, bottom, height, t, b;
    word tries;

    ink.winHasSaveUnder = FALSE;
    if (ink.lockedGState != ink.defaultGState)
	return;
    w = MemLock(ink.inkWin);
    left = w->W_winRect.R_left;
    right = w->W_winRect.R_right;
    bottom = w->W_winRect.R_bottom;
    height = (sword) (bottom - w->W_winRect.R_top);
    MemUnlock(ink.inkWin);
    for (tries = 4; tries; tries--, height = (sword) ((word) height >> 1))
	if (TrySaveUnder(left, right, height, bottom, &t, &b)) {
	    ink.saveUnderUpper = t;
	    ink.saveUnderLower = b;
	    ink.winHasSaveUnder = TRUE;
	    return;
	}
}

/* RestoreSaveUnder: TRUE if there was none to restore */
static Boolean RestoreSaveUnder(void)
{
    Window *w = MemLock(ink.inkWin);
    DriverRegs r;
    Boolean none = TRUE;

    if (w->W_saveUnder) {
	memset(&r, 0, sizeof(r));
	r.DR_dsSi = NULL;		/* all of it */
	(void) CallPtrDriverWin(DR_VID_RESTORE_UNDER, &r, w);
	w->W_saveUnder = 0;
	none = FALSE;
    }
    MemUnlock(ink.inkWin);
    return none;
}

/* DoInvalBounds: the screen redrawn there (by the UI, through the
 * queue) */
static void DoInvalBounds(sword l, sword t, sword r, sword b)
{
    ImRedrawAreaParams p;

    p.IRAP_bounds.R_left = l;
    p.IRAP_bounds.R_top = t;
    p.IRAP_bounds.R_right = r;
    p.IRAP_bounds.R_bottom = b;
    p.IRAP_window = 0;
    CObjMessageP(MF_FORCE_QUEUE | MF_INSERT_AT_FRONT,
		 ConstructOptr(im.imThread, 0), MSG_IM_REDRAW_AREA,
		 &p, sizeof(p), NULL, 0);
}

/*
 * EraseInk: the exclusive given up (what was not drawn is redrawn);
 * the ink on the ink window goes by the save under area (the rest of
 * it redrawn), else all of it is redrawn; a gstate of the object is
 * destroyed, its ink stays
 */
static void EraseInk(void)
{
    GStateHandle gs = ink.lockedGState;
    Rectangle missed;

    GrReleaseExclusive(0, gs, &missed);
    if (missed.R_left >= 0)
	DoInvalBounds(missed.R_left, missed.R_top, missed.R_right,
		      missed.R_bottom);
    if (gs == ink.defaultGState) {
	sword l = ink.upperLeft.P_x, t = ink.upperLeft.P_y;
	sword r = (sword) (ink.lowerRight.P_x + 1);
	sword b = (sword) (ink.lowerRight.P_y + 1);

	if (ink.winHasSaveUnder && !RestoreSaveUnder()) {
	    if (t < ink.saveUnderUpper)
		DoInvalBounds(l, t, r, (sword) (ink.saveUnderUpper - 1));
	    if (b > ink.saveUnderLower)
		DoInvalBounds(l, (sword) (ink.saveUnderLower + 1), r, b);
	} else
	    DoInvalBounds(l, t, r, b);
    } else
	GrDestroyState(gs);
    {
	DriverRegs dr;

	memset(&dr, 0, sizeof(dr));
	(void) ImCallPtrDriver(DR_VID_SHOWPTR, &dr);
    }
}

/* ---------------------------------------------------------------------
 * The states
 * ------------------------------------------------------------------- */

static void StartTimeoutTimerAndWaitForStartSelect(void)
{
    ink.status = ICS_COLLECT_AND_DRAW_AFTER_START_SELECT;
    ink.timerHan = TimerStart(TIMER_EVENT_ONE_SHOT,
			      ConstructOptr(im.imThread, 0), penTimeout,
			      MSG_IM_INK_TIMEOUT, 0, &ink.timerID);
}

/*
 * CheckIfGesture: the strokes (all in the block) to the gesture
 * callback; the points it takes as a gesture go (the ink is erased if
 * all of them); TRUE if no strokes are left
 */
static Boolean CheckIfGesture(void)
{
    InkHeader *h;
    word added, strokes, taken;

    if (!ink.gestureCallback)
	return FALSE;
    h = AppendPointsToInkBlock(&added);
    if (!h)
	return FALSE;
    {
	/* the buffer's points are in the block now */
	MemHandle mh = ink.inkHandle;
	ink.inkHandle = 0;
	PointBufferDelete(PointBufferGetCount());
	ink.inkHandle = mh;
    }
    strokes = ink.numStrokes;
    if (strokes != 1 && !ink.haveCalledGestureCallback)
	strokes |= GCF_FIRST_CALL;
    taken = (word) ink.gestureCallback(
		(Point *) ((byte *) h + IH_DATA_OFFSET), h->IH_count, strokes);
    ink.haveCalledGestureCallback = TRUE;
    if (!taken) {
	MemUnlock(ink.inkHandle);
	return FALSE;
    }
    if (taken == h->IH_count)
	EraseInk();
    MemUnlock(ink.inkHandle);
    PointBufferDelete(taken);
    if (!ink.inkHandle) {
	ink.numStrokes = 0;
	return TRUE;
    }
    h = MemLock(ink.inkHandle);
    added = h->IH_count;
    MemUnlock(ink.inkHandle);
    ink.numStrokes = PointBufferGetNumStrokes(added);
    return ink.numStrokes == 0;
}

/* SkipUntilStartSelect: a press of the first button alone is the first
 * point */
static byte SkipUntilStartSelect(ImEvent *ev, byte f)
{
    if (ev->IE_message != IM_META_MOUSE_BUTTON ||
	!(ev->IE_bp & BI_B0_DOWN) ||
	(ev->IE_bp & (BI_B1_DOWN | BI_B2_DOWN | BI_B3_DOWN)))
	return f;
    SetMouseCombineMode(MCM_NO_COMBINE);
    if (ev->IE_bp & BI_BUTTON)
	return f;
    if (PointBufferAppend(ev->IE_cx, ev->IE_dx)) {
	if (ink.inkHandle) {
	    MemFree(ink.inkHandle);
	    ink.inkHandle = 0;
	}
	ink.status = ICS_EAT_EVENTS_UNTIL_END_SELECT;
	return (byte) (f & ~MF_DATA);
    }
    ink.status = ICS_COLLECT_UNTIL_END_SELECT;
    return f;
}

/* CollectUntilEndSelect: the points kept; the release ends the stroke */
static byte CollectUntilEndSelect(ImEvent *ev, byte f)
{
    word x = ev->IE_cx;

    if (ev->IE_message == IM_META_MOUSE_BUTTON) {
	if (!(ev->IE_bp & BI_B0_DOWN)) {
	    x |= IXC_TERMINATE_STROKE;
	    ink.numStrokes++;
	    ink.status = ICS_SKIP_UNTIL_START_SELECT;
	}
    } else if (ev->IE_message != IM_META_MOUSE_PTR)
	return f;
    if (PointBufferAppend(x, ev->IE_dx))
	PointBufferTerminate();
    return f;
}

/* CollectAndDrawUntilEndSelect: the points kept and drawn; at the
 * release a gesture, else the timeout */
static byte CollectAndDrawUntilEndSelect(ImEvent *ev, byte f)
{
    word w, h, x, y;
    Boolean end = FALSE;

    if (ev->IE_message != IM_META_MOUSE_BUTTON &&
	ev->IE_message != IM_META_MOUSE_PTR)
	return f;
    BrushAdjust(&w, &h);
    x = (word) (ev->IE_cx - w);
    y = (word) (ev->IE_dx - h);
    DrawInkLine(x, y);
    x &= 0x7fff;
    if (ev->IE_message == IM_META_MOUSE_BUTTON &&
	!(ev->IE_bp & BI_B0_DOWN)) {
	x |= IXC_TERMINATE_STROKE;
	ink.numStrokes++;
	end = TRUE;
    }
    if (PointBufferAppend(x, y)) {
	PointBufferTerminate();
	ink.status = ICS_SEND_INK_ON_END_SELECT;
	if (!end)
	    return f;
	ink.status = ICS_SEND_CLEAR;
	return (byte) (f | MF_MORE_TO_DO);
    }
    if (end) {
	if (CheckIfGesture()) {
	    ink.status = ICS_SEND_CLEAR;
	    return (byte) (f | MF_MORE_TO_DO);
	}
	StartTimeoutTimerAndWaitForStartSelect();
    }
    return f;
}

/* SendInk: the points to the output (GWNT_INK with the InkHeader
 * block, none if there was no memory); the ink erased */
static byte SendInk(ImEvent *ev, byte f)
{
    InkHeader *h;
    MemHandle mh = 0;
    word added;

    (void) f;
    ink.status = ICS_SKIP_UNTIL_START_SELECT;
    h = AppendPointsToInkBlock(&added);
    if (h)
	mh = ink.inkHandle;
    ink.inkHandle = 0;
    ink.numStrokes = 0;
    PointBufferDelete(PointBufferGetCount());
    if (h) {
	MemInitRefCount(mh, 1);
	h->IH_bounds.R_left = ink.upperLeft.P_x;
	h->IH_bounds.R_top = ink.upperLeft.P_y;
	h->IH_bounds.R_right = ink.lowerRight.P_x;
	h->IH_bounds.R_bottom = ink.lowerRight.P_y;
	MemUnlock(mh);
    }
    EraseInk();
    ev->IE_message = KMSG_META_NOTIFY_WITH_DATA_BLOCK;
    ev->IE_cx = MANUFACTURER_ID_GEOWORKS;
    ev->IE_dx = IM_GWNT_INK;
    ev->IE_bp = (word) mh;
    ev->IE_si = mh;
    return MF_DATA;
}

/* SendClear: GWNT_INK without a block (the flow object is done with
 * the ink, the strokes were gestures) */
static byte SendClear(ImEvent *ev, byte f)
{
    (void) f;
    ink.status = ICS_SKIP_UNTIL_START_SELECT;
    ev->IE_message = KMSG_META_NOTIFY_WITH_DATA_BLOCK;
    ev->IE_cx = MANUFACTURER_ID_GEOWORKS;
    ev->IE_dx = IM_GWNT_INK;
    ev->IE_bp = 0;
    ev->IE_si = 0;
    return MF_DATA;
}

/* SendCachedStartSelect: the press that came outside the ink's window
 * goes on (as a press in SKIP_UNTIL_START_SELECT) */
static byte SendCachedStartSelect(ImEvent *ev, byte f)
{
    (void) f;
    ev->IE_message = IM_META_MOUSE_BUTTON;
    ev->IE_cx = ink.savedCX;
    ev->IE_dx = ink.savedDX;
    ev->IE_bp = ink.savedBP;
    ink.status = ICS_SKIP_UNTIL_START_SELECT;
    return SkipUntilStartSelect(ev, MF_DATA);
}

/* CheckIfPointInVisibleRegion: of the window of the ink's gstate */
static Boolean PointInInkWindow(word x, word y)
{
    GState *gs = MemLock(ink.lockedGState);
    WindowHandle wh = gs->GS_window;
    Boolean in = FALSE;

    MemUnlock(ink.lockedGState);
    if (wh) {
	Rectangle b;

	WinTreeP();
	(void) MemLock(wh);
	in = GrTestPointInReg(WinReg(wh, ((Window *) MemDeref(wh))->W_visReg),
			      x, y, &b);
	MemUnlock(wh);
	WinTreeV();
    }
    return in;
}

/*
 * CollectAndDrawAfterStartSelect: a press during the timeout goes on
 * drawing (into a gstate of the object: only inside its window, else
 * the ink goes and the press after it)
 */
static byte CollectAndDrawAfterStartSelect(ImEvent *ev, byte f)
{
    word w, h, x, y;

    if (ev->IE_message != IM_META_MOUSE_BUTTON || !(ev->IE_bp & BI_B0_DOWN))
	return f;
    if (ink.timerHan)
	TimerStop(ink.timerHan, ink.timerID);
    ink.timerHan = 0;
    ink.timerID = 0;
    if (ink.lockedGState != ink.defaultGState &&
	!PointInInkWindow(ev->IE_cx, ev->IE_dx)) {
	f = SendInk(ev, f);
	ink.status = ICS_SEND_CACHED_START_SELECT;
	return (byte) (f | MF_MORE_TO_DO);
    }
    ink.status = ICS_SEND_INK_ON_END_SELECT;
    BrushAdjust(&w, &h);
    x = (word) ((ev->IE_cx - w) & 0x7fff);
    y = (word) (ev->IE_dx - h);
    if (PointBufferAppend(x, y))
	return f;
    ink.status = ICS_COLLECT_AND_DRAW_UNTIL_END_SELECT;
    ink.curPoint.P_x = (sword) x;
    ink.curPoint.P_y = (sword) y;
    DrawInkLine(x, y);
    return f;
}

/* EatEventsUntilEndSelect */
static byte EatEventsUntilEndSelect(ImEvent *ev, byte f)
{
    if (ev->IE_message == IM_META_MOUSE_BUTTON) {
	if (!(ev->IE_bp & BI_B0_DOWN))
	    ink.status = ICS_SKIP_UNTIL_START_SELECT;
	return 0;
    }
    if (ev->IE_message == IM_META_MOUSE_PTR ||
	ev->IE_message == IM_META_MOUSE_DRAG)
	return 0;
    return f;
}

/* SendInkOnEndSelect: the release goes on, then the ink */
static byte SendInkOnEndSelect(ImEvent *ev, byte f)
{
    if (ev->IE_message != IM_META_MOUSE_BUTTON || (ev->IE_bp & BI_B0_DOWN))
	return f;
    ink.status = ICS_JUST_SEND_INK;
    return (byte) (f | MF_MORE_TO_DO);
}

typedef byte InkStateRoutine(ImEvent *ev, byte f);

static InkStateRoutine *const inputFSMTable[] = {
    SkipUntilStartSelect,
    CollectUntilEndSelect,
    CollectAndDrawUntilEndSelect,
    CollectAndDrawAfterStartSelect,
    EatEventsUntilEndSelect,
    SendInkOnEndSelect,
    SendInk,
    SendCachedStartSelect,
    SendClear
};

/* LimitPtrToScreenLimits */
static void LimitPtr(ImEvent *ev)
{
    sword x = (sword) ev->IE_cx, y = (sword) ev->IE_dx;

    if (x < im.screenXMin)
	x = im.screenXMin;
    else if (x > im.screenXMax)
	x = im.screenXMax;
    if (y < im.screenYMin)
	y = im.screenYMin;
    else if (y > im.screenYMax)
	y = im.screenYMax;
    ev->IE_cx = (word) x;
    ev->IE_dx = (word) y;
}

/*
 * InkInputMonitor: every event through the state routine; the
 * position of the pointer as it came (the ink's points are moved by
 * the brush); the timeout (the timer's id) sends the ink
 */
static byte InkInputMonitor(Monitor *mon, ImEvent *ev)
{
    byte f = MF_DATA;
    word st = ink.status;

    (void) mon;
    if (ev->IE_message == MSG_IM_INK_TIMEOUT) {
	if (ev->IE_bp != ink.timerID)
	    return 0;
	ink.timerID = 0;
	ink.timerHan = 0;
	return SendInk(ev, MF_DATA);
    }
    if (st == ICS_SEND_CACHED_START_SELECT ||
	st >= ICS_COLLECT_AND_DRAW_AFTER_START_SELECT) {
	if (st != ICS_SEND_CACHED_START_SELECT) {
	    ink.savedCX = ev->IE_cx;
	    ink.savedDX = ev->IE_dx;
	    ink.savedBP = ev->IE_bp;
	}
	return inputFSMTable[st](ev, f);
    }
    ink.savedCX = ev->IE_cx;
    ink.savedDX = ev->IE_dx;
    ink.savedBP = ev->IE_bp;
    if (ev->IE_message == IM_META_MOUSE_PTR ||
	ev->IE_message == IM_META_MOUSE_BUTTON)
	LimitPtr(ev);
    f = inputFSMTable[st](ev, f);
    if (ev->IE_message != KMSG_META_NOTIFY_WITH_DATA_BLOCK) {
	ev->IE_cx = ink.savedCX;
	ev->IE_dx = ink.savedDX;
    }
    return f;
}

/* ---------------------------------------------------------------------
 * Entry points
 * ------------------------------------------------------------------- */

/* CreateInkWinAndGState: a transparent root window over the pointer's
 * screen, a gstate to draw on it */
static void CreateInkWinAndGState(void)
{
    Rectangle b;

    WinGetWinScreenBounds(im.pointerWin, &b);
    ink.inkWin = WinOpen(im.pointerDriverHandle, 0, 0,
			 WCF_TRANSPARENT | WCF_PLAIN, 0, 0, 0,
			 (word) (WPF_ROOT | WIN_PRIO_STD), 0,
			 kernelCurrentGeode, NULL, (word) b.R_left,
			 (word) b.R_top, (word) b.R_right, (word) b.R_bottom);
    ink.defaultGState = ink.inkWin ? GrCreateState(ink.inkWin) : 0;
}

/* DestroyInkWinAndGState: the ink erased if it was drawn */
static void DestroyInkWinAndGState(void)
{
    if (ink.status > ICS_COLLECT_UNTIL_END_SELECT &&
	ink.status != ICS_SEND_CACHED_START_SELECT)
	EraseInk();
    if (ink.defaultGState)
	GrDestroyState(ink.defaultGState);
    if (ink.inkWin)
	WinClose(ink.inkWin);
    ink.defaultGState = 0;
    ink.inkWin = 0;
}

/* ImStartPenMode: the buffer, the ink window, the monitor; TRUE if it
 * could not */
Boolean ImStartPenMode(void)
{
    if (ink.penMode)
	return FALSE;
    ink.penMode = TRUE;
    ink.status = ICS_SKIP_UNTIL_START_SELECT;
    ink.inkHandle = 0;
    PointBufferInit();
    CreateInkWinAndGState();
    (void) ImAddMonitor(&ink.monitor, ML_INK, InkInputMonitor);
    return FALSE;
}

/* ImEndPenMode: on the input manager's thread (MSG_IM_EXIT_PEN_MODE) */
void ImEndPenMode(void)
{
    CObjMessageP(MF_FORCE_QUEUE | MF_INSERT_AT_FRONT,
		 ConstructOptr(im.imThread, 0), MSG_IM_EXIT_PEN_MODE,
		 NULL, 0, NULL, 0);
}

/*
 * ImInkReply: whether the strokes since the last press are ink (the
 * gstate to draw them through, 0: anywhere; the brush, 0: the
 * default; the gesture callback, NULL: none); handled on the input
 * manager's thread
 */
void ImInkReply(Boolean isInk, GStateHandle gstate, word brushSize,
		ImGestureCallback *callback)
{
    ImInkReplyParams p;

    p.IIRP_gstate = gstate;
    p.IIRP_brushSize = brushSize;
    p.IIRP_callback = callback;
    CObjMessageP(MF_FORCE_QUEUE | MF_INSERT_AT_FRONT,
		 ConstructOptr(im.imThread, 0),
		 isInk ? MSG_IM_INK_REPLY_POSITIVE : MSG_IM_INK_REPLY_NEGATIVE,
		 &p, sizeof(p), NULL, 0);
}

/*
 * InkReplyHandler.  Ink: the gstate (an empty window drops the strokes
 * and tells the flow object), the exclusive, a save under area, the
 * points so far centered on the brush and drawn; a release was there
 * already: a gesture, else the timeout.  No ink: the first stroke goes
 * (while it is still collected, all of it, and the monitor waits for
 * the next press).
 */
static void InkReplyHandler(Boolean isInk, const ImInkReplyParams *p)
{
    if (!isInk) {
	word n = 0;

	SetMouseCombineMode(MCM_COMBINE);
	if (!PointBufferEnum(CountSegment, &n)) {
	    ink.status = ICS_SKIP_UNTIL_START_SELECT;
	    ink.numStrokes++;
	}
	PointBufferDelete(n);
	if (ink.numStrokes)
	    ink.numStrokes--;
	return;
    }
    ink.gestureCallback = p->IIRP_callback;
    SetMouseCombineMode(MCM_NO_COMBINE);
    ink.brushSize = p->IIRP_brushSize ? p->IIRP_brushSize
				      : SysGetInkWidthAndHeight();
    ink.lockedGState = p->IIRP_gstate ? p->IIRP_gstate : ink.defaultGState;
    {
	GrDraw d;
	Boolean null;

	GrEnterGraphics(ink.lockedGState, &d);
	null = !d.GD_w || (d.GD_w->W_grFlags & WGF_MASK_NULL);
	GrExitGraphics(&d);
	if (null) {
	    IMParams n;

	    memset(&n, 0, sizeof(n));
	    n.IMP_cx = MANUFACTURER_ID_GEOWORKS;
	    n.IMP_dx = IM_GWNT_INK;
	    SetMouseCombineMode(MCM_COMBINE);
	    CObjMessageP(MF_FORCE_QUEUE | MF_INSERT_AT_FRONT,
			 ConstructOptr(im.imThread, 0),
			 KMSG_META_NOTIFY_WITH_DATA_BLOCK, &n, sizeof(n),
			 NULL, 0);
	    ink.status = ICS_SKIP_UNTIL_START_SELECT;
	    ink.numStrokes = 0;
	    if (ink.inkHandle) {
		MemFree(ink.inkHandle);
		ink.inkHandle = 0;
	    }
	    PointBufferDelete(PointBufferGetCount());
	    return;
	}
    }
    GrGrabExclusive(0, ink.lockedGState);
    SetupSaveUnder();
    {
	DriverRegs dr;

	memset(&dr, 0, sizeof(dr));
	(void) ImCallPtrDriver(DR_VID_HIDEPTR, &dr);
    }
    ink.upperLeft.P_x = 0x7fff;
    PointBufferModify();
    {
	word prev = 0xffff;

	(void) PointBufferEnum(DrawInkCallback, &prev);
    }
    ink.haveCalledGestureCallback = FALSE;
    if (ink.status != ICS_SKIP_UNTIL_START_SELECT) {
	ink.status = ICS_COLLECT_AND_DRAW_UNTIL_END_SELECT;
	return;
    }
    ink.status = ICS_COLLECT_AND_DRAW_UNTIL_END_SELECT;
    if (CheckIfGesture()) {
	ink.status = ICS_SEND_CLEAR;
	CObjMessageP(MF_FORCE_QUEUE | MF_INSERT_AT_FRONT,
		     ConstructOptr(im.imThread, 0), KMSG_META_NOTIFY,
		     NULL, 0, NULL, 0);
	return;
    }
    StartTimeoutTimerAndWaitForStartSelect();
}

/* ImExitPenMode: the monitor, the timer, the window and gstate go */
static void ImExitPenMode(void)
{
    if (!ink.penMode)
	return;
    ImRemoveMonitor(&ink.monitor, MF_REMOVE_IMMEDIATE);
    if (ink.timerHan)
	TimerStop(ink.timerHan, ink.timerID);
    ink.timerHan = 0;
    ink.timerID = 0;
    DestroyInkWinAndGState();
    if (ink.inkHandle)
	MemFree(ink.inkHandle);
    ink.inkHandle = 0;
    ink.penMode = FALSE;
}

/*
 * The methods of IMClass: MSG_IM_INK_REPLY_POSITIVE, _NEGATIVE,
 * MSG_IM_EXIT_PEN_MODE, MSG_IM_REDRAW_AREA (MSG_META_INVAL_BOUNDS of
 * the pointer's root window to the UI)
 */
void ImPenMethod(void *pself, optr oself, Message m, void *params,
		 void *reply)
{
    (void) pself; (void) oself; (void) reply;
    switch (m) {
    case MSG_IM_INK_REPLY_POSITIVE:
    case MSG_IM_INK_REPLY_NEGATIVE:
	if (ink.penMode)
	    InkReplyHandler(m == MSG_IM_INK_REPLY_POSITIVE, params);
	break;
    case MSG_IM_EXIT_PEN_MODE:
	ImExitPenMode();
	break;
    case MSG_IM_REDRAW_AREA: {
	ImRedrawAreaParams p = *(const ImRedrawAreaParams *) params;

	p.IRAP_window = im.pointerWin;
	if (kernelUIHandle)
	    CObjMessageP(0, ConstructOptr(kernelUIHandle, 0),
			 KMSG_META_INVAL_BOUNDS, &p, sizeof(p), NULL, 0);
	break;
    }
    }
}
