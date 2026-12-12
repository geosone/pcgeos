/*
 * vga8Palette.c -- after vga8Palette.asm: SetDevicePalette, the VGA's
 * 256 DAC registers from the palette (vidcomPalette.c's vidPalette, the
 * asm's currentPalette), each component of 8 bits to the DAC's 6, set
 * with the BIOS (int 10h, 1012h) through a DOS buffer.
 *
 * The C vidcom keeps the palette; DR_VID_SET_PALETTE reaches the device
 * through its vidDevPalette hook (Vga8Palette), which the asm's
 * VidSetPalette did by calling SetDevicePalette.
 */
#include "vga8.h"

#define VIDEO_BIOS	0x10
#define SET_DACREGS	0x1012

void SetDevicePalette(void)
{
    ghal_dos_mem m;
    ghal_dos_regs r;
    byte *p;
    word i;

    if (ghal_dos_mem_alloc(256 * 3, 0, &m) != GHAL_OK)
	return;				/* nomem */
    p = m.ptr;
    for (i = 0; i < 256; i++) {
	*p++ = (byte) (vidPalette[i].RGB_red >> 2);
	*p++ = (byte) (vidPalette[i].RGB_green >> 2);
	*p++ = (byte) (vidPalette[i].RGB_blue >> 2);
    }
    memset(&r, 0, sizeof(r));
    r.eax = SET_DACREGS;
    r.ebx = 0;
    r.ecx = 256;
    r.es = m.segment;
    r.edx = 0;
    ghal_dos_int(VIDEO_BIOS, &r);
    ghal_dos_mem_free(&m);
}

/* VidSetPalette: the entries into the palette, then the DAC */
Boolean Vga8Palette(DriverRegs *r, Boolean set)
{
    const RGBValue *p = r->DR_dsSi;
    word first = (byte) r->DR_ax, n = (word) r->DR_cx;

    if (!set || !p)
	return FALSE;
    if (first + n > 256)
	n = (word) (256 - first);
    memcpy(&vidPalette[first], p, n * sizeof(RGBValue));
    if (vgaOpen)
	SetDevicePalette();
    return TRUE;
}
