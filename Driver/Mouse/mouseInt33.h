/*
 * mouseInt33.h -- the DOS mouse driver (INT 33h) for the C mouse drivers
 * that sit on it (GenMouse, ctm, ctmabs).  dos32 only.
 *
 * The asm called int 51 (33h) itself and handed the DOS driver a far
 * routine of its own as the event handler (function 000Ch).  A 32-bit
 * driver cannot be called from real mode directly: the handler is a
 * real-mode callback of the GHAL (ghal_dos_callback_alloc) that runs the
 * driver's C handler.  Should GEOS end without DR_EXIT, a ghal_cleanup
 * function resets the DOS driver, so that it does not call into the
 * freed callback afterwards.
 */
#ifndef MOUSEINT33_H
#define MOUSEINT33_H

#include "mouseCommon.h"

/* MouseFuncs of the asm (the INT 33h functions) */
#define MF_RESET		0x00
#define MF_SET_X_LIMITS		0x07
#define MF_SET_Y_LIMITS		0x08
#define MF_READ_MOTION		0x0b
#define MF_DEFINE_EVENT_HANDLER	0x0c

/* MouseEvents: the event mask of the handler */
#define ME_MOTION		0x01
#define ME_LEFT_PRESS		0x02
#define ME_LEFT_RELEASE		0x04
#define ME_RIGHT_PRESS		0x08
#define ME_RIGHT_RELEASE	0x10
#define ME_MIDDLE_PRESS		0x20
#define ME_MIDDLE_RELEASE	0x40

/* GEN_MOUSE_MAGIC: the delta that tells the monitor to read the motion */
#define GEN_MOUSE_MAGIC		0xadeb

/* int 33h with ax and *bx, *cx, *dx (NULL: 0) in, the same out; ax out */
word MouseInt33(word ax, word *bx, word *cx, word *dx);

/*
 * MouseReset of the asm: the DOS driver reset (function 0) inside the
 * default video driver's exclusive, as some DOS drivers touch the video
 * card; what the exclusive held up is invalidated, unless checkSuspend
 * and the driver is suspending.  buttons: the default number in (the
 * early Logitech drivers kept bx), the DOS driver's out.  Returns ax:
 * nonzero if the DOS driver is there.
 */
word MouseInt33Reset(word *buttons, Boolean checkSuspend);

/*
 * The handler of the DOS driver's events: the event mask (MouseEvents),
 * bx (the buttons <M,R,L>, 1 = down; CuteMouse: bh the wheel), and the
 * position.  It runs as an interrupt handler.
 */
typedef void MouseInt33Handler(word events, word bx, word x, word y);

/* function 000Ch with the event mask; FALSE if done */
Boolean MouseInt33SetHandler(word mask, MouseInt33Handler *handler);
/* after the reset of DR_EXIT (which took the handler out of the DOS
 * driver): the callback freed */
void MouseInt33FreeHandler(void);

/* the buttons of the handler as MouseButtonBits (<L,M,R>, 0 = down) */
byte MouseInt33Buttons(word bx);

#endif /* MOUSEINT33_H */
