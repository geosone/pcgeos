/***********************************************************************
 *
 *	Copyright (c) GeoWorks 1989 -- All Rights Reserved
 *
 * PROJECT:	PC GEOS
 * FILE:	im.h
 *
 * DESCRIPTION:
 *	C form of Include/Internal/im.def: the messages of the input
 *	manager, its monitor chain and its routines (Library/Kernel/IM).
 *
 *	IMClass is a subclass of ProcessClass (first message 8192), so
 *	its messages start at 8704 (goc and Esp give a subclass 512).
 *	Port32: the parameters of these register messages are the
 *	structures below (Port32/ABI.md section 5).
 *
 ***********************************************************************/
#ifndef __IM_H
#define __IM_H

#include <geos.h>
#include <graphics.h>

#define IM_FIRST_MESSAGE	8704
#define MSG_IM_BUTTON_CHANGE	(IM_FIRST_MESSAGE + 0)
#define MSG_IM_PTR_CHANGE	(IM_FIRST_MESSAGE + 1)
#define MSG_IM_PRESSURE_CHANGE	(IM_FIRST_MESSAGE + 2)
#define MSG_IM_DIRECTION_CHANGE	(IM_FIRST_MESSAGE + 3)
#define MSG_IM_KBD_SCAN		(IM_FIRST_MESSAGE + 4)
/* the screen saver (imScreenSaver.c) */
#define MSG_IM_ENABLE_SCREEN_SAVER	(IM_FIRST_MESSAGE + 7)
#define MSG_IM_DISABLE_SCREEN_SAVER	(IM_FIRST_MESSAGE + 8)
#define MSG_IM_INSTALL_SCREEN_SAVER	(IM_FIRST_MESSAGE + 9)
#define MSG_IM_REMOVE_SCREEN_SAVER	(IM_FIRST_MESSAGE + 10)
#define MSG_IM_GET_SCREEN_SAVER_DELAY	(IM_FIRST_MESSAGE + 11)
#define MSG_IM_SET_SCREEN_SAVER_DELAY	(IM_FIRST_MESSAGE + 12)
#define MSG_IM_SCREEN_SAVER_COUNTDOWN	(IM_FIRST_MESSAGE + 13)
#define MSG_IM_SCREEN_SAVER_COUNTDOWN_REACHED_ZERO (IM_FIRST_MESSAGE + 14)
#define MSG_IM_ACTIVATE_SCREEN_SAVER	(IM_FIRST_MESSAGE + 15)
#define MSG_IM_DEACTIVATE_SCREEN_SAVER	(IM_FIRST_MESSAGE + 16)

/*
 * MSG_IM_INSTALL_SCREEN_SAVER, MSG_IM_REMOVE_SCREEN_SAVER: the object
 * (DOS16 cx:dx), the message sent to it when the screen is to be blanked
 * (si) and when it is to come back (bp); REMOVE only reads the object.
 * MSG_IM_SET_SCREEN_SAVER_DELAY: a word, the minutes (cx);
 * MSG_IM_GET_SCREEN_SAVER_DELAY returns them as a word (ax).
 */
typedef struct {
    optr	IMSSP_od;
    Message	IMSSP_beginMsg;
    Message	IMSSP_endMsg;
} IMScreenSaverParams;
#define MSG_IM_MOUSE_WHEEL_VERTICAL (IM_FIRST_MESSAGE + 23)

/* MSG_META_KBD_CHAR (MetaInputMessages, inputC.goh), which the
 * keyboard driver returns from DR_KBD_XLATE_SCAN; for C code that is
 * not goc (ctest kernel.obj checks it against goc) */
#define IM_META_KBD_CHAR	119
/* the other MetaInputMessages the input manager sends (checked the
 * same way) */
#define IM_META_MOUSE_BUTTON	117
#define IM_META_MOUSE_PTR	118
#define IM_META_MOUSE_DRAG	123
#define IM_META_MOUSE_WHEEL_VERTICAL 124
#define IM_META_LEAVE_CONSTRAIN	22

