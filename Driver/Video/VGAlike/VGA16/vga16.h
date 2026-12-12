/*
 * vga16.h -- inside the VESA 64K-color driver (vga16.geo): the C device
 * part beside the vga16*.asm, with the C vidcom of Driver/Video/VidCom.
 *
 * DOS16 reached the screen through the VESA windows at A000h, a bank at
 * a time.  dos32 takes the mode's linear frame buffer where the BIOS
 * offers one (VBE 2.0) and draws into it directly (GHAL-Concept.md
 * section 5); else, as DOS16, the window (VBE 1.2 BIOSes like the S3
 * ViRGE's), switched by vga16Utils.c.  The BIOS is called through
 * ghal_dos_int, the buffer or window is ghal_phys_map'ed.
 */
#ifndef VGA16_H
#define VGA16_H

#include "vidcom.h"
#include <ghal.h>

/* vga16Constant.def */
#define VGA16_MAX_WIDTH		2040
#define VGA16_MAX_HEIGHT	1536
#define CUR_SIZE		16

/* the devices (vga16StringTab.asm), their sizes (vga16Admin.asm) */
typedef struct {
    const char	*VDE_name;
    word	VDE_width, VDE_height;	/* 0: the DPI devices (host only) */
} Vga16Device;
extern const Vga16Device vga16Devices[];
extern const word vga16NumDevices;

/* the mode set (vga16Admin.c) */
extern byte *vgaFb;			/* the linear frame buffer, or NULL */
extern dword vgaFbSize;			/* what of it is mapped */
extern byte *vgaWin;			/* else the window (vga16Utils.c) */
extern dword vgaWinGran, vgaWinSize;	/* its granularity and size */
extern byte vgaWinNum;			/* 0: window A, 1: B */
extern word vgaWinBank;			/* its position (0xffff: unknown) */
extern word vgaScan;			/* bytes a scan line */
extern sword vgaW, vgaH;		/* the screen */
extern Boolean vgaOpen;

/* vga16Utils.c (SetVESAWin): the screen at byte offset off, the window
 * moved there if needed; *n (if not NULL): the bytes from there that
 * are in the window.  Valid until the next call. */
byte *VgaAt(dword off, dword *n);

#define VgaOffset(x, y) ((dword) (y) * vgaScan + (dword) (x) * 2)
#define VgaPixel(x, y) ((uint16_t *) VgaAt(VgaOffset(x, y), NULL))

/* 0x00RRGGBB to 5:6:5 and back (the asm's CLR24GetPixel: the low bits
 * stay 0) */
#define VgaTo565(c) \
    ((uint16_t) ((((c) >> 8) & 0xf800) | (((c) >> 5) & 0x07e0) | \
		 (((c) >> 3) & 0x001f)))
#define VgaFrom565(v) \
    ((dword) (((v) & 0xf800) << 8) | (dword) (((v) & 0x07e0) << 5) | \
     (dword) (((v) & 0x001f) << 3))

/* vga16Pointer.c: after a mode set; big: the double sized pointer */
void VgaPtrReset(Boolean big);

#endif /* VGA16_H */
