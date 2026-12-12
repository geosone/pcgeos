/*
 * vga24Output.c -- after vga24Output.asm (and the pixel routines of
 * vga24Raster.asm, vga24Utils.asm): the drawing primitives of the device
 * part on the 8:8:8 frame buffer, three or four bytes a pixel.  The
 * rectangles, lines, bitmaps and characters themselves are the C
 * vidcom's.
 *
 * The mix modes work on the 24 color bits as the asm's ModeCLEAR ...
 * ModeOR did; a fourth byte is left alone.  A pixel may cross the end
 * of a VESA window (VgaGet, VgaPut).
 */
#include "vga24.h"

static dword Mix(dword d, dword c, MixMode m)
{
    switch (m) {
    case MM_CLEAR:	return 0;
    case MM_COPY:	return c;
    case MM_NOP:	return d;
    case MM_AND:	return d & c;
    case MM_INVERT:	return ~d & 0xffffff;
    case MM_XOR:	return d ^ c;
    case MM_SET:	return 0xffffff;
    case MM_OR:		return d | c;
    default:		return c;
    }
}

static Boolean OnScreen(sword x, sword y)
{
    return vgaOpen && x >= 0 && y >= 0 && x < vgaW && y < vgaH;
}

void VidDevPutPixel(sword x, sword y, dword color, MixMode mix)
{
    if (!OnScreen(x, y))
	return;
    color &= 0xffffff;
    VgaPut(x, y, mix == MM_COPY ? color : Mix(VgaGet(x, y), color, mix));
}

void VidDevFillRect(sword left, sword top, sword right, sword bottom,
		    const VidDrawState *ds)
{
    sword x, y;
    dword c;
    byte m;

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
    c = ds->VDS_color & 0xffffff;
    for (y = top; y <= bottom; y++) {
	m = ds->VDS_mask ? ds->VDS_mask[y & 7] : 0xff;
	if (m == 0xff && ds->VDS_mix == MM_COPY && vgaFb) {
	    /* the frame buffer: straight along the line */
	    byte *p = vgaFb + VgaOffset(left, y);

	    for (x = left; x <= right; x++, p += vgaPixBytes) {
		p[0] = (byte) c;
		p[1] = (byte) (c >> 8);
		p[2] = (byte) (c >> 16);
	    }
	    continue;
	}
	for (x = left; x <= right; x++)
	    if (m & (0x80 >> (x & 7)))
		VgaPut(x, y, ds->VDS_mix == MM_COPY ? c :
			     Mix(VgaGet(x, y), c, ds->VDS_mix));
    }
}

/* CLR24GetPixel */
dword VidDevGetPixel(sword x, sword y)
{
    if (!OnScreen(x, y))
	return 0;
    return VgaGet(x, y);
}

/* a 24-bit device to GEOS: no raw value */
byte VidDevGetPixelRaw(sword x, sword y)
{
    (void) x;
    (void) y;
    return 0;
}

static byte spanBuf[VGA24_MAX_WIDTH * 4];

/* between the buffer and the screen at off, a window piece at a time */
static void Move(byte *b, dword off, dword len, Boolean toScreen)
{
    byte *p;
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
    dword len;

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
    len = (dword) n * vgaPixBytes;
    if (vgaFb) {
	memmove(vgaFb + VgaOffset(dx, dy), vgaFb + VgaOffset(sx, sy), len);
	return;
    }
    /* the window: through a buffer */
    Move(spanBuf, VgaOffset(sx, sy), len, FALSE);
    Move(spanBuf, VgaOffset(dx, dy), len, TRUE);
}
