/*
 * vga24.h -- inside the VESA TrueColor driver (vga24.geo): the C device
 * part beside the vga24*.asm, with the C vidcom of Driver/Video/VidCom.
 *
 * The four VESA 8:8:8 modes 112h, 115h, 118h and 11Bh, three bytes a
 * pixel or four (blue, green, red, unused: pixelBytes of the asm, from
 * the mode's bits a pixel).  As vga16.geo: DOS16 reached the screen
 * through the VESA windows at A000h; dos32 takes the mode's linear frame
 * buffer where the BIOS offers one (VBE 2.0), else the window
 * (vga24Utils.c), where a pixel of three bytes may cross the window's
 * end (pixelRestBytes of the asm).  The BIOS is called through
 * ghal_dos_int, the buffer or window is ghal_phys_map'ed.
 */
#ifndef VGA24_H
#define VGA24_H

#include "vidcom.h"
#include <ghal.h>

/* vga24Constant.def */
#define VGA24_MAX_WIDTH		1280
#define VGA24_MAX_HEIGHT	1024
#define CUR_SIZE		16

/* the devices (vga24StringTab.asm) and their VESA modes and sizes
 * (vga24Admin.asm: VidTestVGA24 ..., vesaWidth, vesaHeight, vesaHres,
 * vesaDtype) */
typedef struct {
    const char	*VDE_name;
    word	VDE_mode;
    word	VDE_width, VDE_height;
    word	VDE_res;		/* dpi, both ways */
    byte	VDE_dtype;		/* DisplayType */
} Vga24Device;
extern const Vga24Device vga24Devices[];
extern const word vga24NumDevices;

/* the mode set (vga24Admin.c) */
extern byte *vgaFb;			/* the linear frame buffer, or NULL */
extern dword vgaFbSize;			/* what of it is mapped */
extern byte vgaPixBytes;		/* 3 or 4 */
extern byte *vgaWin;			/* else the window (vga24Utils.c) */
extern dword vgaWinGran, vgaWinSize;	/* its granularity and size */
extern byte vgaWinNum;			/* 0: window A, 1: B */
extern word vgaWinBank;			/* its position (0xffff: unknown) */
extern word vgaScan;			/* bytes a scan line */
extern sword vgaW, vgaH;		/* the screen */
extern Boolean vgaOpen;

/* vga24Utils.c (SetVESAWin): the screen at byte offset off, the window
 * moved there if needed; *n (if not NULL): the bytes from there that
 * are in the window.  Valid until the next call. */
byte *VgaAt(dword off, dword *n);

#define VgaOffset(x, y) \
    ((dword) (y) * vgaScan + (dword) (x) * vgaPixBytes)

/* vga24Utils.c: a pixel as 0x00RRGGBB, read and written, across the
 * window's end where it must be */
dword VgaGet(sword x, sword y);
void VgaPut(sword x, sword y, dword c);

/* vga24Pointer.c: after a mode set */
void VgaPtrReset(void);

#endif /* VGA24_H */
