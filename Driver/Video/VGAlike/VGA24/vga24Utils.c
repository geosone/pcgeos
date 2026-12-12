/*
 * vga24Utils.c -- after vga24Utils.asm (SetVESAWin): the VESA window
 * for the modes without a linear frame buffer.
 *
 * The asm moved the window when a scan line was computed (the
 * CalcScanLine macro); the C device part asks for each byte offset it
 * touches, and the window moves (VESA function 05h, through
 * ghal_dos_int) only when the offset is outside it.  With a linear
 * frame buffer the offset is just added.  VgaGet and VgaPut read and
 * write a pixel of three bytes, a byte at a time where it crosses the
 * window's end (the asm's pixelRestBytes).
 */
#include "vga24.h"

byte *vgaWin;
dword vgaWinGran, vgaWinSize;
byte vgaWinNum;
word vgaWinBank = 0xffff;

#define VESA_WINDOW_CONTROL	0x4f05

byte *VgaAt(dword off, dword *n)
{
    dword start;
    word bank;
    ghal_dos_regs r;

    if (vgaFb) {
	if (n)
	    *n = off < vgaFbSize ? vgaFbSize - off : 0;
	return vgaFb + off;
    }
    bank = (word) (off / vgaWinGran);
    start = (dword) bank * vgaWinGran;
    if (bank != vgaWinBank) {
	memset(&r, 0, sizeof(r));
	r.eax = VESA_WINDOW_CONTROL;
	r.ebx = vgaWinNum;		/* bh 0: set */
	r.edx = bank;
	ghal_dos_int(0x10, &r);
	vgaWinBank = bank;
    }
    if (n)
	*n = vgaWinSize - (off - start);
    return vgaWin + (off - start);
}

/* a pixel's bytes: blue, green, red (and an unused fourth); where the
 * window ends inside it, a byte at a time (pixelRestBytes) */
dword VgaGet(sword x, sword y)
{
    dword off = VgaOffset(x, y), n;
    byte *p = VgaAt(off, &n), b[3];
    word i;

    if (n >= 3)
	return (dword) p[0] | (dword) p[1] << 8 | (dword) p[2] << 16;
    for (i = 0; i < 3; i++)
	b[i] = *VgaAt(off + i, NULL);
    return (dword) b[0] | (dword) b[1] << 8 | (dword) b[2] << 16;
}

void VgaPut(sword x, sword y, dword c)
{
    dword off = VgaOffset(x, y), n;
    byte *p = VgaAt(off, &n);
    word i;

    if (n >= 3) {
	p[0] = (byte) c;
	p[1] = (byte) (c >> 8);
	p[2] = (byte) (c >> 16);
	return;
    }
    for (i = 0; i < 3; i++)
	*VgaAt(off + i, NULL) = (byte) (c >> (8 * i));
}
