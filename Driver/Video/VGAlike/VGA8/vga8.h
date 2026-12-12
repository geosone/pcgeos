/*
 * vga8.h -- inside the VESA 256-color driver (vga8.geo): the C device
 * part beside the vga8*.asm, with the C vidcom of Driver/Video/VidCom.
 *
 * DOS16 reached the screen through the VESA windows at A000h, a bank at
 * a time.  As vga16.geo, dos32 takes the mode's linear frame buffer
 * where the BIOS offers one (VBE 2.0) and draws into it directly; else
 * the window, switched by vga8Utils.c.  A pixel is a byte, an index of
 * the palette, which is the VGA's DAC (vga8Palette.c).
 */
#ifndef VGA8_H
#define VGA8_H

#include "vidcom.h"
#include <ghal.h>

#define VGA8_MAX_WIDTH		1280
#define CUR_SIZE		16

/* the devices (vga8StringTab.asm) and their VESA modes */
typedef struct {
    const char	*VDE_name;
    word	VDE_mode;
} Vga8Device;
extern const Vga8Device vga8Devices[];
extern const word vga8NumDevices;

/* the mode set (vga8Admin.c) */
extern byte *vgaFb;			/* the linear frame buffer, or NULL */
extern dword vgaFbSize;
extern byte *vgaWin;			/* else the window (vga8Utils.c) */
extern dword vgaWinGran, vgaWinSize;
extern byte vgaWinNum;
extern word vgaWinBank;			/* 0xffff: unknown */
extern word vgaScan;			/* bytes a scan line */
extern sword vgaW, vgaH;
extern Boolean vgaOpen;

/* vga8Utils.c (SetVESAWin): the screen at byte offset off; *n: the
 * bytes from there in the window */
byte *VgaAt(dword off, dword *n);
#define VgaOffset(x, y) ((dword) (y) * vgaScan + (dword) (x))
#define VgaPixel(x, y) (VgaAt(VgaOffset(x, y), NULL))

/* vga8Utils.c: CheckSetDither and SetDither for 8 bits: an index, or a
 * 4x4 matrix of indices of the 6x6x6 cube turned by the pattern
 * position */
void Vga8Color(const VidDrawState *ds, VidColorState *c);
byte Vga8ColorAt(const VidColorState *c, sword x, sword y);

/* vga8Dither.c */
extern const byte ditherBase[256], ditherMod[256];
extern const byte ditherRed[6], ditherGreen[6], ditherBlue[6];
extern const byte ditherCutoff[16];

/* vga8Palette.c: the DAC from vidPalette (SetDevicePalette) and the
 * vidcom hook taking DR_VID_SET_PALETTE */
void SetDevicePalette(void);
Boolean Vga8Palette(DriverRegs *r, Boolean set);

/* vga8Pointer.c: after a mode set; big: the double sized pointer */
void VgaPtrReset(Boolean big);

#endif /* VGA8_H */
