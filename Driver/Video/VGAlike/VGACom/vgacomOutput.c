/*
 * vgacomOutput.c -- after vgacomOutput.asm (and the pixel routines of
 * vgacomRaster.asm): the drawing primitives of the planar 16-color
 * drivers.  The rectangles, lines, bitmaps and characters themselves are
 * the C vidcom's.
 *
 * The color is the attributes' index, or SetDither's pattern
 * (VidColor4, vidcomUtils.c).  The mix modes work on the four bits as
 * the VGA's functions did on the planes (SetEGAClrMode with egaFunc and
 * constSrcTab of vgaTables.asm): COPY, AND, XOR, OR with the color, and
 * CLEAR, NOP, INVERT, SET as COPY, AND, XOR, COPY with 0 or 1s.
 */
#include "vgacom.h"

static byte Mix(byte d, byte c, MixMode m)
{
    switch (m) {
    case MM_CLEAR:	return 0;
    case MM_COPY:	return c;
    case MM_NOP:	return d;
    case MM_AND:	return (byte) (d & c);
    case MM_INVERT:	return (byte) (~d & 0x0f);
    case MM_XOR:	return (byte) (d ^ c);
    case MM_SET:	return 0x0f;
    case MM_OR:		return (byte) (d | c);
    default:		return c;
    }
}

static Boolean OnScreen(sword x, sword y)
{
    return vgaOpen && x >= 0 && y >= 0 && x < vgaW && y < vgaH;
}

void VidDevPutPixel(sword x, sword y, dword color, MixMode mix)
{
    byte *p;

    if (!OnScreen(x, y))
	return;
    p = VgaShadowAt(x, y);
    *p = Mix(*p, VidMapRGB(color, 15), mix);
    VgaWriteBytes(y, (word) (x >> 3), (word) (x >> 3));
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
    VidColor4(ds, &cs);
    for (y = top; y <= bottom; y++) {
	m = ds->VDS_mask ? ds->VDS_mask[y & 7] : 0xff;
	p = VgaShadowAt(left, y);
	if (m == 0xff && ds->VDS_mix == MM_COPY && !cs.VCS_dither)
	    memset(p, cs.VCS_index, (size_t) (right - left + 1));
	else
	    for (x = left; x <= right; x++, p++)
		if (m & (0x80 >> (x & 7)))
		    *p = Mix(*p, VidColor4At(&cs, x, y), ds->VDS_mix);
	VgaWriteBytes(y, (word) (left >> 3), (word) (right >> 3));
    }
}

/* VidGetPixel: the palette's color of the index */
dword VidDevGetPixel(sword x, sword y)
{
    const RGBValue *e;

    if (!OnScreen(x, y))
	return 0;
    e = &vidPalette[*VgaShadowAt(x, y)];
    return (dword) e->RGB_red << 16 | (dword) e->RGB_green << 8 |
	   e->RGB_blue;
}

byte VidDevGetPixelRaw(sword x, sword y)
{
    return OnScreen(x, y) ? *VgaShadowAt(x, y) : 0;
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
    memmove(VgaShadowAt(dx, dy), VgaShadowAt(sx, sy), (size_t) n);
    VgaWriteBytes(dy, (word) (dx >> 3), (word) ((dx + n - 1) >> 3));
}