/*
 * The output gets cx, dx, bp as three words, except for
 * MSG_META_MOUSE_WHEEL_VERTICAL: its prototype (inputC.goh) returns
 * MouseReturnParams, so goc's parameters start with the pointer to them
 * (NULL from the input manager).
 */
typedef struct {
    void	*IWP_retVal;
    word	IWP_xPosition;
    word	IWP_yPosition;
    word	IWP_inputState;
} ImWheelParams;

/*
 * MSG_IM_KBD_SCAN: cx = scan code (high byte the extension, 0xe0 or
 * 0xe1, low byte the code with 0x80 on a release), dx, bp = 0,
 * si = driver handle (0); laid out as IMParams
 */
typedef struct {
    word	IMKS_scanCode;
    word	IMKS_dx;
    word	IMKS_bp;
    Handle	IMKS_driver;
} IMKbdScanParams;

/*
 * The parameters of every input message, to the input manager and from
 * it to the output (MSG_META_KBD_CHAR, MSG_META_MOUSE_*): the registers
 * cx, dx, bp of DOS16, then si (the driver or window handle), which
 * goc's messages leave out.
 */
typedef struct {
    word	IMP_cx;
    word	IMP_dx;
    word	IMP_bp;
    Handle	IMP_si;
} IMParams;

/* MSG_IM_PTR_CHANGE: bp is PtrInfo */
#define PI_absX		0x8000		/* x is absolute */
#define PI_absY		0x4000		/* y is absolute */
#define PI_time		0x3fff		/* low 14 bits of the tick count */

/* MSG_META_LEAVE_CONSTRAIN: cx, the edges the pointer tried to leave
 * (metaC.goh) */
#ifndef PTR_LEAVE_LEFT
#define PTR_LEAVE_LEFT		0x01
#define PTR_LEAVE_TOP		0x02
#define PTR_LEAVE_RIGHT		0x04
#define PTR_LEAVE_BOTTOM	0x08
#endif

/* the levels of the monitor chain */
#define ML_DRIVER	20		/* extra processing by drivers */
#define ML_COMBINE	40		/* input combination */
#define ML_PTR_PERTURB	60		/* pointer perturbations */
#define ML_INK		80		/* ink capture */
#define ML_OUTPUT	100		/* final output */

/* MonitorFlags */
#define MF_REMOVE_WHEN_EMPTY	0x80
#define MF_REMOVE_IMMEDIATE	0x40
#define MF_IN_MONITOR		0x04
#define MF_MORE_TO_DO		0x02
#define MF_DATA			0x01

/*
 * An event in the monitor chain: the message (0 when the chain asks a
 * monitor that said MF_MORE_TO_DO for its next event) and the registers.
 */
typedef struct {
    Message	IE_message;
    word	IE_cx;
    word	IE_dx;
    word	IE_bp;
    Handle	IE_si;
} ImEvent;

/*
 * A monitor: its routine gets each event of its level and returns
 * MonitorFlags (MF_DATA: *ev is passed on; MF_MORE_TO_DO: call again for
 * more).  The structure belongs to the caller of ImAddMonitor and must
 * stay until ImRemoveMonitor.
 */
typedef struct _Monitor Monitor;
typedef byte ImMonitorRoutine(Monitor *mon, ImEvent *ev);
struct _Monitor {
    ImMonitorRoutine	*M_monRoutine;
    sbyte		M_priority;
    byte		M_flags;
    Monitor		*M_prevMonitor;
    Monitor		*M_nextMonitor;
    SemaphoreHandle	M_semMonitor;	/* ImRemoveMonitor waits on it */
};

/* add a monitor at a level; returns the input manager's thread */
extern ThreadHandle ImAddMonitor(Monitor *mon, byte level,
				 ImMonitorRoutine *routine);
/* remove it (MF_REMOVE_IMMEDIATE or MF_REMOVE_WHEN_EMPTY); never from
 * inside a monitor */
