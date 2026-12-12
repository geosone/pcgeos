/*
 * vga16Utils.c -- after vga16Utils.asm (SetVESAWin): the VESA window
 * for the modes without a linear frame buffer.
 *
 * The asm moved the window when a scan line was computed (the
 * CalcScanLine macro); the C device part asks for each byte offset it
 * touches, and the window moves (VESA function 05h, through
 * ghal_dos_int) only when the offset is outside it.  With a linear
 * frame buffer the offset is just added.
 */
#include "vga16.h"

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
