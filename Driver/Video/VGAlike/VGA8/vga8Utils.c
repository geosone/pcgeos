/*
 * vga8Utils.c -- after vga8Utils.asm: SetVESAWin (the VESA window for
 * the modes without a linear frame buffer), SetDither and RotateDither,
 * and the CheckSetDither macro of vidcomMacro.def for 8 bits (C8).
 *
 * The asm kept one ditherMatrix and rebuilt it when the color or the
 * pattern position changed; here the caller keeps a VidColorState for
 * what it draws.  RotateDither turned the 4x4 matrix by the window's
 * pattern position (W_pattPos and 0303h); Vga8ColorAt looks the pixel
 * up with that offset instead, which picks the same entry.
 */
#include "vga8.h"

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

/*
 * CheckSetDither (C8): the attributes' index unless they ask for
 * dithering (CMT_DITHER), the mix mode takes the source and the index
 * is not wanted (AO_USE_INDEX); then SetDither: each component's step
 * of the cube (ditherBase) and, by its remainder (ditherMod) against
 * the 16 cutoffs, a step more in some of the pixels.
 */
void Vga8Color(const VidDrawState *ds, VidColorState *c)
{
    byte r, g, b, base, mr, mg, mb, i, v;

    c->VCS_dither = FALSE;
    if (ds->VDS_index == VID_NO_INDEX) {
	c->VCS_index = VidMapRGB(ds->VDS_color, 255);
	return;
    }
    c->VCS_index = (byte) ds->VDS_index;
    if (!(ds->VDS_map & CMM_MAP_TYPE) || !(ds->VDS_mix & 1) ||
	(ds->VDS_flags & AO_USE_INDEX))
	return;
    c->VCS_dither = TRUE;
    r = (byte) (ds->VDS_color >> 16);
    g = (byte) (ds->VDS_color >> 8);
    b = (byte) ds->VDS_color;
    base = (byte) (ditherBlue[ditherBase[b]] + ditherRed[ditherBase[r]] +
		   ditherGreen[ditherBase[g]]);
    mr = ditherMod[r];
    mg = ditherMod[g];
    mb = ditherMod[b];
    for (i = 0; i < 16; i++) {
	v = base;
	if (ditherCutoff[i] < mb)
	    v = (byte) (v + 1);
	if (ditherCutoff[i] < mg)
	    v = (byte) (v + 6);
	if (ditherCutoff[i] < mr)
	    v = (byte) (v + 36);
	c->VCS_matrix[i] = v;
    }
    c->VCS_rotX = (byte) (ds->VDS_pattPos & 3);
    c->VCS_rotY = (byte) ((ds->VDS_pattPos >> 8) & 3);
}

/* RotateX moved each line's bytes right by the x position, RotateY the
 * lines down by the y position */
byte Vga8ColorAt(const VidColorState *c, sword x, sword y)
{
    if (!c->VCS_dither)
	return c->VCS_index;
    return c->VCS_matrix[((y - c->VCS_rotY) & 3) * 4 + ((x - c->VCS_rotX) & 3)];
}
