/*
 * vgacom.h -- the planar 16-color part the VGA and SuperVGA drivers
 * share (the C beside vgacom*.asm), on the C vidcom of Driver/Video/
 * VidCom and the GHAL dos32 services.
 *
 * The screen is the VGA's four bit planes at A0000h, one bit a pixel in
 * each, the leftmost pixel in the top bit of a byte.  The asm drew
 * through the VGA's latches and write modes, reading the screen back
 * where a mix mode needed it.  The C part keeps the pixels' indices in a
 * shadow of its own (a byte a pixel) and writes the bytes of a changed
 * span to the four planes, a plane at a time (map mask, write mode 0,
 * all bits): no read of the video memory, the same result.  The pointer
 * is drawn over the screen only, the shadow keeps what is under it.
 */
#ifndef VGACOM_H
#define VGACOM_H

#include "vidcom.h"
#include <ghal.h>

/* the largest screen of the drivers (SVGA: 800x600) */
#define VGA_MAX_WIDTH	800
#define VGA_MAX_HEIGHT	600
#define CUR_SIZE	16

/* vgacomConstant.def */
#define GR_CONTROL	0x3ce
#define GR_SEQUENCER	0x3c4
#define SETRESET	0x00
#define EN_SETRESET	0x01
#define DATA_ROT	0x03
#define READ_MAP	0x04
#define WR_MODE		0x05
#define BITMASK		0x08
#define MAP_MASK	0x02
#define SCREEN_SEG	0xa000

/* the screen (vgacomUtils.c) */
extern byte *vgaScreen;			/* the 64K at A0000h */
extern sword vgaW, vgaH;
extern word vgaBpl;			/* bytes a line of a plane */
extern Boolean vgaOpen;
extern byte vgaShadow[VGA_MAX_WIDTH * VGA_MAX_HEIGHT];

#define VgaShadowAt(x, y) (&vgaShadow[(dword) (y) * VGA_MAX_WIDTH + (x)])

/* vgacomUtils.c: map the screen and set the registers after a mode set
 * (TRUE: failed), unmap it */
Boolean VgaOpen(sword w, sword h);
void VgaClose(void);
/* bytes bx0 to bx1 of line y from the shadow to the four planes */
void VgaWriteBytes(sword y, word bx0, word bx1);
/* the same with the pixels given (8 a byte, from bx0 * 8) */
void VgaWritePixels(sword y, word bx0, word bx1, const byte *pix);

/* vgacomPointer.c: after a mode set */
void VgaPtrReset(void);

#endif /* VGACOM_H */
