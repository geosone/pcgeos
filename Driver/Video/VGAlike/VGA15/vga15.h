/*
 * vga15.h -- inside the VESA 32K-color driver (vga15.geo): the C device
 * part beside the vga15*.asm, with the C vidcom of Driver/Video/VidCom.
 *
 * The four VESA 1:5:5:5 modes 110h, 113h, 116h and 119h.  As vga16.geo:
 * DOS16 reached the screen through the VESA windows at A000h; dos32
 * takes the mode's linear frame buffer where the BIOS offers one (VBE
 * 2.0), else the window (vga15Utils.c).  The BIOS is called through
 * ghal_dos_int, the buffer or window is ghal_phys_map'ed.
 */
#ifndef VGA15_H
#define VGA15_H

#include "vidcom.h"
#include <ghal.h>

/* vga15Constant.def */
#define VGA15_MAX_WIDTH		1280
#define VGA15_MAX_HEIGHT	1024
#define CUR_SIZE		16

/* the devices (vga15StringTab.asm) and their VESA modes and sizes
 * (vga15Admin.asm: VidTestVGA15 ..., vesaWidth, vesaHeight, vesaHres,
 * vesaDtype) */
typedef struct {
    const char	*VDE_name;
    word	VDE_mode;
    word	VDE_width, VDE_height;
    word	VDE_res;		/* dpi, both ways */
    byte	VDE_dtype;		/* DisplayType */
} Vga15Device;
extern const Vga15Device vga15Devices[];
extern const word vga15NumDevices;

/* the mode set (vga15Admin.c) */
extern byte *vgaFb;			/* the linear frame buffer, or NULL */
extern dword vgaFbSize;			/* what of it is mapped */
extern byte *vgaWin;			/* else the window (vga15Utils.c) */
extern dword vgaWinGran, vgaWinSize;	/* its granularity and size */
extern byte vgaWinNum;			/* 0: window A, 1: B */
extern word vgaWinBank;			/* its position (0xffff: unknown) */
extern word vgaScan;			/* bytes a scan line */
extern sword vgaW, vgaH;		/* the screen */
extern Boolean vgaOpen;

/* vga15Utils.c (SetVESAWin): the screen at byte offset off, the window
 * moved there if needed; *n (if not NULL): the bytes from there that
 * are in the window.  Valid until the next call. */
byte *VgaAt(dword off, dword *n);

#define VgaOffset(x, y) ((dword) (y) * vgaScan + (dword) (x) * 2)
#define VgaPixel(x, y) ((uint16_t *) VgaAt(VgaOffset(x, y), NULL))

/* 0x00RRGGBB to 1:5:5:5 and back (the low bits stay 0; the top bit is
 * not a color and is left 0) */
#define VgaTo555(c) \
    ((uint16_t) ((((c) >> 9) & 0x7c00) | (((c) >> 6) & 0x03e0) | \
		 (((c) >> 3) & 0x001f)))
#define VgaFrom555(v) \
    ((dword) (((v) & 0x7c00) << 9) | (dword) (((v) & 0x03e0) << 6) | \
     (dword) (((v) & 0x001f) << 3))

/* vga15Pointer.c: after a mode set */
void VgaPtrReset(void);

#endif /* VGA15_H */