extern void ImRemoveMonitor(Monitor *mon, byte flags);
extern ThreadHandle ImInfoInputProcess(void);
/* the output of the input manager (the UI's flow object): TRUE if it was
 * free */
extern Boolean ImGrabInput(optr od);
extern void ImReleaseInput(optr od);
extern void ImSetDoubleClick(word time, word distance);
extern void ImInfoDoubleClick(word *time, word *distance);
/* the pointer position on the screen (no window: no transformation) */
extern void ImGetMousePos(sword *x, sword *y);
/* the buttons down (ButtonInfo B*_DOWN) */
extern byte ImGetButtonState(void);
extern void ImPtrJump(sword x, sword y);
extern void ImForcePtrMethod(void);
/* keep the pointer in a rectangle; buttons 0: always, else only while
 * one of these ButtonInfo bits is down; LEAVE_CONSTRAIN goes to od */
extern void ImConstrainMouse(sword left, sword top, sword right,
			     sword bottom, byte buttons, optr od);
extern void ImUnconstrainMouse(void);
/* Port32: the limits of the pointer without a root window
 * (ImSetPtrWin sets them from its bounds) */
extern void ImSetScreenLimits(sword left, sword top, sword right,
			      sword bottom);
/* the root window the pointer is on and where on it: the pointer's
 * limits are its bounds, its video driver draws the pointer (driver:
 * that driver's handle, 0 if it has none, as ImGetPtrWin gives it back) */
extern void ImSetPtrWin(GeodeHandle driver, WindowHandle root, sword x,
			sword y);
/* the pointer's root window and the handle of its video driver */
extern WindowHandle ImGetPtrWin(GeodeHandle *driver);
/* the pointer image of a level (PtrImageLevel, win.h): an optr to a
 * PointerDef chunk, or 0 for none (ConstructOptr(0, PIV_UPDATE) loads
 * the current one again); the first level with an image is shown, the
 * video driver's default if none */
extern void ImSetPtrImage(word level, optr ptrDef);
/* ImSetPtrFlags: set, then clear PtrFlags; returns the old ones */
typedef ByteFlags PtrFlags;
#define PF_DISEMBODIED_PTR			0x80
#define PF_HIDE_PTR_IF_NOT_OF_ALWAYS_SHOW_TYPE	0x40
extern PtrFlags ImSetPtrFlags(PtrFlags set, PtrFlags clear);
extern PtrFlags ImGetPtrFlags(void);
/* ImBumpMouse: msg to the output (cx, dx the bump), then the pointer
 * moved by xBump, yBump at once; for the UI's flow object */
extern void ImBumpMouse(Message msg, sword xBump, sword yBump);

/* the move/resize xor: XorFlags (SMRP_boxFlags) */
typedef WordFlags XorFlags;
#define XF_RESIZE_LEFT		0x8000
#define XF_RESIZE_TOP		0x4000
#define XF_RESIZE_RIGHT		0x2000
#define XF_RESIZE_BOTTOM	0x1000
#define XF_FLIP_HORIZONTAL	0x0800	/* not supported */
#define XF_FLIP_VERTICAL	0x0400	/* not supported */
#define XF_END_MATCH_ACTION	0x0200
#define XF_PTR_OFF_LEFT		0x0100
#define XF_PTR_OFF_RIGHT	0x0080
#define XF_PTR_OFF_TOP		0x0040
#define XF_PTR_OFF_BOTTOM	0x0020
#define XF_RESIZE_PENDING	0x0010
#define XF_NO_END_MATCH_ACTION	0x0008
#define XOR_RESIZE_ALL	(XF_RESIZE_LEFT | XF_RESIZE_TOP | XF_RESIZE_RIGHT | \
			 XF_RESIZE_BOTTOM)

