/*
 * mousePS2Bios.h -- the PS/2 mouse services of the PC BIOS (int 15h,
 * ah = c2h), on the keyboard controller, for the PS/2 mouse drivers of
 * dos32 (PS2/ps2.c, imps2/imps2.c).
 *
 * DOS16's ps2.asm and imps2.asm left the mouse to the BIOS: its int 15h
 * functions set the mouse up, and its IRQ 12 handler called the driver's
 * far routine (MOUSE_SET_HANDLER) with each packet.  A 32-bit driver
 * cannot be called by the real-mode BIOS, so mousePS2Bios.c does what
 * the BIOS did: the commands go to the mouse through the 8042 (ports 60h
 * and 64h, command d4h), and IRQ 12 (GHAL_IRQ_HW(12)) is taken here, the
 * packets put together and handed to the driver's handler.  The function
 * numbers and MouseStatus values are those of the asm.  No asm of its
 * own (glue).
 */
#ifndef MOUSEPS2BIOS_H
#define MOUSEPS2BIOS_H

#include <geos.h>

/* the functions (ax of int 15h); bh in, bh (and bl) out */
#define MOUSE_ENABLE_DISABLE	0xc200	/* bh 0 disable, 1 enable */
#define MOUSE_DISABLE		0
#define MOUSE_ENABLE		1
#define MOUSE_RESET		0xc201	/* -> bh device ID */
#define MAX_NUM_RESETS		3	/* times we send MOUSE_RESET */
#define MOUSE_SET_RATE		0xc202	/* bh MOUSE_RATE_* */
#define MOUSE_RATE_10		0
#define MOUSE_RATE_20		1
#define MOUSE_RATE_40		2
#define MOUSE_RATE_60		3
#define MOUSE_RATE_80		4
#define MOUSE_RATE_100		5
#define MOUSE_RATE_200		6
#define MOUSE_SET_RESOLUTION	0xc203	/* bh MOUSE_RES_* */
#define MOUSE_RES_1_PER_MM	0
#define MOUSE_RES_2_PER_MM	1
#define MOUSE_RES_4_PER_MM	2
#define MOUSE_RES_8_PER_MM	3
#define MOUSE_GET_TYPE		0xc204	/* -> bh device ID */
#define MOUSE_ONE_WHEEL		3	/* the ID of an IntelliMouse */
#define MOUSE_INIT		0xc205	/* bh bytes per packet (1-8) */
#define MOUSE_EXTENDED_CMD	0xc206	/* bh MOUSE_EXTC_* */
#define MOUSE_EXTC_STATUS	0	/* -> bl, cl, dl the status bytes */
#define MOUSE_EXTC_SINGLE_SCALE	1
#define MOUSE_EXTC_DOUBLE_SCALE	2

/* MouseStatus: what the functions return (ah) */
#define MS_SUCCESSFUL		0
#define MS_INVALID_FUNC		1
#define MS_INVALID_INPUT	2
#define MS_INTERFACE_ERROR	3
#define MS_NEED_TO_RESEND	4
#define MS_NO_HANDLER_INSTALLED	5

/* MDHStatus: the first byte of a packet */
#define MDHS_Y_OVERFLOW		0x80
#define MDHS_X_OVERFLOW		0x40
#define MDHS_Y_NEGATIVE		0x20
#define MDHS_X_NEGATIVE		0x10
#define MDHS_MUST_BE_ONE	0x08
#define MDHS_MIDDLE_DOWN	0x04
#define MDHS_RIGHT_DOWN		0x02
#define MDHS_LEFT_DOWN		0x01

/*
 * The handler (MOUSE_SET_HANDLER): a packet, as the BIOS passed it on
 * the stack: its status byte, the deltas as the mouse sent them (y up),
 * and the fourth byte (the wheel) of a 4-byte packet, else 0.  Called
 * in the interrupt (inside ghal_crit).
 */
typedef void MouseBiosHandler(byte status, sbyte deltaX, sbyte deltaY,
			      sbyte deltaZ);

/* int 15h ax: bh in and out, bl/cl/dl out (MOUSE_EXTC_STATUS, the
 * reset's aah) where not NULL; returns the MouseStatus (carry if not
 * MS_SUCCESSFUL) */
byte MouseBios(word ax, byte *bh, byte *bl, byte *cl, byte *dl);
/* MOUSE_SET_HANDLER (es:bx); NULL: none */
void MouseBiosSetHandler(MouseBiosHandler *h);
/* BIOS_EQUIPMENT has EC_POINTER: the BIOS found a mouse in the port */
Boolean MouseBiosHasPointer(void);

#endif /* MOUSEPS2BIOS_H */
