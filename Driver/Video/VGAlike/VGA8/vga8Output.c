/*
 * vga8Output.c -- after vga8Output.asm (and the pixel routines of
 * vga8Raster.asm, vga8Utils.asm): the drawing primitives of the device
 * part on the 8-bit frame buffer.  The rectangles, lines, bitmaps and
 * characters themselves are the C vidcom's.
 *
 * The color is the attributes' index or SetDither's matrix (Vga8Color,
 * vga8Utils.c); the mix modes work on the index byte as the asm's
 * ModeCLEAR ... ModeOR did (INVERT through its NOTtable).  A scan line
 * may cross the end of a VESA window: spans are drawn a window piece at
 * a time (VgaAt).
 */
#include "vga8.h"

/* NOTtable: the inverse within each part of the default palette: the
 * 16 colors, the 16 greys, the 8 unused, the 6x6x6 cube */
static byte Not8(byte d)
{
    if (d < 16)
	return (byte) (15 - d);
    if (d < 32)
	return (byte) (47 - d);
    if (d < 40)
	return (byte) (71 - d);
    return (byte) (295 - d);
}

static byte Mix(byte d, byte c, MixMode m)
{
    switch (m) {
    case MM_CLEAR:	return 0;
    case MM_COPY:	return c;
    case MM_NOP:	return d;
    case MM_AND:	return (byte) (d & c);
    case MM_INVERT:	return Not8(d);
    case MM_XOR:	return (byte) (d ^ c);
    case MM_SET:	return 0xff;
    case MM_OR:		return (byte) (d | c);
    default:		return c;
    }
}

static Boolean OnScreen(sword x, sword y)
{
    return vgaOpen && x >= 0 && y >= 0 && x < vgaW && y < vgaH;
}

/* a bitmap's pixel, the save under: the nearest of the palette */
void VidDevPutPixel(sword x, sword y, dword color, MixMode mix)
{
    byte *p;

    if (!OnScreen(x, y))
	return;
    p = VgaPixel(x, y);
    *p = Mix(*p, VidMapRGB(color, 255), mix);
}

void VidDevFillRect(sword left, sword top, sword right, sword bottom,
		    const VidDrawState *ds)
{
    VidColorState cs;
    sword x, y;
    byte *p, m;

    if (!vgaOpen)
	return;
    if (left < 0)
	left = 0;
    if (top < 0)
	top = 0;
    if (right >= vgaW)
	right = (sword) (vgaW - 1);
    if (bottom >= vgaH)
	bottom = (sword) (vgaH - 1);
    if (left > right || top > bottom)
	return;
    Vga8Color(ds, &cs);
    for (y = top; y <= bottom; y++) {
	m = ds->VDS_mask ? ds->VDS_mask[y & 7] : 0xff;
	for (x = left; x <= right; ) {
	    dword n;
	    sword e;

	    p = VgaAt(VgaOffset(x, y), &n);
	    e = n < (dword) (right - x + 1) ? (sword) (x + n)
					    : (sword) (right + 1);
	    if (m == 0xff && ds->VDS_mix == MM_COPY && !cs.VCS_dither) {
		memset(p, cs.VCS_index, (size_t) (e - x));
		x = e;
	    } else
		for (; x < e; x++, p++)
		    if (m & (0x80 >> (x & 7)))
			*p = Mix(*p, Vga8ColorAt(&cs, x, y), ds->VDS_mix);
	}
    }
}

/* VidGetPixel: the palette's color of the index */
dword VidDevGetPixel(sword x, sword y)
{
    const RGBValue *e;

    if (!OnScreen(x, y))
	return 0;
    e = &vidPalette[*VgaPixel(x, y)];
    return (dword) e->RGB_red << 16 | (dword) e->RGB_green << 8 |
	   e->RGB_blue;
}

byte VidDevGetPixelRaw(sword x, sword y)
{
    return OnScreen(x, y) ? *VgaPixel(x, y) : 0;
}

static byte spanBuf[VGA8_MAX_WIDTH];

static void Move(void *buf, dword off, dword len, Boolean toScreen)
{
    byte *b = buf, *p;
    dword n;

    while (len) {
	p = VgaAt(off, &n);
	if (n > len)
	    n = len;
	if (toScreen)
	    memcpy(p, b, n);
	else
	    memcpy(b, p, n);
	b += n;
	off += n;
	len -= n;
    }
}

void VidDevCopySpan(sword sx, sword sy, sword dx, sword dy, sword n)
{
    if (!vgaOpen || sy < 0 || dy < 0 || sy >= vgaH || dy >= vgaH)
	return;
    if (sx < 0) { n = (sword) (n + sx); dx = (sword) (dx - sx); sx = 0; }
    if (dx < 0) { n = (sword) (n + dx); sx = (sword) (sx - dx); dx = 0; }
    if (sx + n > vgaW)
	n = (sword) (vgaW - sx);
    if (dx + n > vgaW)
	n = (sword) (vgaW - dx);
    if (n <= 0)
	return;
    if (vgaFb) {
	memmove(VgaPixel(dx, dy), VgaPixel(sx, sy), (size_t) n);
	return;
    }
    Move(spanBuf, VgaOffset(sx, sy), (dword) n, FALSE);
    Move(spanBuf, VgaOffset(dx, dy), (dword) n, TRUE);
}
