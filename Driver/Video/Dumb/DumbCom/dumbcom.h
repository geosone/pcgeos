/*
 * dumbcom.h -- the monochrome part the "dumb" frame buffer drivers
 * share (CGA, MCGA, HGC, AT&T 6300, double-scan CGA: the C beside the
 * dumbcom*.asm), on the C vidcom of Driver/Video/VidCom and the GHAL
 * dos32 services.
 *
 * The screen is one bit a pixel, the leftmost pixel in the top bit of a
 * byte, its lines in banks (CGA: the odd lines 2000h after the even
 * ones; HGC and the 400-line devices: four banks of 2000h) or one after
 * the other (MCGA).  The asm drew into the video memory, reading it back
 * where a mix mode needed it.  The C part keeps the screen's bits in a
 * shadow of its own (the same bits, a line after the other) and copies
 * the bytes of a changed span to the video memory: no read of the video
 * memory, the same result.  The pointer is drawn over the screen only,
 * the shadow keeps what is under it.
 *
 * The bits are the asm's: SetResetColor and SetDither (dumbcomUtils.c)
 * make a color the pattern of GrMapColorToGrey XOR resetColor, which is
 * 1s for a white background (0s for CMM_ON_BLACK, and the other way
 * round on an inverse device): a black pixel is a 0 bit on a normal
 * device, a 1 bit on an inverse one.
 */
#ifndef DUMBCOM_H
#define DUMBCOM_H

#include "vidcom.h"
#include <ghal.h>

/* the largest screen of the drivers: HGC 720 wide, MCGA 480 high */
#define DUMB_MAX_BPL	90
#define DUMB_MAX_HEIGHT	480
#define CUR_SIZE	16

/* the device's screen, for DumbOpen */
typedef struct {
    sword	DS_width, DS_height;	/* pixels */
    word	DS_bpl;			/* SCREEN_BYTE_WIDTH */
    dword	DS_buffer;		/* SCREEN_BUFFER * 16 */
    word	DS_banks;		/* NUM_SCREEN_BANKS: 1, 2 or 4 */
    word	DS_bankOffset;		/* SCREEN_BANK_OFFSET */
    Boolean	DS_inverse;		/* the invertImage devices */
    Boolean	DS_ptrPlain;		/* the pointer not inverted with them
				   (MEGA: vgacomPointer.asm) */
} DumbScreen;

/* dumbcomUtils.c: the screen */
extern DumbScreen dumbScreen;
extern Boolean dumbOpen;
extern byte dumbShadow[DUMB_MAX_BPL * DUMB_MAX_HEIGHT];
#define DumbShadowAt(bx, y) (&dumbShadow[(dword) (y) * DUMB_MAX_BPL + (bx)])

/* map the screen after a mode set, the shadow as the mode set left the
 * screen (0s; TRUE: failed); unmap it */
Boolean DumbOpen(const DumbScreen *s);
void DumbClose(void);
/* bytes bx0 to bx1 of line y from the shadow to the video memory */
void DumbWriteBytes(sword y, word bx0, word bx1);
/* the same with the bytes given */
void DumbWriteRaw(sword y, word bx0, word bx1, const byte *b);

/* SetResetColor / SetDither: the pattern of a color, 8 lines of 8 bits
 * as they go to the screen, turned by the pattern position */
typedef struct {
    byte	DP_pattern[8];
    byte	DP_reset;		/* resetColor */
    byte	DP_set;			/* setColor */
} DumbPattern;
void DumbSetDither(const VidDrawState *ds, DumbPattern *p);
/* a color with no attributes (a bitmap's pixel), not turned */
void DumbSetDitherRGB(dword rgb, DumbPattern *p);
/* the mix of the pattern's bits m of a byte into d */
byte DumbMix(byte d, byte m, byte pat, const DumbPattern *p, MixMode mix);

/* dumbcomUtils.c: what all the drivers' admin parts share (the parts
 * of vidcomInfo.asm: VidInit, VidExit, EnumerateDevice; the BIOS) */
#define VIDEO_BIOS	0x10
#define SET_VMODE	0x00
#define GET_VMODE	0x0f
void DumbBios(ghal_dos_regs *r);
void DumbSetVMode(byte mode);
/* after the device's mode set: DumbOpen, and the video mode before
 * GEOS given back if GEOS ends without DR_EXIT (TRUE: failed) */
Boolean DumbStart(const DumbScreen *s);
word DumbEnumerate(const char *const *names, word n, const char *name);
/* the count of VidScreenOff / VidScreenOn: TRUE when the device must
 * be switched (the first off, the on that undoes the last off) */
Boolean DumbScreenCount(Boolean on);

/* dumbcomPointer.c: after a mode set */
void DumbPtrReset(void);
/* dumbcomPalette.c: the palette hook, set by DumbOpen */
Boolean DumbPalette(DriverRegs *r, Boolean set);

#endif /* DUMBCOM_H */