/*
 * ImStartMoveResize: DOS16 passed the rectangle, window and flags in
 * registers and the rest on the stack.  The bounds are in the window's
 * document coordinates, or relative to the pointer for the edges with
 * XF_PTR_OFF_*.  The release flags end the xor: with XF_END_MATCH_ACTION
 * a button action (BI_PRESS, BI_DOUBLE_PRESS, BI_BUTTON), else a state
 * of the buttons (BI_B*_DOWN).  The minimum and maximum sizes count for
 * a resize only; a maximum <= 0 or a minimum < 0 is none.  Returns TRUE
 * if nothing was done, as an xor is going already.
 */
typedef struct {
    Rectangle		SMRP_bounds;
    WindowHandle	SMRP_win;
    XorFlags		SMRP_boxFlags;
    word		SMRP_releaseFlags;
    MemHandle		SMRP_regionHandle;	/* the region definition */
    word		SMRP_regionOffset;
    sword		SMRP_xPos, SMRP_yPos;	/* the pointer, document */
    sword		SMRP_maxWidth, SMRP_maxHeight;
    sword		SMRP_minWidth, SMRP_minHeight;
} StartMoveResizeParams;
extern Boolean ImStartMoveResize(const StartMoveResizeParams *params);
extern void ImStopMoveResize(void);
#define MSG_IM_STOP_XOR		(IM_FIRST_MESSAGE + 5)
#define MSG_IM_START_XOR	(IM_FIRST_MESSAGE + 21)
/*
 * Pen mode (imPen.c).  ImStartPenMode adds the ink monitor (TRUE if it
 * could not); ImEndPenMode takes it away again.  ImInkReply answers
 * the press the UI was asked about: ink or not, the gstate to draw the
 * ink through (0: anywhere on the screen; the input manager destroys
 * it), the brush (width high byte, height low byte; 0: the default)
 * and a gesture callback (NULL: none), which gets the points, their
 * number and the number of strokes (GCF_FIRST_CALL in it the first
 * time) and returns how many of the points are a gesture.
 */
typedef Boolean ImGestureCallback(Point *points, word numPoints,
				  word numStrokes);
extern Boolean ImStartPenMode(void);
extern void ImEndPenMode(void);
extern void ImInkReply(Boolean isInk, GStateHandle gstate, word brushSize,
		       ImGestureCallback *callback);
#define MSG_IM_EXIT_PEN_MODE		(IM_FIRST_MESSAGE + 6)
#define MSG_IM_INK_REPLY_NEGATIVE	(IM_FIRST_MESSAGE + 17)
#define MSG_IM_INK_REPLY_POSITIVE	(IM_FIRST_MESSAGE + 18)
#define MSG_IM_INK_TIMEOUT		(IM_FIRST_MESSAGE + 19)
#define MSG_IM_REDRAW_AREA		(IM_FIRST_MESSAGE + 20)
/* MSG_IM_INK_REPLY_*: DOS16 bp, bx, cx:dx */
typedef struct {
    GStateHandle	IIRP_gstate;
    word		IIRP_brushSize;
    ImGestureCallback	*IIRP_callback;
} ImInkReplyParams;
/*
 * MSG_IM_REDRAW_AREA: the bounds (DOS16 on the stack); it sends
 * MSG_META_INVAL_BOUNDS to the UI with the same structure, the window
 * the root window of the pointer (DOS16 cx)
 */
typedef struct {
    Rectangle		IRAP_bounds;
    WindowHandle	IRAP_window;
} ImRedrawAreaParams;

/*
 *	HardIconBarFunction is passed with MSG_META_NOTIFY with
 *	GWNT_HARD_ICON_BAR_FUNCTION (im.def)
 */
typedef enum {
    HIBF_TOGGLE_EXPRESS_MENU,
    HIBF_TOGGLE_MENU_BAR,
    HIBF_DISPLAY_FLOATING_KEYBOARD,
    HIBF_DISPLAY_HELP,
    HIBF_ROTATE_DISPLAY,
    HIBF_POWER_ON_OFF,
    HIBF_UP_ARROW,
    HIBF_DOWN_ARROW
} HardIconBarFunction;

#endif /* __IM_H */
