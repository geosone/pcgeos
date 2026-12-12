/*
 * vgacomUtils.c -- after vgacomUtils.asm (PixelAddr, SetEGAClrMode,
 * SetEGAState): the VGA's registers and the way to its planes.
 *
 * The asm set the graphics controller for each drawing operation (the
 * write mode, set/reset with the color index, the data rotate register
 * with the mix function) and let the latches combine.  The C part mixes
 * in its shadow (vgacomOutput.c) and so sets the registers once after a
 * mode set: write mode 0, no set/reset, replace, all bits; only the map
 * mask changes, a plane at a time.
 */
#include "vgacom.h"

byte *vgaScreen;
sword vgaW, vgaH;
word vgaBpl;
Boolean vgaOpen;
byte vgaShadow[VGA_MAX_WIDTH * VGA_MAX_HEIGHT];

static void Gc(byte index, byte value)
{
    ghal_io_out16(GR_CONTROL, (uint16_t) (index | value << 8));
}

static void MapMask(byte planes)
{
    ghal_io_out16(GR_SEQUENCER, (uint16_t) (MAP_MASK | planes << 8));
}

Boolean VgaOpen(sword w, sword h)
{
    void *p;

    if (w > VGA_MAX_WIDTH || h > VGA_MAX_HEIGHT)
	return TRUE;
    if (!vgaScreen) {
	if (ghal_phys_map((dword) SCREEN_SEG << 4, 0x10000, &p) != GHAL_OK)
	    return TRUE;
	vgaScreen = p;
    }
    vgaW = w;
    vgaH = h;
    vgaBpl = (word) ((w + 7) / 8);
    Gc(WR_MODE, 0);			/* SetEGAState: write mode 0 */
    Gc(EN_SETRESET, 0);
    Gc(SETRESET, 0);
    Gc(DATA_ROT, 0);			/* replace */
    Gc(BITMASK, 0xff);
    MapMask(0x0f);
    /* the mode set cleared the screen: index 0 everywhere */
    memset(vgaShadow, 0, sizeof(vgaShadow));
    vgaOpen = TRUE;
    return FALSE;
}

void VgaClose(void)
{
    if (vgaScreen)
	ghal_phys_unmap(vgaScreen, 0x10000);
    vgaScreen = NULL;
    vgaOpen = FALSE;
}

void VgaWritePixels(sword y, word bx0, word bx1, const byte *pix)
{
    volatile byte *line;
    const byte *s;
    word bx;
    byte p, b, bit, k;

    if (!vgaOpen || y < 0 || y >= vgaH || bx0 > bx1)
	return;
    if (bx1 >= vgaBpl)
	bx1 = (word) (vgaBpl - 1);
    line = vgaScreen + (dword) y * vgaBpl;
    for (p = 0; p < 4; p++) {
	bit = (byte) (1 << p);
	MapMask(bit);
	for (bx = bx0, s = pix; bx <= bx1; bx++, s += 8) {
	    b = 0;
	    for (k = 0; k < 8; k++)
		if (s[k] & bit)
		    b = (byte) (b | (0x80 >> k));
	    line[bx] = b;
	}
    }
    MapMask(0x0f);
}

void VgaWriteBytes(sword y, word bx0, word bx1)
{
    if (y < 0 || y >= vgaH)
	return;
    VgaWritePixels(y, bx0, bx1, VgaShadowAt(bx0 * 8, y));
}
